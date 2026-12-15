#pragma once

#include <array>
#include <vector>
#include <algorithm>
#include <climits>

namespace strum
{
constexpr int kStrings = 6;

// index 0 = low E string ... index 5 = high e string. -1 = muted string.
using Voicing = std::array<int, kStrings>;

inline Voicing emptyVoicing()
{
    Voicing v;
    v.fill (-1);
    return v;
}

inline bool isEmpty (const Voicing& v)
{
    for (int n : v)
        if (n >= 0)
            return false;
    return true;
}

// Standard tuning, open strings (MIDI note numbers): E2 A2 D3 G3 B3 E4
constexpr int kOpenStrings[kStrings] = { 40, 45, 50, 55, 59, 64 };

// Turns the notes held on the keyboard into a playable guitar chord shape.
// The lowest held note is treated as the bass (root) note.
// Searches neck positions 0..9 and picks the shape that covers the most chord
// tones, uses the most strings, sits lowest on the neck and uses open strings.
inline Voicing guitarVoicing (const std::vector<int>& held, int capo)
{
    if (held.empty())
        return emptyVoicing();

    const int lowest = *std::min_element (held.begin(), held.end());
    const int rootPc = lowest % 12;

    bool inChord[12] = {};
    for (int n : held)
        inChord[n % 12] = true;

    Voicing best = emptyVoicing();
    int bestScore = INT_MIN;

    for (int pos = 0; pos <= 9; ++pos)
    {
        Voicing v = emptyVoicing();
        bool covered[12] = {};
        bool usedPitch[128] = {};

        const int lo = std::max (pos, 1);
        const int hi = pos + 3;
        auto fretOk = [&] (int f) { return f == 0 || (f >= lo && f <= hi); };

        // Bass note: lowest of the three bass strings that can play the root.
        int bass = -1;
        int opens = 0;
        for (int s = 0; s < 3 && bass < 0; ++s)
        {
            for (int f = 0; f <= hi; ++f)
            {
                const int note = kOpenStrings[s] + capo + f;
                if (fretOk (f) && note % 12 == rootPc)
                {
                    v[s] = note;
                    bass = s;
                    if (f == 0) ++opens;
                    break;
                }
            }
        }

        if (bass < 0)
            continue;

        covered[rootPc] = true;
        usedPitch[v[bass]] = true;

        for (int s = bass + 1; s < kStrings; ++s)
        {
            int bestFret = -1;
            int bestRank = INT_MAX;

            for (int f = 0; f <= hi; ++f)
            {
                if (! fretOk (f))
                    continue;

                const int note = kOpenStrings[s] + capo + f;
                const int pc = note % 12;
                if (! inChord[pc] || note > 127 || usedPitch[note])
                    continue;

                // Prefer: a chord tone we don't have yet, then open strings, then low frets.
                const int rank = (covered[pc] ? 100 : 0) + (f == 0 ? 0 : 10) + f;
                if (rank < bestRank)
                {
                    bestRank = rank;
                    bestFret = f;
                }
            }

            if (bestFret >= 0)
            {
                const int note = kOpenStrings[s] + capo + bestFret;
                v[s] = note;
                covered[note % 12] = true;
                usedPitch[note] = true;
                if (bestFret == 0) ++opens;
            }
        }

        int numCovered = 0, sounding = 0;
        for (bool c : covered) numCovered += c ? 1 : 0;
        for (int n : v) sounding += n >= 0 ? 1 : 0;

        const int score = numCovered * 100 + sounding * 10 - pos * 4 + opens * 3;
        if (score > bestScore)
        {
            bestScore = score;
            best = v;
        }
    }

    return best;
}

// Uses the keyboard notes exactly as played (up to 6), assigned to the top strings.
inline Voicing asPlayedVoicing (std::vector<int> held)
{
    Voicing v = emptyVoicing();
    std::sort (held.begin(), held.end());
    held.erase (std::unique (held.begin(), held.end()), held.end());
    if (held.size() > (size_t) kStrings)
        held.resize (kStrings);

    const int n = (int) held.size();
    for (int i = 0; i < n; ++i)
        v[kStrings - n + i] = held[(size_t) i];
    return v;
}
} // namespace strum
