#include <juce_audio_basics/juce_audio_basics.h>
#include "StrumEngine.h"
#include <iostream>
#include <map>

using namespace strum;

static std::string noteName (int n)
{
    return juce::MidiMessage::getMidiNoteName (n, true, true, 3).toStdString();
}

static void printVoicing (const char* label, std::vector<int> notes)
{
    auto v = guitarVoicing (notes, 0);
    std::string frets;
    for (int s = 0; s < kStrings; ++s)
        frets += v[(size_t) s] < 0 ? "x" : std::to_string (v[(size_t) s] - kOpenStrings[s]) + "";
    std::cout << label << ": ";
    for (int s = 0; s < kStrings; ++s)
        std::cout << (v[(size_t) s] < 0 ? "x" : std::to_string (v[(size_t) s] - kOpenStrings[s])) << " ";
    std::cout << "\n";
}

struct Run
{
    int noteOns = 0, noteOffs = 0;
    std::map<int, int> sounding; // note -> count
    int problems = 0;
};

static Run runSequence (Settings st, bool hostPlaying, bool printEvents, int numBlocks,
                        std::vector<std::pair<int, std::vector<int>>> chordsAtBlock, int releaseBlock)
{
    const double sr = 48000.0;
    const int bs = 480; // 10 ms blocks
    Engine e;
    e.prepare (sr);
    Run r;
    double ppq = 0.0;
    const double bpm = 120.0;
    std::vector<int> current;

    for (int b = 0; b < numBlocks; ++b)
    {
        juce::MidiBuffer midi;
        for (auto& [blk, chord] : chordsAtBlock)
        {
            if (blk == b)
            {
                for (int n : current) midi.addEvent (juce::MidiMessage::noteOff (1, n), 0);
                int off = 5;
                for (int n : chord) midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), off += 40); // rolled by hand
                current = chord;
            }
        }
        if (b == releaseBlock)
        {
            for (int n : current) midi.addEvent (juce::MidiMessage::noteOff (1, n), 0);
            current.clear();
        }

        Transport tr;
        tr.playing = hostPlaying;
        tr.ppq = ppq;
        tr.bpm = bpm;
        e.process (midi, bs, tr, st);

        for (const auto m : midi)
        {
            auto msg = m.getMessage();
            const double ms = (b * bs + m.samplePosition) / sr * 1000.0;
            if (msg.isNoteOn())
            {
                r.noteOns++;
                if (r.sounding[msg.getNoteNumber()] > 0) r.problems++;
                r.sounding[msg.getNoteNumber()]++;
            }
            else if (msg.isNoteOff())
            {
                r.noteOffs++;
                if (r.sounding[msg.getNoteNumber()] > 0) r.sounding[msg.getNoteNumber()]--;
            }
            if (printEvents && (msg.isNoteOn() || msg.isNoteOff()))
                std::cout << "  " << juce::String (ms, 1).paddedLeft (' ', 7) << " ms  "
                          << (msg.isNoteOn() ? "ON " : "off") << " " << noteName (msg.getNoteNumber())
                          << (msg.isNoteOn() ? "  vel " + std::to_string (msg.getVelocity()) : "") << "\n";
        }
        ppq += bs / sr * bpm / 60.0;
    }
    return r;
}

int main()
{
    std::cout << "== Guitar voicings (low E -> high e) ==\n";
    printVoicing ("C ", { 60, 64, 67 });
    printVoicing ("G ", { 55, 59, 62 });
    printVoicing ("D ", { 62, 66, 69 });
    printVoicing ("Am", { 57, 60, 64 });
    printVoicing ("Em", { 52, 55, 59 });
    printVoicing ("E ", { 52, 56, 59 });
    printVoicing ("F ", { 53, 57, 60 });
    printVoicing ("Dm", { 62, 65, 69 });
    printVoicing ("A7", { 57, 61, 64, 67 });
    printVoicing ("Bm", { 59, 62, 66 });
    printVoicing ("C/E (bass E)", { 52, 60, 67 });

    std::cout << "\n== Host playing, Pop Strum, C chord, first beat ==\n";
    Settings st;
    st.humanize = 0.0f;
    runSequence (st, true, true, 50, { { 0, { 60, 64, 67 } } }, -1);

    std::cout << "\n== Free clock (DAW stopped), Travis Picking, G chord, 1 bar ==\n";
    st.pattern = 6;
    runSequence (st, false, true, 205, { { 0, { 55, 59, 62 } } }, 200);

    // Stress: many chord changes, all patterns, humanize, check for stuck/duplicate notes
    std::cout << "\n== Stress test ==\n";
    int totalProblems = 0;
    for (int p = 0; p < (int) getPatterns().size(); ++p)
    {
        for (int host = 0; host < 2; ++host)
        {
            Settings s;
            s.pattern = p;
            s.humanize = 1.0f;
            s.swing = 0.5f;
            s.strumMs = 120.0f;
            std::vector<std::pair<int, std::vector<int>>> chords = {
                { 0, { 60, 64, 67 } }, { 97, { 55, 59, 62 } }, { 203, { 57, 60, 64 } },
                { 311, { 53, 57, 60 } }, { 402, { 62, 66, 69, 72 } }
            };
            auto r = runSequence (s, host == 1, false, 600, chords, 520);
            int stuck = 0;
            for (auto& [n, c] : r.sounding) stuck += c;
            std::cout << "  " << getPatterns()[(size_t) p].name << (host ? " [host]" : " [free]")
                      << ": ons=" << r.noteOns << " offs=" << r.noteOffs
                      << " doubleOn=" << r.problems << " stuck=" << stuck << "\n";
            totalProblems += r.problems + stuck;
        }
    }
    std::cout << (totalProblems == 0 ? "ALL OK\n" : "PROBLEMS FOUND\n");
    return totalProblems == 0 ? 0 : 1;
}
