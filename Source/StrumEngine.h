#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "GuitarVoicing.h"
#include "Patterns.h"

namespace strum
{
struct Settings
{
    int pattern = 0;
    float strumMs = 30.0f;   // time for a full 6-string down strum
    float humanize = 0.25f;  // 0..1
    float swing = 0.0f;      // 0..1
    int velocity = 100;      // 1..127
    int capo = 0;
    bool latch = false;      // keep playing the last chord after keys are released (host playing only)
    int voicingMode = 0;     // 0 = guitar shape, 1 = as played
    int channel = 1;         // output MIDI channel 1..16
};

struct Transport
{
    bool playing = false;
    double ppq = 0.0;
    double bpm = 120.0;
};

// Turns held chords into guitar strums/picking on a 16th-note grid.
// Follows the host transport when it plays; otherwise runs its own clock
// that starts on the first chord.
class Engine
{
public:
    Engine()
    {
        pending.reserve (4096);
        inputEvents.reserve (512);
        reset();
    }

    void prepare (double newSampleRate)
    {
        sampleRate = newSampleRate > 0 ? newSampleRate : 44100.0;
        reset();
    }

    void reset()
    {
        pending.clear();
        std::fill (std::begin (held), std::end (held), 0);
        stringNote.fill (-1);
        lastOnTime.fill (std::numeric_limits<juce::int64>::min() / 2);
        voicing = emptyVoicing();
        sampleCounter = 0;
        hostPlaying = wasHostPlaying = internalRunning = chordPending = false;
        lastTriggeredK = kNoStep;
        lastStepK = kNoStep;
        lastStepSample = 0;
        lastTriggeredPpq = -1.0e9;
        refSample = 0;
        refPpq = 0.0;
    }

    void process (juce::MidiBuffer& midi, int numSamples, const Transport& tr, const Settings& st)
    {
        settings = st;
        settings.pattern = juce::jlimit (0, (int) getPatterns().size() - 1, settings.pattern);
        settings.channel = juce::jlimit (1, 16, settings.channel);

        const juce::int64 blockStart = sampleCounter;
        const juce::int64 blockEnd = blockStart + numSamples;
        const double newSpp = sampleRate * 60.0 / juce::jlimit (20.0, 400.0, tr.bpm);

        // ---- transport ----
        if (wasHostPlaying && ! tr.playing)
        {
            stopAll (blockStart);
            voicing = emptyVoicing();
            internalRunning = false;
            if (anyHeld())
            {
                chordPending = true;
                chordApplyTime = blockStart;
            }
        }

        hostPlaying = tr.playing;

        if (hostPlaying)
        {
            if (! wasHostPlaying || tr.ppq < lastTriggeredPpq - 1.0e-3)
                lastTriggeredK = kNoStep; // started, or looped back

            internalRunning = false;
            refSample = blockStart;
            refPpq = tr.ppq;
            samplesPerPpq = newSpp;
        }
        else if (internalRunning)
        {
            const double p = ppqAt (blockStart);
            refSample = blockStart;
            refPpq = p;
            samplesPerPpq = newSpp;
        }
        else
        {
            samplesPerPpq = newSpp;
        }

        wasHostPlaying = hostPlaying;

        // ---- split input ----
        juce::MidiBuffer passthrough;
        inputEvents.clear();
        for (const auto meta : midi)
        {
            const auto msg = meta.getMessage();
            if (msg.isNoteOn())
                inputEvents.push_back ({ meta.samplePosition, msg.getNoteNumber(), 1 });
            else if (msg.isNoteOff())
                inputEvents.push_back ({ meta.samplePosition, msg.getNoteNumber(), 0 });
            else if (msg.isAllNotesOff() || msg.isAllSoundOff())
                inputEvents.push_back ({ meta.samplePosition, -1, 0 });
            else
                passthrough.addEvent (msg, meta.samplePosition);
        }
        midi.clear();

        // ---- run the timeline ----
        const juce::int64 debounce = (juce::int64) (sampleRate * 0.020);
        size_t i = 0;
        juce::int64 cur = blockStart;

        while (cur < blockEnd)
        {
            const juce::int64 nextInput = i < inputEvents.size() ? blockStart + inputEvents[i].pos : blockEnd;
            const juce::int64 nextChord = chordPending ? chordApplyTime : blockEnd;
            const juce::int64 next = std::max (cur, std::min ({ nextInput, nextChord, blockEnd }));

            if (next > cur)
            {
                generateSteps (cur, next);
                cur = next;
            }

            if (cur >= blockEnd)
                break;

            if (chordPending && chordApplyTime <= cur)
                applyChord (cur);

            while (i < inputEvents.size() && blockStart + inputEvents[i].pos <= cur)
            {
                const auto& e = inputEvents[i++];
                if (e.note < 0)
                    std::fill (std::begin (held), std::end (held), 0);
                else if (e.on)
                    held[e.note] = 1;
                else
                    held[e.note] = 0;

                chordPending = true;
                chordApplyTime = cur + debounce;
            }
        }

        // ---- emit ----
        std::stable_sort (pending.begin(), pending.end(),
                          [] (const Pending& a, const Pending& b) { return a.time < b.time; });

        size_t emitted = 0;
        for (; emitted < pending.size() && pending[emitted].time < blockEnd; ++emitted)
        {
            const auto& p = pending[emitted];
            const int offset = (int) juce::jlimit<juce::int64> (0, numSamples - 1, p.time - blockStart);
            midi.addEvent (p.msg, offset);
        }
        pending.erase (pending.begin(), pending.begin() + (long) emitted);

        for (const auto meta : passthrough)
            midi.addEvent (meta.getMessage(), meta.samplePosition);

        sampleCounter = blockEnd;
    }

    // Sends note-offs for everything (used when the plugin is released/bypassed).
    void panic (juce::MidiBuffer& midi)
    {
        pending.clear();
        for (int s = 0; s < kStrings; ++s)
        {
            if (stringNote[(size_t) s] >= 0)
                midi.addEvent (juce::MidiMessage::noteOff (settings.channel, stringNote[(size_t) s]), 0);
            stringNote[(size_t) s] = -1;
        }
    }

    const Voicing& getVoicing() const { return voicing; }

private:
    static constexpr juce::int64 kNoStep = std::numeric_limits<juce::int64>::min();

    struct Pending
    {
        juce::int64 time;
        juce::MidiMessage msg;
    };

    struct InputEvent
    {
        int pos;
        int note;
        int on;
    };

    bool anyHeld() const
    {
        for (auto h : held)
            if (h) return true;
        return false;
    }

    std::vector<int> heldNotes() const
    {
        std::vector<int> v;
        for (int n = 0; n < 128; ++n)
            if (held[n]) v.push_back (n);
        return v;
    }

    double ppqAt (juce::int64 t) const { return refPpq + (double) (t - refSample) / samplesPerPpq; }

    double stepTime (juce::int64 k) const
    {
        double t = (double) k * 0.25;
        const auto m = ((k % 4) + 4) % 4;
        if (m == 2)      t += settings.swing / 6.0;
        else if (m == 1 || m == 3) t += settings.swing / 12.0;
        return t;
    }

    void generateSteps (juce::int64 from, juce::int64 to)
    {
        if (! hostPlaying && ! internalRunning)
            return;

        const double p0 = ppqAt (from);
        const double p1 = ppqAt (to);
        const auto kStart = (juce::int64) std::floor (p0 * 4.0) - 1;
        const auto kEnd = (juce::int64) std::ceil (p1 * 4.0) + 1;

        for (auto k = kStart; k <= kEnd; ++k)
        {
            if (lastTriggeredK != kNoStep && k <= lastTriggeredK)
                continue;

            const double t = stepTime (k);
            if (t < p0 || t >= p1)
                continue;

            auto sample = refSample + (juce::int64) std::llround ((t - refPpq) * samplesPerPpq);
            sample = juce::jlimit (from, to - 1, sample);

            lastTriggeredK = k;
            lastTriggeredPpq = t;
            lastStepK = k;
            lastStepSample = sample;

            if (! isEmpty (voicing))
                playStep (k, sample);
        }
    }

    void applyChord (juce::int64 t)
    {
        chordPending = false;
        const auto notes = heldNotes();

        if (notes.empty())
        {
            if (hostPlaying && settings.latch)
                return;

            stopAll (t);
            voicing = emptyVoicing();
            internalRunning = false;
            return;
        }

        const bool wasEmpty = isEmpty (voicing);
        const Voicing newVoicing = settings.voicingMode == 1 ? asPlayedVoicing (notes)
                                                             : guitarVoicing (notes, settings.capo);

        // Fingers move to the new chord: strings whose note changes stop ringing.
        for (int s = 0; s < kStrings; ++s)
        {
            const int old = stringNote[(size_t) s];
            if (old >= 0 && old != newVoicing[(size_t) s])
            {
                addEvent (std::max (t, lastOnTime[(size_t) s] + 1), juce::MidiMessage::noteOff (settings.channel, old));
                stringNote[(size_t) s] = -1;
            }
        }

        voicing = newVoicing;

        if (! hostPlaying && ! internalRunning)
        {
            // Free-running clock starts on this chord, beat 1.
            internalRunning = true;
            refSample = t;
            refPpq = 0.0;
            lastTriggeredK = kNoStep;
            return;
        }

        // Chord came in slightly late after a step: play that step now.
        const auto catchWindow = (juce::int64) (sampleRate * 0.120);
        if (wasEmpty && lastStepK != kNoStep && t >= lastStepSample && t - lastStepSample <= catchWindow)
            playStep (lastStepK, t);
    }

    void playStep (juce::int64 k, juce::int64 t)
    {
        const auto& pat = getPatterns()[(size_t) settings.pattern];
        const auto len = (juce::int64) pat.steps.size();
        const auto& step = pat.steps[(size_t) (((k % len) + len) % len)];

        if (step.type == Step::Type::Rest)
            return;

        if (step.type == Step::Type::Mute)
        {
            for (int s = 0; s < kStrings; ++s)
            {
                if (stringNote[(size_t) s] >= 0)
                {
                    addEvent (std::max (t, lastOnTime[(size_t) s] + 1),
                              juce::MidiMessage::noteOff (settings.channel, stringNote[(size_t) s]));
                    stringNote[(size_t) s] = -1;
                }
            }
            return;
        }

        const auto m = ((k % 4) + 4) % 4;
        float accent = m == 0 ? 1.0f : (m == 2 ? 0.88f : 0.78f);
        if (step.soft)
            accent *= 0.7f;
        const float baseVel = (float) settings.velocity * accent;

        std::vector<int> sounding;
        for (int s = 0; s < kStrings; ++s)
            if (voicing[(size_t) s] >= 0)
                sounding.push_back (s);
        if (sounding.empty())
            return;

        const double msToSamples = sampleRate / 1000.0;
        const float h = settings.humanize;

        if (step.type == Step::Type::Down || step.type == Step::Type::Up)
        {
            std::vector<int> order;
            double spacingMs = settings.strumMs / 5.0;

            if (step.type == Step::Type::Down)
            {
                order = sounding;
            }
            else
            {
                const size_t n = std::min<size_t> (4, sounding.size());
                for (size_t j = 0; j < n; ++j)
                    order.push_back (sounding[sounding.size() - 1 - j]);
                spacingMs *= 0.8;
            }

            // A whole strum drifts together a little, plus tiny per-string variation.
            const double strumJitterMs = (rng.nextDouble() * 2.0 - 1.0) * h * 10.0;
            for (size_t j = 0; j < order.size(); ++j)
            {
                const double stringJitterMs = rng.nextDouble() * h * spacingMs * 0.5;
                const double ms = (double) j * spacingMs + strumJitterMs + stringJitterMs;
                const auto time = t + (juce::int64) (ms * msToSamples);
                const float vel = baseVel * (1.0f - 0.03f * (float) j) + (rng.nextFloat() * 2.0f - 1.0f) * h * 12.0f;
                hitString (order[j], time, vel);
            }
            return;
        }

        // Pick: bass / alternate bass / specific strings, played together.
        std::vector<int> targets;
        const int bassString = sounding.front();
        if (step.bass)
            targets.push_back (bassString);
        if (step.altBass)
        {
            int alt = -1;
            for (int s = bassString + 1; s <= std::min (bassString + 2, kStrings - 1) && alt < 0; ++s)
                if (voicing[(size_t) s] >= 0 && voicing[(size_t) s] % 12 != voicing[(size_t) bassString] % 12)
                    alt = s;
            if (alt < 0 && bassString + 1 < kStrings && voicing[(size_t) bassString + 1] >= 0)
                alt = bassString + 1;
            if (alt >= 0)
                targets.push_back (alt);
        }
        for (int s = 0; s < kStrings; ++s)
            if ((step.stringMask >> s) & 1u)
                if (voicing[(size_t) s] >= 0 && std::find (targets.begin(), targets.end(), s) == targets.end())
                    targets.push_back (s);

        const double jitterMs = (rng.nextDouble() * 2.0 - 1.0) * h * 8.0;
        for (int s : targets)
        {
            const bool isBass = (s == bassString);
            const float vel = baseVel * (isBass ? 1.0f : 0.85f) + (rng.nextFloat() * 2.0f - 1.0f) * h * 12.0f;
            const auto time = t + (juce::int64) ((jitterMs + rng.nextDouble() * h * 3.0) * msToSamples);
            hitString (s, time, vel);
        }
    }

    void hitString (int s, juce::int64 time, float velocity)
    {
        const int note = voicing[(size_t) s];
        if (note < 0)
            return;

        time = std::max ({ time, lastOnTime[(size_t) s] + 1, sampleCounter });
        const auto vel = (juce::uint8) juce::jlimit (1, 127, (int) std::lround (velocity));

        if (stringNote[(size_t) s] >= 0)
            addEvent (time, juce::MidiMessage::noteOff (settings.channel, stringNote[(size_t) s]));

        addEvent (time, juce::MidiMessage::noteOn (settings.channel, note, vel));
        stringNote[(size_t) s] = note;
        lastOnTime[(size_t) s] = time;
    }

    void stopAll (juce::int64 t)
    {
        // Drop strum notes that haven't sounded yet.
        pending.erase (std::remove_if (pending.begin(), pending.end(),
                                       [t] (const Pending& p) { return p.time >= t && p.msg.isNoteOn(); }),
                       pending.end());

        for (int s = 0; s < kStrings; ++s)
        {
            if (stringNote[(size_t) s] >= 0)
                addEvent (t, juce::MidiMessage::noteOff (settings.channel, stringNote[(size_t) s]));
            stringNote[(size_t) s] = -1;
        }
    }

    void addEvent (juce::int64 time, const juce::MidiMessage& msg)
    {
        pending.push_back ({ time, msg });
    }

    double sampleRate = 44100.0;
    double samplesPerPpq = 22050.0;
    Settings settings;

    std::vector<Pending> pending;
    std::vector<InputEvent> inputEvents;
    juce::uint8 held[128] {};

    Voicing voicing = emptyVoicing();
    std::array<int, kStrings> stringNote {};
    std::array<juce::int64, kStrings> lastOnTime {};

    juce::int64 sampleCounter = 0;
    bool hostPlaying = false, wasHostPlaying = false, internalRunning = false;
    bool chordPending = false;
    juce::int64 chordApplyTime = 0;

    juce::int64 refSample = 0;
    double refPpq = 0.0;

    juce::int64 lastTriggeredK = kNoStep;
    double lastTriggeredPpq = -1.0e9;
    juce::int64 lastStepK = kNoStep;
    juce::int64 lastStepSample = 0;

    juce::Random rng;
};
} // namespace strum
