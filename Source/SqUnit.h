#pragma once
// SqUnit: where a Voltage plug-in gets "this unit's own parts" from. Every new instance draws a unit number and builds its
// component tolerances from it, so no two instances are quite alike - and the number is kept with the session, so a unit
// stays itself. A beat built by build_beat is the exception (2.51): it draws its units from the beat's seed, so the same
// request builds the same beat, sample for sample, in any session on any day. Message thread only. Pure C++.
#include <cstdint>

namespace SqUnit
{
    inline std::uint64_t& state() { static std::uint64_t s = 0; return s; }
    /** The next unit number (1 to 1,000,000): from the seeded run if one is open, otherwise the draw the caller made. */
    inline int draw (int systemDraw)
    {
        auto& s = state(); if (s == 0) return systemDraw;
        s = s * 6364136223846793005ULL + 1442695040888963407ULL; if (s == 0) s = 1;
        return 1 + (int) ((s >> 33) % 1000000ULL);
    }
    /** While one of these lives, new units are drawn from the seed, in the order they are made. */
    struct Scope
    {
        explicit Scope (std::uint64_t seed) : was (state()) { state() = (seed + 1) * 0x9E3779B97F4A7C15ULL | 1ULL; }
        ~Scope() { state() = was; }
        std::uint64_t was;
    };
}
