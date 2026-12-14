#pragma once
// Mimic's beats (2.27): seventeen written patterns for the mouth kit, as steps on a sixteenth grid. Plain C++, no JUCE.
// A style is two bars (A, B) and a fill; a clip plays A B A B with the fill as every fourth bar. Nothing is random:
// the same style and length give the same notes, with small fixed differences in how hard each hit is blown.
#include <string>
#include <vector>
#include <cmath>
#include <cstdint>

namespace MimicPatterns
{
    /** A lane is one pad. Steps: X accent, x normal, o ghost, r a roll (two thirty-seconds), . rest. */
    struct Lane { char pad; const char* steps; };
    struct Style { const char* name; int bpm; float swing; std::vector<Lane> a, b, fill; };
    struct Note { int pad; double beat, length; int velocity; };

    /** Lane letters to Mimic's pads. */
    inline int padFor (char c)
    {
        switch (c)
        {
            case 'K': return 0;  case 'P': return 1;  case 'S': return 2;  case 'T': return 3;  case 'I': return 4;  case 'R': return 5;
            case 'H': return 6;  case 'F': return 7;  case 'O': return 8;  case 'C': return 9;  case 'L': return 10; case 'Y': return 11;
            case 'Z': return 12; case 'B': return 13; default: return -1;
        }
    }
    inline const std::vector<Style>& styles()
    {
        static const std::vector<Style> s {
            { "Boom Bap", 90, 0.18f,
              { { 'K', "X......x..x....." }, { 'S', "....X.......X..." }, { 'H', "x.x.x.x.x.x.x.x." } },
              { { 'K', "X.....x...x..x.." }, { 'S', "....X.......X..." }, { 'H', "x.x.x.x.x.x.x..." }, { 'O', "..............x." } },
              { { 'K', "X......x..x....." }, { 'S', "....X.......X.xX" }, { 'H', "x.x.x.x.x.x....." } } },
            { "Trap", 140, 0.0f,
              { { 'K', "X.........x..x.." }, { 'T', "........X......." }, { 'H', "x.x.x.x.x.x.x.x." } },
              { { 'K', "X..x......x....." }, { 'T', "........X......." }, { 'H', "x.x.x.xrx.x.x.rr" } },
              { { 'K', "X.........x..x.." }, { 'T', "........X...x.xX" }, { 'H', "x.x.xrxrrrrr...." }, { 'O', "..............x." } } },
            { "Trap Half-Time", 150, 0.0f,
              { { 'P', "X.....x........." }, { 'T', "........X......." }, { 'H', "x...x...x...x.rr" }, { 'B', "X..............." } },
              { { 'P', "X.....x....x...." }, { 'T', "........X......." }, { 'H', "x...x.r.x...x..." }, { 'O', "..............x." } },
              { { 'P', "X.....x........." }, { 'T', "........X.....xX" }, { 'H', "x...x...rrrr...." } } },
            { "Drill", 142, 0.0f,
              { { 'K', "X.....x...x....." }, { 'T', "........X......." }, { 'H', "x..x..x.x..x..x." } },
              { { 'K', "X..x......x..x.." }, { 'T', "........X.....x." }, { 'H', "x..x..x.x..x..x." }, { 'C', "...........o...." } },
              { { 'K', "X.....x...x....." }, { 'T', "........X..x..xX" }, { 'H', "x..x..x.x..xrrr." } } },
            { "Jersey Club", 135, 0.0f,
              { { 'K', "X...x...x..x..x." }, { 'T', "....X.......X..." }, { 'H', "..x...x...x...x." } },
              { { 'K', "X...x...x..x..x." }, { 'T', "....X.......X..." }, { 'H', "..x...x...x...x." }, { 'L', ".......x.......x" } },
              { { 'K', "X...x...x..x..x." }, { 'T', "....X.......XxxX" }, { 'H', "..x...x...x....." } } },
            { "House", 124, 0.0f,
              { { 'K', "X...X...X...X..." }, { 'S', "....X.......X..." }, { 'H', "o.o.o.o.o.o.o.o." }, { 'O', "..x...x...x...x." } },
              { { 'K', "X...X...X...X..." }, { 'S', "....X.......X..." }, { 'H', "o.o.o.o.o.o.o.oo" }, { 'O', "..x...x...x...x." } },
              { { 'K', "X...X...X...X..." }, { 'S', "....X.......X.xx" }, { 'H', "o.o.o.o.o.o.o.o." }, { 'O', "..x...x...x....." } } },
            { "Garage 2-Step", 132, 0.20f,
              { { 'K', "X.........x....." }, { 'T', "....X.......X..." }, { 'H', "x.x.x.x.x.x.x.x." }, { 'O', ".......x........" } },
              { { 'K', "X......x..x....." }, { 'T', "....X.......X..." }, { 'H', "x.x.x.x.x.x.x.x." }, { 'R', "...............o" } },
              { { 'K', "X.........x....." }, { 'T', "....X.......X.x." }, { 'H', "x.x.x.x.x.x.xrx." } } },
            { "Drum And Bass", 174, 0.0f,
              { { 'K', "X.........x....." }, { 'T', "....X.......X..." }, { 'H', "x.x.x.x.x.x.x.x." } },
              { { 'K', "X.........x....." }, { 'T', "....X..o.o..X..." }, { 'H', "x.x.x.x.x.x.x.x." } },
              { { 'K', "X.....x...x....." }, { 'T', "....X..o.o..X.xX" }, { 'H', "x.x.x.x.x.x....." } } },
            { "Reggaeton", 95, 0.0f,
              { { 'K', "X...X...X...X..." }, { 'T', "...x..x....x..x." }, { 'H', "x.x.x.x.x.x.x.x." } },
              { { 'K', "X...X...X...X..." }, { 'T', "...x..x....x..x." }, { 'H', "x.x.x.x.x.x.x.x." }, { 'L', "..............x." } },
              { { 'K', "X...X...X...X..." }, { 'T', "...x..x....x.xxX" }, { 'H', "x.x.x.x.x.x....." } } },
            { "Afrobeats", 104, 0.10f,
              { { 'K', "X.....x..x......" }, { 'R', "...x..x....x..x." }, { 'H', "x.oxx.oxx.oxx.ox" }, { 'S', "............X..." } },
              { { 'K', "X.....x..x...x.." }, { 'R', "...x..x....x..x." }, { 'H', "x.oxx.oxx.oxx.ox" }, { 'S', "............X..." } },
              { { 'K', "X.....x..x......" }, { 'R', "...x..x....x..x." }, { 'H', "x.oxx.oxx.ox...." }, { 'S', "............X.xx" } } },
            { "Dancehall", 100, 0.0f,
              { { 'K', "X..x....X..x...." }, { 'T', "......X.......X." }, { 'H', "x.x.x.x.x.x.x.x." } },
              { { 'K', "X..x....X..x...." }, { 'T', "......X.......X." }, { 'H', "x.x.x.x.x.x.x.x." }, { 'C', "...............x" } },
              { { 'K', "X..x....X..x...." }, { 'T', "......X.....x.Xx" }, { 'H', "x.x.x.x.x.x....." } } },
            { "Funk", 104, 0.12f,
              { { 'K', "X..x...x..x....." }, { 'S', "....X..o.o..X..o" }, { 'H', "x.x.x.x.x.x.x.x." } },
              { { 'K', "X..x...x..x..x.." }, { 'S', "....X..o.o..X..o" }, { 'H', "x.x.x.x.x.x.x..." }, { 'O', "..............x." } },
              { { 'K', "X..x...x..x....." }, { 'S', "....X..o.o..XoxX" }, { 'H', "x.x.x.x.x.x....." } } },
            { "Rock", 120, 0.0f,
              { { 'K', "X.......X.x....." }, { 'S', "....X.......X..." }, { 'H', "x.x.x.x.x.x.x.x." } },
              { { 'K', "X.......X.x..x.." }, { 'S', "....X.......X..." }, { 'H', "x.x.x.x.x.x.x.x." } },
              { { 'K', "X.......X.x....." }, { 'S', "....X...x.x.xxXX" }, { 'H', "x.x.x.x........." } } },
            { "Slow Jam", 72, 0.15f,
              { { 'K', "X.........x..x.." }, { 'S', "....X.......X..." }, { 'H', "x.oxx.oxx.oxx.ox" } },
              { { 'K', "X......x..x....." }, { 'S', "....X.......X..." }, { 'H', "x.oxx.oxx.oxx.ox" }, { 'C', "..............o." } },
              { { 'K', "X.........x..x.." }, { 'S', "....X.......X.oX" }, { 'H', "x.oxx.oxx.ox...." } } },
            { "Lo-Fi", 82, 0.22f,
              { { 'K', "X.....x...x....." }, { 'I', "....X.......X..." }, { 'H', "x.x.x.x.x.x.x.x." } },
              { { 'K', "X.....x...x..x.." }, { 'I', "....X.......X..." }, { 'H', "x.x.x.x.x.x.x.x." }, { 'R', ".......o........" } },
              { { 'K', "X.....x...x....." }, { 'I', "....X.......X..o" }, { 'H', "x.x.x.x.x.x.x..." } } },
            { "Phonk", 130, 0.0f,
              { { 'K', "X..x..x...x..x.." }, { 'T', "....X.......X..." }, { 'H', "XxxxXxxxXxxxXxxx" } },
              { { 'K', "X..x..x...x..x.." }, { 'T', "....X.......X..." }, { 'H', "XxxxXxxxXxxxXxrr" }, { 'O', "..........x....." } },
              { { 'K', "X..x..x...x..x.." }, { 'T', "....X.......XxxX" }, { 'H', "XxxxXxxxXxxx...." } } },
            { "Beatbox Showcase", 96, 0.08f,
              { { 'K', "X.....x...X....." }, { 'T', "....X.......X..." }, { 'H', "x.x.x.x.x.x.x.x." }, { 'C', "...o...........o" } },
              { { 'K', "X.....x...X....." }, { 'T', "....X.......X..." }, { 'H', "x.x.x.x.x.x....." }, { 'Z', "............x..." }, { 'L', ".......x........" } },
              { { 'K', "X.....x........." }, { 'I', "....X.......X..." }, { 'B', "........x.x....." }, { 'Z', "..............x." }, { 'C', "..x...x........." } } },
        };
        return s;
    }
    inline int find (const std::string& name)
    {
        auto low = [] (std::string t) { std::string o; for (char c : t) if (c != ' ' && c != '-' && c != '&') o += (char) std::tolower ((unsigned char) c); return o; };
        const auto w = low (name); const auto& ss = styles();
        for (int i = 0; i < (int) ss.size(); ++i) if (low (ss[(size_t) i].name) == w) return i;
        for (int i = 0; i < (int) ss.size(); ++i) if (! w.empty() && low (ss[(size_t) i].name).find (w) != std::string::npos) return i;
        if (w == "dnb" || w == "drumnbass" || w == "jungle") return find ("Drum And Bass");
        if (w == "ukgarage" || w == "2step" || w == "twostep") return find ("Garage 2-Step");
        if (w == "dembow") return find ("Reggaeton");
        if (w == "rnb" || w == "r&b") return find ("Slow Jam");
        return -1;
    }
    /** The notes of `bars` bars of a style (4/4, beats from 0). */
    inline std::vector<Note> build (int styleIndex, int bars)
    {
        std::vector<Note> out; const auto& ss = styles();
        if (styleIndex < 0 || styleIndex >= (int) ss.size() || bars < 1) return out;
        const auto& st = ss[(size_t) styleIndex];
        auto wobble = [] (int bar, int step, int pad) { uint32_t h = (uint32_t) (bar * 7919 + step * 104729 + pad * 1299709 + 17); h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; return (float) (h & 0xffff) / 65535.0f * 2.0f - 1.0f; };
        for (int bar = 0; bar < bars; ++bar)
        {
            const auto& lanes = (bars >= 4 && bar % 4 == 3) ? st.fill : (bar % 2 == 0 ? st.a : st.b);
            for (auto& ln : lanes)
            {
                const int pad = padFor (ln.pad); if (pad < 0) continue;
                const std::string steps (ln.steps);
                for (int i = 0; i < 16 && i < (int) steps.size(); ++i)
                {
                    const char c = steps[(size_t) i]; if (c == '.') continue;
                    const double at = bar * 4.0 + i * 0.25 + ((i & 1) ? st.swing * 0.25 : 0.0);
                    const float base = c == 'X' ? 1.0f : c == 'o' ? 0.42f : c == 'r' ? 0.62f : 0.78f;
                    auto vel = [&] (float b, int k) { return (int) std::lround (std::min (127.0f, std::max (20.0f, 127.0f * b * (1.0f + 0.06f * wobble (bar, i * 2 + k, pad))))); };
                    const double len = (pad == 12 || pad == 13) ? 0.5 : 0.22;       // the lip roll and the throat bass last as long as their note
                    if (c == 'r') { out.push_back ({ pad, at, 0.11, vel (base, 0) }); out.push_back ({ pad, bar * 4.0 + i * 0.25 + 0.125, 0.11, vel (base * 1.12f, 1) }); }
                    else out.push_back ({ pad, at, len, vel (base, 0) });
                }
            }
        }
        return out;
    }
}
