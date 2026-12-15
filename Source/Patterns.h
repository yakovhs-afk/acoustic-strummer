#pragma once

#include <string>
#include <vector>
#include <sstream>
#include <cstdint>

namespace strum
{
// Pattern language (one token per 16th note, separated by spaces):
//   D  = down strum (all strings, low to high)      d = soft down strum
//   U  = up strum (top 4 strings, high to low)      u = soft up strum
//   X  = mute / chuck (stops all strings)
//   -  = rest (strings keep ringing)
//   B  = bass note (lowest string of the chord)
//   b  = alternate bass (next bass string)
//   1..6 = single strings, guitar numbering (1 = high e, 6 = low E)
//   Characters can be combined in one token, e.g. "B1" = bass + high string together.
// The pattern length sets the bar length: 16 tokens = 4/4, 12 tokens = 3/4 or 6/8.

struct Step
{
    enum class Type { Rest, Down, Up, Mute, Pick };
    Type type = Type::Rest;
    bool soft = false;
    bool bass = false;
    bool altBass = false;
    uint8_t stringMask = 0; // bit i = string index i (0 = low E)
};

struct Pattern
{
    std::string name;
    std::vector<Step> steps;
};

inline Step parseToken (const std::string& tok)
{
    Step s;
    for (char c : tok)
    {
        switch (c)
        {
            case 'D': s.type = Step::Type::Down; break;
            case 'd': s.type = Step::Type::Down; s.soft = true; break;
            case 'U': s.type = Step::Type::Up; break;
            case 'u': s.type = Step::Type::Up; s.soft = true; break;
            case 'X': case 'x': s.type = Step::Type::Mute; break;
            case 'B': s.type = Step::Type::Pick; s.bass = true; break;
            case 'b': s.type = Step::Type::Pick; s.altBass = true; break;
            case '-': break;
            default:
                if (c >= '1' && c <= '6')
                {
                    s.type = Step::Type::Pick;
                    s.stringMask |= (uint8_t) (1u << (6 - (c - '0')));
                }
                break;
        }
    }
    return s;
}

inline Pattern makePattern (const std::string& name, const std::string& text)
{
    Pattern p;
    p.name = name;
    std::istringstream in (text);
    std::string tok;
    while (in >> tok)
        p.steps.push_back (parseToken (tok));
    if (p.steps.empty())
        p.steps.push_back (Step {});
    return p;
}

inline const std::vector<Pattern>& getPatterns()
{
    static const std::vector<Pattern> patterns = {
        makePattern ("Pop Strum",         "D - - - D - U - - - U - D - U -"),
        makePattern ("Ballad",            "D - u - d - u - D - u - d - u -"),
        makePattern ("Driving 8ths",      "D - d - D - d - D - d - D - d -"),
        makePattern ("Sixteenths",        "D u d u D u d u D u d u D u d u"),
        makePattern ("Chuck Groove",      "D - - - X - U - D - U - X - U -"),
        makePattern ("Boom-Chick",        "B - - - D - u - b - - - D - u -"),
        makePattern ("Travis Picking",    "B1 - 3 - b - 2 - B - 1 - b - 2 -"),
        makePattern ("Arpeggio",          "B - 4 - 3 - 2 - 1 - 2 - 3 - 4 -"),
        makePattern ("Waltz 3/4",         "B - - - d - u - d - u -"),
        makePattern ("6/8 Arpeggio",      "B - 3 - 2 - 1 - 2 - 3 -"),
        makePattern ("Half Notes",        "D - - - - - - - D - - - - - - -"),
        makePattern ("Whole Note (Ring)", "D - - - - - - - - - - - - - - -"),
    };
    return patterns;
}
} // namespace strum
