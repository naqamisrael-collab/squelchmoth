#pragma once
// SqVoiceTractDsp.h - the voice engine behind Sylph (and, later, the choir and the mouth-drum instruments).
//
// A voice made from nothing: a glottal source (the Liljencrants-Fant flow-derivative pulse, set by the one shape
// number Rd), breath noise that follows the open phase of the folds, a Kelly-Lochbaum waveguide for the throat and
// mouth with a side branch for the nose, noise made at the narrowest point for the hissing consonants, and a short
// burst when a closure lets go. No samples. Plain C++ so the fast test harness can build it without the app.
//
// The tract runs at about twice the audio rate (two steps per output sample at 44.1 / 48 kHz): a waveguide tract's
// length is a whole number of sections, and at the audio rate a section is 7 mm - too coarse to size a throat.

#include <cmath>
#include <cstdint>
#include <vector>
#include <string>
#include <array>
#include <algorithm>
#include <cctype>

namespace SqTract
{
    constexpr double pi = 3.14159265358979323846;
    /** The voice instruments' last stage (2.30): nothing below -3 dBFS is touched; above it the peak is bent over so it
        never passes -0.3 dBFS. A loud note or a hard snare is rounded, not clipped by whatever comes after. */
    inline float softCeiling (float x)
    {
        const float T = 0.708f, C = 0.966f, a = x < 0 ? -x : x;
        if (a <= T) return x;
        const float y = T + (C - T) * std::tanh ((a - T) / (C - T));
        return x < 0 ? -y : y;
    }
    constexpr int maxSections = 72, maxNose = 46;

    struct Rng
    {
        uint32_t s = 0x1234abcdu;
        void seed (uint32_t v)   { s = v ? v : 0x1234abcdu; }
        inline float next()      { s = s * 1664525u + 1013904223u; return (float) (int32_t) s * (1.0f / 2147483648.0f); }
    };

    /** A two-pole band-pass (constant skirt), for shaping noise. */
    struct BandPass
    {
        float b0 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        void set (double sr, double hz, double q)
        {
            const double w = 2.0 * pi * std::min (hz, sr * 0.45) / sr, al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
            b0 = (float) (al / a0); b2 = -b0; a1 = (float) (-2.0 * std::cos (w) / a0); a2 = (float) ((1.0 - al) / a0);
        }
        void reset()   { x1 = x2 = y1 = y2 = 0; }
        inline float process (float x)
        {
            const float y = b0 * x + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1; x1 = x; y2 = y1; y1 = y; return y;
        }
    };

    /** A peak / shelf biquad for the tone controls after the lips. */
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void reset()   { z1 = z2 = 0; }
        void peak (double sr, double hz, double q, double db)
        {
            const double A = std::pow (10.0, db / 40.0), w = 2.0 * pi * std::min (hz, sr * 0.45) / sr, al = std::sin (w) / (2.0 * q), a0 = 1.0 + al / A;
            b0 = (float) ((1.0 + al * A) / a0); b1 = (float) (-2.0 * std::cos (w) / a0); b2 = (float) ((1.0 - al * A) / a0); a1 = b1; a2 = (float) ((1.0 - al / A) / a0);
        }
        void lowShelf (double sr, double hz, double db)
        {
            const double A = std::pow (10.0, db / 40.0), w = 2.0 * pi * std::min (hz, sr * 0.45) / sr, c = std::cos (w), al = std::sin (w) / 2.0 * std::sqrt (2.0), sq = 2.0 * std::sqrt (A) * al;
            const double a0 = (A + 1.0) + (A - 1.0) * c + sq;
            b0 = (float) (A * ((A + 1.0) - (A - 1.0) * c + sq) / a0); b1 = (float) (2.0 * A * ((A - 1.0) - (A + 1.0) * c) / a0); b2 = (float) (A * ((A + 1.0) - (A - 1.0) * c - sq) / a0);
            a1 = (float) (-2.0 * ((A - 1.0) + (A + 1.0) * c) / a0); a2 = (float) (((A + 1.0) + (A - 1.0) * c - sq) / a0);
        }
        void highShelf (double sr, double hz, double db)
        {
            const double A = std::pow (10.0, db / 40.0), w = 2.0 * pi * std::min (hz, sr * 0.45) / sr, c = std::cos (w), al = std::sin (w) / 2.0 * std::sqrt (2.0), sq = 2.0 * std::sqrt (A) * al;
            const double a0 = (A + 1.0) - (A - 1.0) * c + sq;
            b0 = (float) (A * ((A + 1.0) + (A - 1.0) * c + sq) / a0); b1 = (float) (-2.0 * A * ((A - 1.0) + (A + 1.0) * c) / a0); b2 = (float) (A * ((A + 1.0) + (A - 1.0) * c - sq) / a0);
            a1 = (float) (2.0 * ((A - 1.0) - (A + 1.0) * c) / a0); a2 = (float) (((A + 1.0) - (A - 1.0) * c - sq) / a0);
        }
        inline float process (float x)
        {
            const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y;
        }
    };

    //==================================================================================================================
    /** The glottal source: one period of the LF flow derivative, shaped by Rd (0.3 pressed ... 2.7 breathy). */
    struct Glottis
    {
        double phase = 0.0;                 // 0..1 through the period
        double Te = 0.6, eps = 30.0, shift = 0.0, delta = 1.0, omega = 0.0, alpha = 0.0, E0 = 1.0;
        float rd = -1.0f;

        void setRd (float r)
        {
            r = std::min (2.7f, std::max (0.3f, r));
            if (std::abs (r - rd) < 0.002f) return;
            rd = r;
            // Fant's 1995 regressions from Rd to the three shape ratios, then the closed-form solve for the pulse
            const double Ra = -0.01 + 0.048 * r, Rk = 0.224 + 0.118 * r;
            const double Rg = (Rk / 4.0) * (0.5 + 1.2 * Rk) / (0.11 * r - Ra * (0.5 + 1.2 * Rk));
            const double Ta = Ra, Tp = 1.0 / (2.0 * Rg);
            Te = Tp + Tp * Rk;
            eps = 1.0 / Ta; shift = std::exp (-eps * (1.0 - Te)); delta = 1.0 - shift;
            const double rhs = ((1.0 / eps) * (shift - 1.0) + (1.0 - Te) * shift) / delta;
            const double lower = -(Te - Tp) / 2.0 + rhs, upper = -lower;
            omega = pi / Tp;
            const double s = std::sin (omega * Te), y = -pi * s * upper / (Tp * 2.0), z = std::log (std::max (1e-9, y));
            alpha = z / (Tp / 2.0 - Te);
            E0 = -1.0 / (s * std::exp (alpha * Te));
        }
        inline float value (double t) const
        {
            return (float) (t > Te ? (-std::exp (-eps * (t - Te)) + shift) / delta : E0 * std::exp (alpha * t) * std::sin (omega * t));
        }
        /** How open the folds are at this phase, 0..1 - breath noise rides on it. */
        inline float openness (double t) const   { return t < Te ? (float) std::sin (pi * t / Te) : 0.0f; }
    };

    //==================================================================================================================
    /** Where the articulators are. Everything is 0..1 along the tract (glottis to lips) or a diameter in "cm-ish". */
    struct Shape
    {
        float tongueX = 0.55f;      // where the tongue's hump is
        float tongueD = 1.6f;       // the opening at the hump (small = high tongue)
        float mouthD = 1.9f;        // how open the front of the mouth is (jaw)
        float pharynxD = 1.4f;      // how wide the throat is behind the tongue
        float lipD = 1.4f;          // lip opening (small = rounded)
        float velum = 0.0f;         // 0 closed, 1 fully open to the nose
        float consX = 0.9f;         // a consonant's constriction: where
        float consD = 9.0f;         // ...and how open (9 = none, 0 = closed)
    };
    inline Shape mix (const Shape& a, const Shape& b, float t)
    {
        Shape s; auto L = [t] (float x, float y) { return x + (y - x) * t; };
        s.tongueX = L (a.tongueX, b.tongueX); s.tongueD = L (a.tongueD, b.tongueD); s.mouthD = L (a.mouthD, b.mouthD); s.pharynxD = L (a.pharynxD, b.pharynxD);
        s.lipD = L (a.lipD, b.lipD); s.velum = L (a.velum, b.velum); s.consX = b.consX; s.consD = L (a.consD, b.consD); return s;
    }

    /** The waveguide: throat and mouth, with the nose as a side branch. */
    struct Tract
    {
        int n = 44, noseN = 28, noseStart = 17;
        double rate = 96000.0;                       // the tract's own rate
        std::array<float, maxSections + 1> R {}, L {}, jR {}, jL {}, refl {}, d {}, dTarget {}, A {};
        std::array<float, maxNose + 1> nR {}, nL {}, njR {}, njL {}, nRefl {}, nD {}, nA {};
        float rL = 0, rR = 0, rN = 0, velumNow = 0.0f, velumTarget = 0.0f;
        float lipOut = 0, noseOut = 0;
        float glottalRefl = 0.72f, lipRefl = -0.85f, loss = 0.9993f;
        // noise at the constriction
        int noiseAt = 30; float noiseGain = 0.0f;
        float burst = 0.0f, burstDecay = 0.999f; int burstAt = 30; bool hissWithBurst = true, gapBurst = false;      // gapBurst: the singers' rule (2.32); the beatbox keeps the plain burst it was balanced with

        void configure (double tractRate, float lengthCm)
        {
            rate = tractRate;
            n = (int) std::lround (lengthCm * tractRate / 35000.0);          // one section is c / rate long
            n = std::min (maxSections, std::max (16, n));
            noseN = std::min (maxNose, std::max (10, (int) std::lround (n * 28.0 / 44.0)));
            noseStart = std::max (4, n - noseN + 1);
            // the same loss per centimetre whatever the section count
            loss = (float) std::pow (0.9993, 44.0 / n);
            for (int i = 0; i < noseN; ++i)
            {
                const float x = 2.0f * i / (float) noseN;
                nD[(size_t) i] = std::min (1.9f, x < 1.0f ? 0.4f + 1.6f * x : 0.5f + 1.5f * (2.0f - x));
            }
            reset();
        }
        void reset()
        {
            R.fill (0); L.fill (0); jR.fill (0); jL.fill (0); nR.fill (0); nL.fill (0); njR.fill (0); njL.fill (0);
            lipOut = noseOut = 0; burst = 0; noiseGain = 0;
            for (int i = 0; i < n; ++i) d[(size_t) i] = dTarget[(size_t) i];
            velumNow = velumTarget; calcReflections();
        }

        /** Turn articulator positions into a diameter for every section (the targets the tract then moves toward). */
        void setShape (const Shape& s)
        {
            const float larynxEnd = 0.14f;
            for (int i = 0; i < n; ++i)
            {
                const float x = (i + 0.5f) / (float) n;
                float v;
                if (x < larynxEnd) v = 0.62f + 0.25f * (x / larynxEnd);                          // the narrow tube above the folds
                else
                {
                    // throat behind, mouth in front, meeting smoothly around the tongue
                    const float t = std::min (1.0f, std::max (0.0f, (x - 0.30f) / 0.40f)), base = s.pharynxD + (s.mouthD - s.pharynxD) * (t * t * (3.0f - 2.0f * t));
                    const float w = 0.26f, u = (x - s.tongueX) / w;
                    const float hump = std::abs (u) < 1.0f ? 0.5f + 0.5f * (float) std::cos (pi * u) : 0.0f;
                    v = base - (base - s.tongueD) * hump;
                    const float in = std::min (1.0f, (x - larynxEnd) / 0.08f);                      // ease out of the larynx tube
                    v = 0.87f + (v - 0.87f) * in;
                }
                if (x > 0.90f) { const float t = (x - 0.90f) / 0.10f; v = v + (s.lipD - v) * t; }   // the lips
                if (s.consD < 8.0f)
                {
                    const float dist = std::abs (x - s.consX) * (float) n, c = s.consD + std::max (0.0f, dist - 1.0f) * 0.45f;
                    v = std::min (v, c);
                }
                dTarget[(size_t) i] = std::max (0.0f, v);
            }
            velumTarget = s.velum;
            noiseAt = std::min (n - 2, std::max (2, (int) std::lround (s.consX * n)));
        }

        /** Move the tract toward its targets. amount is the fraction of the way to go (per call). */
        void articulate (float amount, float consAmount)
        {
            for (int i = 0; i < n; ++i)
            {
                const float t = dTarget[(size_t) i], c = d[(size_t) i];
                d[(size_t) i] = c + (t - c) * (t < c ? consAmount : amount);                     // closing is quicker than opening
            }
            velumNow += (velumTarget - velumNow) * consAmount;
            calcReflections();
        }
        void calcReflections()
        {
            for (int i = 0; i < n; ++i) A[(size_t) i] = d[(size_t) i] * d[(size_t) i];
            for (int i = 1; i < n; ++i)
                refl[(size_t) i] = A[(size_t) i] < 1e-6f ? 0.999f : (A[(size_t) i - 1] - A[(size_t) i]) / (A[(size_t) i - 1] + A[(size_t) i]);
            nD[0] = 0.02f + velumNow * 0.5f;
            for (int i = 0; i < noseN; ++i) nA[(size_t) i] = nD[(size_t) i] * nD[(size_t) i];
            for (int i = 1; i < noseN; ++i) nRefl[(size_t) i] = (nA[(size_t) i - 1] - nA[(size_t) i]) / (nA[(size_t) i - 1] + nA[(size_t) i]);
            const float sum = A[(size_t) noseStart - 1] + A[(size_t) noseStart] + nA[0] + 1e-9f;
            rL = (2.0f * A[(size_t) noseStart - 1] - sum) / sum; rR = (2.0f * A[(size_t) noseStart] - sum) / sum; rN = (2.0f * nA[0] - sum) / sum;
        }
        /** The smallest opening in front of the larynx, and where: what the hiss and the airflow depend on. */
        float narrowest (int* at = nullptr) const
        {
            float m = 99.0f; int w = 0;
            for (int i = (int) (n * 0.2f); i < n; ++i) if (d[(size_t) i] < m) { m = d[(size_t) i]; w = i; }
            if (at != nullptr) *at = w;
            return m;
        }

        /** One step of the waveguide. in = glottal flow; noise = white-ish noise for the constriction. */
        inline float step (float in, float noise)
        {
            jR[0] = L[0] * glottalRefl + in;
            jL[(size_t) n] = R[(size_t) n - 1] * lipRefl;
            for (int i = 1; i < n; ++i)
            {
                const float w = refl[(size_t) i] * (R[(size_t) i - 1] + L[(size_t) i]);
                jR[(size_t) i] = R[(size_t) i - 1] - w;
                jL[(size_t) i] = L[(size_t) i] + w;
            }
            // the three-way junction where the nose leaves the mouth
            {
                const size_t i = (size_t) noseStart;
                jL[i] = rL * R[i - 1] + (1.0f + rL) * (nL[0] + L[i]);
                jR[i] = rR * L[i] + (1.0f + rR) * (R[i - 1] + nL[0]);
                njR[0] = rN * nL[0] + (1.0f + rN) * (L[i] + R[i - 1]);
            }
            // A burst is air through the gap as it opens, so there is none while the closure is still shut. Before 2.32
            // the noise went in at full level against a closed wall, and the short space in front of it rang up: a T, CH
            // or J before another consonant ("it you", "each way") could come out many times louder than the vowels.
            float bOpen = 1.0f;
            if (gapBurst && burst > 1e-4f) { float m = 9.0f; for (int q = std::max (1, burstAt - 2); q <= std::min (n - 1, burstAt + 1); ++q) m = std::min (m, d[(size_t) q]); bOpen = std::min (1.0f, m * 4.0f); }
            const bool together = burst > 1e-4f && (hissWithBurst || ! gapBurst);
            const float nzB = noise * burst * (gapBurst ? 1.5f : 1.0f) * bOpen, nz = noise * noiseGain * bOpen;
            burst *= burstDecay;
            for (int i = 0; i < n; ++i)
            {
                R[(size_t) i] = jR[(size_t) i] * loss;
                L[(size_t) i] = jL[(size_t) i + 1] * loss;
            }
            if (nz != 0.0f) { const size_t k = (size_t) (together ? burstAt : noiseAt); R[k] += nz * 0.5f; L[k] += nz * 0.5f; }
            if (nzB != 0.0f) { const size_t k = (size_t) burstAt; R[k] += nzB * 0.5f; L[k] += nzB * 0.5f; }
            lipOut = R[(size_t) n - 1];

            njL[(size_t) noseN] = nR[(size_t) noseN - 1] * lipRefl;
            for (int i = 1; i < noseN; ++i)
            {
                const float w = nRefl[(size_t) i] * (nR[(size_t) i - 1] + nL[(size_t) i]);
                njR[(size_t) i] = nR[(size_t) i - 1] - w;
                njL[(size_t) i] = nL[(size_t) i] + w;
            }
            for (int i = 0; i < noseN; ++i)
            {
                nR[(size_t) i] = njR[(size_t) i] * loss;
                nL[(size_t) i] = njL[(size_t) i + 1] * loss;
            }
            noseOut = nR[(size_t) noseN - 1];
            return lipOut + noseOut;
        }
    };

    //==================================================================================================================
    // Speech sounds
    enum Ph : uint8_t { AA, AE, AH, AO, AW, AY, EH, ER, EY, IH, IY, OW, OY, UH, UW, AX,
                        B, CH, D, DH, F, G, HH, JH, K, L, M, N, NG, P, R, S, SH, T, TH, V, W, Y, Z, ZH, SIL, numPh };
    inline bool isVowel (Ph p)   { return p <= AX; }
    inline const char* phName (Ph p)
    {
        static const char* nm[] = { "AA","AE","AH","AO","AW","AY","EH","ER","EY","IH","IY","OW","OY","UH","UW","AX",
                                    "B","CH","D","DH","F","G","HH","JH","K","L","M","N","NG","P","R","S","SH","T","TH","V","W","Y","Z","ZH","SIL" };
        return nm[(int) p];
    }
    inline int phFromName (const std::string& s)
    {
        for (int i = 0; i < (int) numPh; ++i) if (s == phName ((Ph) i)) return i;
        return -1;
    }

    /** The vowel shapes. Found by search, not by ear: tests/tract_test.cpp --fit moves the five articulators until
        the tract's own first two resonances land on Peterson and Barney's formants for each vowel, starting from the
        shape a phonetics text draws and charged for leaving it (the formants alone are satisfied by shapes no mouth
        makes). The third resonance comes out about a tenth high on every vowel - a property of this shape model. */
    struct VowelShape { float tongueX, tongueD, mouthD, pharynxD, lipD; };
    inline const VowelShape& vowelShape (Ph p)
    {
        static const VowelShape v[] = {
            /* AA */ { 0.277f, 0.300f, 2.473f, 1.013f, 2.080f },   //  750 1077 for 730 1090
            /* AE */ { 0.589f, 0.892f, 2.787f, 1.377f, 1.923f },   //  688 1804 for 660 1720
            /* AH */ { 0.524f, 0.405f, 2.543f, 0.655f, 1.130f },   //  649 1222 for 640 1190
            /* AO */ { 0.329f, 0.300f, 1.355f, 1.411f, 0.548f },   //  596  868 for 570  840
            /* AW */ { 0.277f, 0.300f, 2.473f, 1.013f, 2.080f },   //  AA, gliding to UH
            /* AY */ { 0.277f, 0.300f, 2.473f, 1.013f, 2.080f },   //  AA, gliding to IH
            /* EH */ { 0.610f, 0.695f, 2.437f, 1.539f, 1.609f },   //  545 1911 for 530 1840
            /* ER */ { 0.628f, 0.309f, 1.725f, 0.530f, 0.402f },   //  495 1351 for 490 1350
            /* EY */ { 0.628f, 0.629f, 2.119f, 1.783f, 1.524f },   //  448 2102 for 440 2050
            /* IH */ { 0.627f, 0.490f, 2.032f, 1.733f, 1.323f },   //  393 2051 for 390 1990
            /* IY */ { 0.833f, 0.502f, 1.168f, 2.234f, 1.593f },   //  271 2262 for 270 2290
            /* OW */ { 0.348f, 0.300f, 0.983f, 1.718f, 0.350f },   //  485  900 for 470  900
            /* OY */ { 0.329f, 0.300f, 1.355f, 1.411f, 0.548f },   //  AO, gliding to IH
            /* UH */ { 0.356f, 0.386f, 0.913f, 2.014f, 0.350f },   //  455 1030 for 440 1020
            /* UW */ { 0.408f, 0.300f, 1.025f, 2.793f, 0.350f },   //  314  885 for 300  870
            /* AX */ { 0.563f, 0.418f, 2.127f, 1.149f, 1.177f } }; //  509 1542 for 500 1500
        return v[(int) std::min (p, AX)];
    }
    /** The second half of a diphthong (or the vowel itself). */
    inline Ph glideTo (Ph p)   { return p == AY || p == EY || p == OY ? IH : p == AW || p == OW ? UH : p; }

    struct Consonant
    {
        float x = 0.9f, d = 0.0f;       // place and opening (0 = a stop)
        bool voiced = false, nasal = false, stop = false, lips = false;
        float noise = 0.0f;             // hiss level
        float hissHz = 4000.0f;         // centre of the hiss
        float ms = 70.0f;               // how long it is held
        int shapeLike = -1;             // an approximant is a brief vowel shape (W = UW, Y = IY, R = ER)
        float aspirate = 0.0f;          // breath after the release (P T K), or all there is (HH)
    };
    inline Consonant consonant (Ph p)
    {
        Consonant c;
        switch (p)
        {
            case P:  c.x = 0.985f; c.stop = true; c.lips = true; c.ms = 75; c.aspirate = 0.7f; c.hissHz = 1200; break;
            case B:  c.x = 0.985f; c.stop = true; c.lips = true; c.voiced = true; c.ms = 60; c.hissHz = 900; break;
            case M:  c.x = 0.985f; c.stop = true; c.lips = true; c.voiced = true; c.nasal = true; c.ms = 80; break;
            case T:  c.x = 0.87f; c.stop = true; c.ms = 65; c.aspirate = 0.7f; c.hissHz = 4500; break;
            case D:  c.x = 0.87f; c.stop = true; c.voiced = true; c.ms = 50; c.hissHz = 3800; break;
            case N:  c.x = 0.87f; c.stop = true; c.voiced = true; c.nasal = true; c.ms = 70; break;
            case K:  c.x = 0.62f; c.stop = true; c.ms = 70; c.aspirate = 0.8f; c.hissHz = 2200; break;
            case G:  c.x = 0.62f; c.stop = true; c.voiced = true; c.ms = 55; c.hissHz = 1900; break;
            case NG: c.x = 0.62f; c.stop = true; c.voiced = true; c.nasal = true; c.ms = 80; break;
            case F:  c.x = 0.975f; c.d = 0.16f; c.noise = 0.35f; c.hissHz = 4800; c.ms = 95; break;
            case V:  c.x = 0.975f; c.d = 0.20f; c.noise = 0.16f; c.hissHz = 5500; c.voiced = true; c.ms = 70; break;
            case TH: c.x = 0.93f; c.d = 0.18f; c.noise = 0.28f; c.hissHz = 5200; c.ms = 90; break;
            case DH: c.x = 0.93f; c.d = 0.22f; c.noise = 0.12f; c.hissHz = 6000; c.voiced = true; c.ms = 55; break;
            case S:  c.x = 0.88f; c.d = 0.12f; c.noise = 1.00f; c.hissHz = 5000; c.ms = 105; break;
            case Z:  c.x = 0.88f; c.d = 0.15f; c.noise = 0.45f; c.hissHz = 4800; c.voiced = true; c.ms = 80; break;
            case SH: c.x = 0.79f; c.d = 0.16f; c.noise = 0.90f; c.hissHz = 3400; c.ms = 110; break;
            case ZH: c.x = 0.79f; c.d = 0.19f; c.noise = 0.40f; c.hissHz = 3200; c.voiced = true; c.ms = 80; break;
            case CH: c.x = 0.80f; c.stop = true; c.ms = 55; c.noise = 0.9f; c.hissHz = 3600; c.aspirate = 0.3f; break;     // the stop; the hiss follows it
            case JH: c.x = 0.80f; c.stop = true; c.voiced = true; c.ms = 45; c.noise = 0.4f; c.hissHz = 3300; break;
            case HH: c.d = 9.0f; c.aspirate = 1.0f; c.ms = 75; break;
            case L:  c.x = 0.87f; c.d = 0.42f; c.voiced = true; c.ms = 65; break;
            case R:  c.shapeLike = ER; c.voiced = true; c.ms = 70; c.d = 9.0f; break;
            case W:  c.shapeLike = UW; c.voiced = true; c.ms = 65; c.d = 9.0f; break;
            case Y:  c.shapeLike = IY; c.voiced = true; c.ms = 55; c.d = 9.0f; break;
            default: c.d = 9.0f; c.ms = 40; break;
        }
        return c;
    }

    //==================================================================================================================
    // Words to sounds. A compact set of English letter-to-sound rules with the commonest exceptions spelled out;
    // anything in [square brackets] is taken as the sounds themselves, e.g. [HH AH L OW].
    struct Syllable { std::vector<Ph> onset, coda; Ph vowel = AH; std::string text; int stress = 0; bool phraseEnd = false, question = false; };     // stress: 1 the word's main beat, 2 a lesser one, 0 none (2.29); 3 a word leaned on (2.31)

    /** A full pronouncing dictionary, when the app has one loaded (Sylph installs it): word in lower case -> sounds. */
    using DictLookup = bool (*) (const std::string& word, std::vector<Ph>& out, std::vector<uint8_t>* stress);      // stress: one entry a sound, 0 / 1 / 2 on the vowels
    inline DictLookup& dictionary()   { static DictLookup f = nullptr; return f; }

    inline void lettersToSounds (const std::string& wordIn, std::vector<Ph>& out, std::vector<uint8_t>* stress = nullptr)
    {
        std::string w, wa; for (char ch : wordIn) { if (std::isalpha ((unsigned char) ch)) { w += (char) std::tolower ((unsigned char) ch); wa += (char) std::tolower ((unsigned char) ch); } else if (ch == '\'') wa += ch; }
        if (w.empty()) return;
        if (auto f = dictionary(); f != nullptr && (f (wa, out, stress) || (wa != w && f (w, out, stress)))) return;
        struct Ex { const char* w; std::initializer_list<Ph> p; };
        static const Ex ex[] = {
            { "the", { DH, AX } }, { "a", { AX } }, { "i", { AY } }, { "you", { Y, UW } }, { "to", { T, UW } }, { "do", { D, UW } }, { "of", { AH, V } }, { "one", { W, AH, N } },
            { "two", { T, UW } }, { "was", { W, AH, Z } }, { "are", { AA, R } }, { "were", { W, ER } }, { "have", { HH, AE, V } }, { "love", { L, AH, V } }, { "come", { K, AH, M } },
            { "some", { S, AH, M } }, { "said", { S, EH, D } }, { "says", { S, EH, Z } }, { "what", { W, AH, T } }, { "who", { HH, UW } }, { "your", { Y, AO, R } }, { "they", { DH, EY } },
            { "there", { DH, EH, R } }, { "their", { DH, EH, R } }, { "where", { W, EH, R } }, { "here", { HH, IY, R } }, { "know", { N, OW } }, { "heart", { HH, AA, R, T } },
            { "world", { W, ER, L, D } }, { "girl", { G, ER, L } }, { "night", { N, AY, T } }, { "light", { L, AY, T } }, { "right", { R, AY, T } }, { "eye", { AY } }, { "eyes", { AY, Z } },
            { "baby", { B, EY, B, IY } }, { "money", { M, AH, N, IY } }, { "people", { P, IY, P, AX, L } }, { "again", { AX, G, EH, N } }, { "been", { B, IH, N } }, { "only", { OW, N, L, IY } },
            { "every", { EH, V, R, IY } }, { "want", { W, AA, N, T } }, { "would", { W, UH, D } }, { "could", { K, UH, D } }, { "should", { SH, UH, D } }, { "through", { TH, R, UW } },
            { "though", { DH, OW } }, { "enough", { IH, N, AH, F } }, { "woman", { W, UH, M, AX, N } }, { "women", { W, IH, M, IH, N } }, { "ocean", { OW, SH, AX, N } }, { "fire", { F, AY, ER } },
            { "hello", { HH, AX, L, OW } }, { "daisy", { D, EY, Z, IY } }, { "answer", { AE, N, S, ER } }, { "crazy", { K, R, EY, Z, IY } }, { "over", { OW, V, ER } }, { "into", { IH, N, T, UW } },
            { "oh", { OW } }, { "ooh", { UW } }, { "ah", { AA } }, { "la", { L, AA } }, { "na", { N, AA } }, { "yeah", { Y, AE } }, { "hey", { HH, EY } }, { "me", { M, IY } }, { "be", { B, IY } },
            { "we", { W, IY } }, { "he", { HH, IY } }, { "she", { SH, IY } }, { "my", { M, AY } }, { "by", { B, AY } }, { "no", { N, OW } }, { "so", { S, OW } }, { "go", { G, OW } },
            { "give", { G, IH, V } }, { "live", { L, IH, V } }, { "done", { D, AH, N } }, { "gone", { G, AO, N } }, { "move", { M, UW, V } }, { "sure", { SH, UH, R } }, { "sugar", { SH, UH, G, ER } },
            { "music", { M, Y, UW, Z, IH, K } }, { "beautiful", { B, Y, UW, T, IH, F, AX, L } }, { "time", { T, AY, M } }, { "half", { HH, AE, F } }, { "walk", { W, AO, K } }, { "talk", { T, AO, K } } };
        for (auto& e : ex) if (w == e.w) { out.insert (out.end(), e.p.begin(), e.p.end()); return; }

        auto vow = [] (char c) { return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == 'y'; };
        const int n = (int) w.size();
        auto at = [&] (int i) -> char { return i >= 0 && i < n ? w[(size_t) i] : ' '; };
        auto has = [&] (int i, const char* s) { for (int k = 0; s[k]; ++k) if (at (i + k) != s[k]) return false; return true; };
        // a silent final e makes the vowel before the last consonant long
        const bool magicE = n >= 3 && w[(size_t) n - 1] == 'e' && ! vow (w[(size_t) n - 2]) && vow (w[(size_t) n - 3]) && w[(size_t) n - 3] != 'e';
        int nVowels = 0;
        for (int i = 0; i < n;)
        {
            const char c = at (i);
            const bool longV = magicE && i == n - 3;
            auto addV = [&] (Ph p) { out.push_back (p); ++nVowels; };
            // vowel groups first
            if (has (i, "igh")) { addV (AY); i += 3; continue; }
            if (has (i, "tion") || has (i, "sion")) { out.push_back (SH); addV (AX); out.push_back (N); i += 4; continue; }
            if (has (i, "ee") || has (i, "ea")) { addV (IY); i += 2; continue; }
            if (has (i, "oo")) { addV (at (i + 2) == 'k' || at (i + 2) == 'd' ? UH : UW); i += 2; continue; }
            if (has (i, "ou") || has (i, "ow")) { addV (c == 'o' && at (i + 1) == 'w' && i + 2 >= n ? OW : AW); i += 2; continue; }
            if (has (i, "ai") || has (i, "ay") || has (i, "ey")) { addV (EY); i += 2; continue; }
            if (has (i, "oi") || has (i, "oy")) { addV (OY); i += 2; continue; }
            if (has (i, "au") || has (i, "aw")) { addV (AO); i += 2; continue; }
            if (has (i, "oa")) { addV (OW); i += 2; continue; }
            if (has (i, "ie")) { addV (i + 2 >= n ? AY : IY); i += 2; continue; }
            if (has (i, "ue") || has (i, "ew")) { addV (UW); i += 2; continue; }
            if (has (i, "er") || has (i, "ir") || has (i, "ur")) { if (! vow (at (i + 2))) { addV (ER); i += 2; continue; } }
            if (has (i, "ar") && ! vow (at (i + 2))) { addV (AA); out.push_back (R); i += 2; continue; }
            if (has (i, "or") && ! vow (at (i + 2))) { addV (AO); out.push_back (R); i += 2; continue; }
            // consonant groups
            if (has (i, "tch")) { out.push_back (CH); i += 3; continue; }
            if (has (i, "ch")) { out.push_back (CH); i += 2; continue; }
            if (has (i, "sh")) { out.push_back (SH); i += 2; continue; }
            if (has (i, "th")) { out.push_back (i == 0 && (has (i, "the") || has (i, "thi") || has (i, "tha")) && n <= 5 ? DH : TH); i += 2; continue; }
            if (has (i, "ph")) { out.push_back (F); i += 2; continue; }
            if (has (i, "wh")) { out.push_back (W); i += 2; continue; }
            if (has (i, "ck")) { out.push_back (K); i += 2; continue; }
            if (has (i, "ng")) { out.push_back (NG); i += 2; continue; }
            if (has (i, "qu")) { out.push_back (K); out.push_back (W); i += 2; continue; }
            if (has (i, "kn") && i == 0) { out.push_back (N); i += 2; continue; }
            if (has (i, "wr") && i == 0) { out.push_back (R); i += 2; continue; }
            if (has (i, "gh")) { i += 2; continue; }
            if (i + 1 < n && c == at (i + 1) && ! vow (c)) { ++i; continue; }                      // a doubled consonant is one sound
            switch (c)
            {
                case 'a': addV (longV ? EY : (i == n - 1 && n > 1 ? AX : AE)); break;
                case 'e': if (i == n - 1 && nVowels > 0) break;                                    // silent final e
                          addV (longV ? IY : (i == n - 1 ? IY : EH)); break;
                case 'i': addV (longV ? AY : IH); break;
                case 'o': addV (longV ? OW : (i == n - 1 ? OW : AA)); break;
                case 'u': addV (longV ? UW : AH); break;
                case 'y': if (i == 0) out.push_back (Y); else addV (i == n - 1 ? (nVowels == 0 ? AY : IY) : IH); break;
                case 'b': out.push_back (B); break;
                case 'c': out.push_back (at (i + 1) == 'e' || at (i + 1) == 'i' || at (i + 1) == 'y' ? S : K); break;
                case 'd': out.push_back (D); break;
                case 'f': out.push_back (F); break;
                case 'g': out.push_back ((at (i + 1) == 'e' || at (i + 1) == 'i') && i > 0 ? JH : G); break;
                case 'h': out.push_back (HH); break;
                case 'j': out.push_back (JH); break;
                case 'k': out.push_back (K); break;
                case 'l': out.push_back (L); break;
                case 'm': out.push_back (M); break;
                case 'n': out.push_back (N); break;
                case 'p': out.push_back (P); break;
                case 'r': out.push_back (R); break;
                case 's': out.push_back (i == n - 1 && i > 0 && (vow (at (i - 1)) || at (i - 1) == 'd' || at (i - 1) == 'g' || at (i - 1) == 'b' || at (i - 1) == 'l' || at (i - 1) == 'm' || at (i - 1) == 'n' || at (i - 1) == 'r' || at (i - 1) == 'v') ? Z : S); break;
                case 't': out.push_back (T); break;
                case 'v': out.push_back (V); break;
                case 'w': out.push_back (W); break;
                case 'x': out.push_back (K); out.push_back (S); break;
                case 'z': out.push_back (Z); break;
                default: break;
            }
            ++i;
        }
        if (nVowels == 0) out.push_back (AX);
    }

    /** Text to syllables: one vowel each. Consonants before a vowel belong to it; what is left at the end of a word
        closes its last syllable. "~" holds the vowel of the syllable before across another note; "-" is ignored. */

    /** Spanish words to sounds (2.31), by rule - Spanish spelling says how a word is said. Latin American: c before
        e / i and z are S, ll is Y. The vowels use the nearest shapes this mouth has (a AA, e EH, i IY, o AO, u UW).
        Stress: the written accent, else the next-to-last syllable when the word ends in a vowel, n or s, else the last. */
    inline void spanishToSounds (const std::string& wordIn, std::vector<Ph>& out, std::vector<uint8_t>* stress)
    {
        // to one byte a letter: accented vowels become capitals, n-tilde '~', u-diaeresis 'w'
        std::string w;
        for (size_t i = 0; i < wordIn.size(); ++i)
        {
            const unsigned char c = (unsigned char) wordIn[i];
            if (c == 0xC3 && i + 1 < wordIn.size())
            {
                const unsigned char d = (unsigned char) wordIn[++i];
                switch (d) { case 0xA1: case 0x81: w += 'A'; break; case 0xA9: case 0x89: w += 'E'; break; case 0xAD: case 0x8D: w += 'I'; break; case 0xB3: case 0x93: w += 'O'; break;
                             case 0xBA: case 0x9A: w += 'U'; break; case 0xB1: case 0x91: w += '~'; break; case 0xBC: case 0x9C: w += 'w'; break; default: break; }
            }
            else if (c < 0x80 && std::isalpha (c)) w += (char) std::tolower (c);
        }
        if (w.empty()) return;
        auto isV = [] (char c) { return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == 'A' || c == 'E' || c == 'I' || c == 'O' || c == 'U'; };
        auto vowelPh = [] (char c) { switch (std::tolower ((unsigned char) c)) { case 'a': return AA; case 'e': return EH; case 'i': return IY; case 'o': return AO; default: return UW; } };
        std::vector<Ph> ph; std::vector<int> accentAt;      // accentAt: index into ph of a vowel written with an accent
        const size_t n = w.size();
        for (size_t i = 0; i < n; ++i)
        {
            const char c = w[i], nx = i + 1 < n ? w[i + 1] : 0, n2 = i + 2 < n ? w[i + 2] : 0;
            const bool soft = nx == 'e' || nx == 'i' || nx == 'E' || nx == 'I';
            if (isV (c))
            {
                const bool accented = std::isupper ((unsigned char) c) != 0;
                // an unstressed i or u before another vowel is a glide
                if (! accented && (c == 'i' || c == 'u') && isV (nx)) { ph.push_back (c == 'i' ? Y : W); continue; }
                // a vowel with an unstressed i or u after it (and no vowel after that) is one sound
                if ((nx == 'i' || nx == 'u' || (nx == 'y' && i + 2 >= n)) && ! isV (n2))
                {
                    const char v = (char) std::tolower ((unsigned char) c); Ph d = SIL;
                    if (v == 'a' && nx != 'u') d = AY; else if (v == 'e' && nx != 'u') d = EY; else if (v == 'o' && nx != 'u') d = OY; else if (v == 'a' && nx == 'u') d = AW;
                    if (d != SIL) { if (accented) accentAt.push_back ((int) ph.size()); ph.push_back (d); ++i; continue; }
                }
                if (accented) accentAt.push_back ((int) ph.size());
                ph.push_back (vowelPh (c)); continue;
            }
            switch (c)
            {
                case 'h': break;
                case 'c': if (nx == 'h') { ph.push_back (CH); ++i; } else ph.push_back (soft ? S : K); break;
                case 'q': ph.push_back (K); if (nx == 'u') ++i; break;
                case 'g': if (nx == 'u' && (n2 == 'e' || n2 == 'i' || n2 == 'E' || n2 == 'I')) { ph.push_back (G); ++i; } else if (nx == 'w') { ph.push_back (G); ph.push_back (W); ++i; } else ph.push_back (soft ? HH : G); break;
                case 'j': ph.push_back (HH); break;
                case 'l': if (nx == 'l') { ph.push_back (Y); ++i; } else ph.push_back (L); break;
                case '~': ph.push_back (N); ph.push_back (Y); break;
                case 'r': ph.push_back (R); if (nx == 'r') ++i; break;
                case 'v': case 'b': ph.push_back (B); break;
                case 'z': ph.push_back (S); break;
                case 'x': ph.push_back (K); ph.push_back (S); break;
                case 'y': if (i + 1 >= n || ! isV (nx)) ph.push_back (IY); else ph.push_back (Y); break;
                case 'w': ph.push_back (W); break;
                case 'd': ph.push_back (D); break; case 'f': ph.push_back (F); break; case 'k': ph.push_back (K); break; case 'm': ph.push_back (M); break;
                case 'n': ph.push_back (N); break; case 'p': ph.push_back (P); break; case 's': ph.push_back (S); break; case 't': ph.push_back (T); break;
                default: break;
            }
        }
        std::vector<int> vowels; for (int k = 0; k < (int) ph.size(); ++k) if (isVowel (ph[(size_t) k])) vowels.push_back (k);
        int stressed = -1;
        if (! accentAt.empty()) stressed = accentAt.front();
        else if (! vowels.empty())
        {
            const char last = w.back(); const bool penult = isV (last) || last == 'n' || last == 's';
            stressed = vowels.size() >= 2 && penult ? vowels[vowels.size() - 2] : vowels.back();
        }
        for (int k = 0; k < (int) ph.size(); ++k) { out.push_back (ph[(size_t) k]); if (stress != nullptr) stress->push_back ((uint8_t) (k == stressed ? 1 : 0)); }
    }

    /** Words to syllables. "es:" at the very start reads the words as Spanish ("en:" as English, the default). A word in
        CAPITALS or between *stars* is leaned on (stress 3). A phrase ends at , . ! ? ; : and a ? makes it a question. */
    inline std::vector<Syllable> toSyllables (const std::string& textIn)
    {
        std::vector<Syllable> out;
        int lang = 0; std::string text = textIn;
        { size_t k = 0; while (k < text.size() && std::isspace ((unsigned char) text[k])) ++k;
          if (text.compare (k, 3, "es:") == 0 || text.compare (k, 3, "ES:") == 0) { lang = 1; text = text.substr (k + 3); }
          else if (text.compare (k, 3, "en:") == 0 || text.compare (k, 3, "EN:") == 0) text = text.substr (k + 3); }
        size_t i = 0; const size_t n = text.size();
        while (i < n)
        {
            while (i < n && (std::isspace ((unsigned char) text[i]) || text[i] == ',' || text[i] == '.' || text[i] == '!' || text[i] == '?' || text[i] == '-' || text[i] == ';' || text[i] == ':'))
            { if (text[i] != '-' && ! std::isspace ((unsigned char) text[i]) && ! out.empty()) { out.back().phraseEnd = true; if (text[i] == '?') out.back().question = true; } ++i; }
            if (i >= n) break;
            std::vector<Ph> ph; std::vector<uint8_t> st; std::string word; bool spelled = false, leaned = false;
            if (text[i] == '~') { ++i; Syllable s; if (! out.empty()) s.vowel = glideTo (out.back().vowel); s.text = "~"; out.push_back (s); continue; }
            if (text[i] == '[')
            {
                const size_t e = text.find (']', i); const std::string body = text.substr (i + 1, (e == std::string::npos ? n : e) - i - 1);
                size_t k = 0;
                while (k < body.size())
                {
                    while (k < body.size() && std::isspace ((unsigned char) body[k])) ++k;
                    std::string t; while (k < body.size() && ! std::isspace ((unsigned char) body[k])) t += (char) std::toupper ((unsigned char) body[k++]);
                    int digit = -1; while (! t.empty() && std::isdigit ((unsigned char) t.back())) { digit = t.back() - '0'; t.pop_back(); }
                    const int p = phFromName (t); if (p >= 0 && p != SIL) { ph.push_back ((Ph) p); st.push_back ((uint8_t) (digit == 1 || digit == 2 ? digit : 0)); spelled = spelled || digit >= 0; }
                }
                word = "[" + body + "]"; i = e == std::string::npos ? n : e + 1;
            }
            else
            {
                while (i < n && ! std::isspace ((unsigned char) text[i]) && text[i] != '[' && text[i] != '~' && text[i] != '-' && text[i] != ',' && text[i] != '!' && text[i] != '?' && text[i] != ';' && text[i] != ':' && ! (text[i] == '.' && (i + 1 >= n || std::isspace ((unsigned char) text[i + 1])))) word += text[i++];
                // a word in CAPITALS or between *stars* is leaned on
                { int letters = 0, upper = 0; for (char ch : word) if ((unsigned char) ch < 0x80 && std::isalpha ((unsigned char) ch)) { ++letters; if (std::isupper ((unsigned char) ch)) ++upper; }
                  if (word.find ('*') != std::string::npos) { leaned = true; std::string w2; for (char ch : word) if (ch != '*') w2 += ch; word = w2; } else if (letters >= 2 && upper == letters) leaned = true; }
                if (lang == 1) spanishToSounds (word, ph, &st); else lettersToSounds (word, ph, &st);
            }
            if (ph.empty()) continue;
            const size_t first = out.size(); Syllable cur; bool have = false; std::vector<Ph> pending;
            for (size_t k = 0; k < ph.size(); ++k)
            {
                if (isVowel (ph[k]))
                {
                    if (have)
                    {
                        // consonants between two vowels: the last one starts the next syllable, the rest close this one
                        // (two that begin a syllable together - a stop or S before L R W Y - go over as a pair)
                        size_t take = pending.empty() ? 0 : 1;
                        if (pending.size() >= 2) { const Ph a = pending[pending.size() - 2], b = pending.back(); if ((b == L || b == R || b == W || b == Y) && a != L && a != R && a != N && a != M && a != NG) take = 2; if (a == S && (b == T || b == P || b == K)) take = 2; }
                        cur.coda.assign (pending.begin(), pending.end() - (long) take);
                        out.push_back (cur); cur = Syllable();
                        cur.onset.assign (pending.end() - (long) take, pending.end());
                    }
                    else cur.onset = pending;
                    pending.clear(); cur.vowel = ph[k]; have = true;
                }
                else pending.push_back (ph[k]);
            }
            if (have) { cur.coda = pending; out.push_back (cur); }
            else if (! out.empty()) out.back().coda.insert (out.back().coda.end(), pending.begin(), pending.end());
            if (out.size() > first) out[first].text = word;
            // stress: from the dictionary or the digits in a spelling; otherwise a word of one syllable carries a beat
            // unless it is one of the small joining words, and a longer word by rule carries it on its first syllable
            {
                size_t vi = 0; bool any = false;
                if (st.size() == ph.size()) for (size_t k = 0; k < ph.size(); ++k) if (isVowel (ph[k])) { if (first + vi < out.size()) { out[first + vi].stress = st[k]; any = any || st[k] != 0; } ++vi; }
                const size_t count = out.size() - first;
                static const char* small[] = { "a", "an", "the", "of", "to", "in", "on", "at", "for", "and", "or", "but", "is", "it", "as", "by", "with", "from", "that", "was", "are", "be", "am", "i'm", "it's", "if", "so", "than", "then", "can", "will", "would", "could", "has", "have", "had", "do", "does", "did", "her", "his", "its", "our", "their", "my", "your", "me", "we", "us", "he", "she", "they", "them", "you" };
                std::string low; for (char ch : word) low += (char) std::tolower ((unsigned char) ch);
                bool isSmall = false; for (auto* w : small) if (low == w) isSmall = true;
                if (lang == 1)
                {
                    static const char* chico[] = { "el", "la", "los", "las", "de", "del", "en", "y", "a", "al", "que", "un", "una", "mi", "tu", "su", "se", "me", "te", "lo", "le", "con", "por", "para", "es", "o", "si", "no" };
                    isSmall = false; for (auto* w : chico) if (low == w) isSmall = true; spelled = true;      // Spanish stress is already decided by its own rule
                    if (count == 1 && isSmall) out[first].stress = 0;
                }
                if (count == 1) out[first].stress = isSmall ? 0 : (spelled || any ? out[first].stress : 1);
                else if (count > 1 && ! any && ! spelled) out[first].stress = 1;
                if (count == 1 && ! isSmall && ! spelled && out[first].stress == 0) out[first].stress = 1;
                if (leaned && count > 0) { size_t at = first; for (size_t k = first; k < out.size(); ++k) if (out[k].stress == 1) { at = k; break; } out[at].stress = 3; }
            }
        }
        if (! out.empty()) out.back().phraseEnd = true;
        return out;
    }

    /** A syllable with nothing to allocate: what the audio thread is handed. */
    struct Syl
    {
        static constexpr int maxC = 6;
        Ph onset[maxC] {}, coda[maxC] {}; uint8_t nOnset = 0, nCoda = 0; Ph vowel = AH; uint8_t stress = 0; bool phraseEnd = false, question = false; float phrasePos = 0.0f;
        Syl() = default;
        Syl (const Syllable& s) : vowel (s.vowel), stress ((uint8_t) s.stress), phraseEnd (s.phraseEnd), question (s.question)
        {
            for (Ph p : s.onset) if (nOnset < maxC) onset[nOnset++] = p;
            for (Ph p : s.coda)  if (nCoda < maxC)  coda[nCoda++] = p;
        }
    };

    //==================================================================================================================
    /** What the performer asks for; read once per chunk. */
    struct Controls
    {
        float air = 0.6f;          // lung pressure 0..1
        float effort = 0.45f;      // 0 breathy ... 1 pressed
        float breath = 0.15f;      // extra breath noise
        float rough = 0.0f;        // irregular periods
        float fry = 0.0f;          // every other period weak
        float nasal = 0.1f;        // how open the nose stays in vowels
        float movement = 1.0f;     // how far the mouth travels from neutral
        float consonants = 1.0f;   // consonant level
        float vibRate = 5.6f, vibCents = 35.0f, vibDelay = 0.35f;
        float drift = 6.0f;        // cents of slow wander
        float scoop = 40.0f;       // cents below the note at its start
        float attack = 0.025f, release = 0.18f;
        float speed = 1.0f;        // articulation speed
    };

    /** One singer: the source, the tract and the timing of the sounds of a syllable. */
    struct Singer
    {
        Tract tract; Glottis glottis; Rng rng; BandPass aspBp, hissBp, hissBp2;
        double sr = 48000.0; int steps = 2; float lengthCm = 16.5f;
        Controls c;
        // pitch
        double hz = 220.0; float vibPhase = 0, noteAge = 0, driftNow = 0, driftTarget = 0, driftTimer = 0, jitter = 0; bool weakPeriod = false;
        // the syllable being sung
        struct Event { Ph ph; float left; };
        /** The consonants still to play before (onset) or after (coda) the vowel. Fixed size: nothing is allocated. */
        struct Queue
        {
            static constexpr int cap = Syl::maxC * 2;      // the closing sounds of one syllable and the opening sounds of the next (2.28)
            Event e[cap] {}; int head = 0, count = 0;
            void clear()                  { head = count = 0; }
            bool empty() const            { return count == 0; }
            void push_back (Event v)      { if (count < cap) e[(head + count++) % cap] = v; }
            Event& front()                { return e[head]; }
            void pop()                    { head = (head + 1) % cap; --count; }
        } queue;
        Syl syl; bool haveSyl = false, inVowel = false, closing = false, gateOn = false;
        Shape shape, vowelA, vowelB; float vowelAge = 0, glideAt = 0.09f;
        float voiceAmp = 0, voiceTarget = 0, aspAmp = 0, aspTarget = 0, hissTarget = 0, hissNow = 0, hissHz = 4000, vot = 0;
        float level = 0;                   // output follower, for the display
        float hissLp1 = 0, hissLp2 = 0, hissLpCoef = 0.3f;
        bool finished = true;

        void prepare (double rate, float cm, uint32_t seed)
        {
            sr = rate; steps = rate < 80000.0 ? 2 : 1; lengthCm = cm; rng.seed (seed);
            tract.configure (rate * steps, cm); tract.gapBurst = true;
            aspBp.set (rate * steps, 1100.0, 0.6); hissBp.set (rate * steps, hissHz, 1.4); hissBp2.set (rate * steps, hissHz, 1.4);
            shape = neutral(); tract.setShape (shape); tract.reset();
            glottis.setRd (1.0f); glottis.phase = 0; voiceAmp = aspAmp = hissNow = 0; hissLp1 = hissLp2 = 0; aspBp.reset(); hissBp.reset(); hissBp2.reset(); queue.clear(); finished = true; inVowel = closing = gateOn = false;
            vibPhase = noteAge = driftNow = driftTarget = driftTimer = 0; weakPeriod = false;
        }
        void setLength (float cm)
        {
            if (std::abs (cm - lengthCm) < 0.05f) return;
            lengthCm = cm; const auto keep = tract.dTarget; (void) keep;
            tract.configure (sr * steps, cm); tract.setShape (shape); tract.reset();
        }
        static Shape neutral()   { Shape s; auto& v = vowelShape (AX); s.tongueX = v.tongueX; s.tongueD = v.tongueD; s.mouthD = v.mouthD; s.pharynxD = v.pharynxD; s.lipD = v.lipD; return s; }
        Shape shapeFor (Ph p) const
        {
            const auto& v = vowelShape (p); const auto n = neutral(); const float m = c.movement;
            Shape s; s.tongueX = n.tongueX + (v.tongueX - n.tongueX) * m; s.tongueD = std::max (0.25f, n.tongueD + (v.tongueD - n.tongueD) * m);
            s.mouthD = n.mouthD + (v.mouthD - n.mouthD) * m; s.pharynxD = std::max (0.5f, n.pharynxD + (v.pharynxD - n.pharynxD) * m); s.lipD = std::max (0.3f, n.lipD + (v.lipD - n.lipD) * m);
            s.velum = c.nasal * 0.5f; return s;
        }

        /** Start a syllable at this pitch. legato = the voice is already sounding and should not restart. */
        void start (const Syl& s, double pitchHz, bool legato)
        {
            syl = s; haveSyl = true; hz = pitchHz; finished = false; closing = false; gateOn = true;
            queue.clear();
            for (int k = 0; k < s.nOnset; ++k) queue.push_back ({ s.onset[k], consonant (s.onset[k]).ms * 0.001f });
            vowelA = shapeFor (s.vowel); vowelB = shapeFor (glideTo (s.vowel)); vowelAge = 0; inVowel = queue.empty();
            if (! legato) { noteAge = 0; vibPhase = 0; }
            if (inVowel) enterVowel();
        }
        /** On to the next syllable without a breath, singing the closing consonants of the one before it first
            ("hot dog" keeps its T). Used when one held note runs through several syllables. */
        void follow (const Syl& s, double pitchHz)
        {
            if (! haveSyl || finished || ! gateOn) { start (s, pitchHz, false); return; }
            const Syl prev = syl;
            syl = s; hz = pitchHz; closing = false;
            queue.clear();
            for (int k = 0; k < prev.nCoda; ++k) queue.push_back ({ prev.coda[k], consonant (prev.coda[k]).ms * 0.001f });
            for (int k = 0; k < s.nOnset; ++k) queue.push_back ({ s.onset[k], consonant (s.onset[k]).ms * 0.001f });
            vowelA = shapeFor (s.vowel); vowelB = shapeFor (glideTo (s.vowel)); vowelAge = 0; inVowel = queue.empty();
            if (inVowel) enterVowel();
        }
        void setPitch (double pitchHz)   { hz = pitchHz; }
        /** The note ends: the closing consonants are sung, then the breath stops. */
        void stop()
        {
            if (! gateOn) return;
            gateOn = false; closing = true; inVowel = false;
            queue.clear();
            for (int k = 0; k < syl.nCoda; ++k) queue.push_back ({ syl.coda[k], consonant (syl.coda[k]).ms * 0.001f });
            if (queue.empty()) { voiceTarget = 0; aspTarget = 0; hissTarget = 0; }
        }
        void enterVowel()   { inVowel = true; voiceTarget = 1.0f; aspTarget = 0.0f; hissTarget = 0.0f; shape = vowelA; shape.consD = 9.0f; }

        /** Advance the script by dt seconds and set the targets the sample loop glides toward. */
        void control (float dt)
        {
            noteAge += dt;
            if (! queue.empty())
            {
                auto& e = queue.front(); const Consonant k = consonant (e.ph);
                Shape s = closing ? vowelB : vowelA;                       // the vowel shows through the consonant
                if (k.shapeLike >= 0) s = shapeFor ((Ph) k.shapeLike);
                if (k.lips) { s.lipD = k.d; s.consD = 9.0f; } else { s.consX = k.x; s.consD = k.d; }
                s.velum = k.nasal ? 1.0f : (closing ? 0.0f : s.velum * 0.3f);
                shape = s;
                voiceTarget = k.voiced ? (k.stop && ! k.nasal ? 0.35f : 0.85f) : 0.0f;
                hissTarget = k.stop ? 0.0f : k.noise * c.consonants; hissHz = k.hissHz;
                aspTarget = (! k.stop && k.aspirate > 0.0f ? k.aspirate : 0.0f) * c.consonants;
                e.left -= dt * c.speed;
                if (e.left <= 0.0f)
                {
                    if (k.stop && ! k.nasal)
                    {
                        // the closure lets go: a burst where it was, breath after the voiceless ones
                        tract.burstAt = std::min (tract.n - 2, std::max (2, (int) std::lround ((k.lips ? 0.97f : k.x) * tract.n)));
                        tract.burst = (k.voiced ? 0.25f : 0.5f) * c.consonants * (0.4f + c.air);
                        tract.burstDecay = (float) std::exp (-1.0 / (0.010 * tract.rate));
                        hissHz = k.hissHz; vot = k.voiced ? 0.0f : 0.035f * k.aspirate;
                        if (k.noise > 0.0f) { hissNow = k.noise * c.consonants; }      // CH / JH: the stop opens into a hiss
                        // ...at the stop's own place, unless a hissing consonant comes next ("each see"): that one hisses at its own (2.32)
                        tract.hissWithBurst = ! (queue.count > 1 && consonant (queue.e[(queue.head + 1) % Queue::cap].ph).noise > 0.0f);
                    }
                    queue.pop();
                    if (queue.empty())
                    {
                        if (closing) { voiceTarget = 0; aspTarget = 0; hissTarget = 0; shape.consD = 9.0f; if (! k.lips) shape.lipD = vowelB.lipD; }
                        else enterVowel();
                    }
                }
            }
            else if (inVowel)
            {
                vowelAge += dt;
                const float t = std::min (1.0f, std::max (0.0f, (vowelAge - glideAt) / 0.16f));
                shape = mix (vowelA, vowelB, t * t * (3.0f - 2.0f * t)); shape.consD = 9.0f;
                if (vot > 0.0f) { vot -= dt; voiceTarget = 0.0f; aspTarget = 0.6f * c.consonants; } else { voiceTarget = 1.0f; aspTarget = 0.0f; }
                hissTarget = 0.0f;
            }
            else if (closing && voiceAmp < 0.001f && aspAmp < 0.001f && hissNow < 0.001f) { finished = true; closing = false; }

            tract.setShape (shape);
            hissBp.set (tract.rate, hissHz, 1.4); hissBp2.set (tract.rate, hissHz, 1.4);
            hissLpCoef = 1.0f - (float) std::exp (-2.0 * pi * std::min (9000.0, hissHz * 1.5) / tract.rate);   // a band-pass skirt falls 6 dB an octave: white noise through it is still mostly top
            // how fast the mouth moves: about 25 ms to get most of the way for a vowel, 8 ms into a closure
            const float a = 1.0f - (float) std::exp (-dt * c.speed / 0.022f), ca = 1.0f - (float) std::exp (-dt * c.speed / 0.007f);
            tract.articulate (a, ca);
            // slow wander of the pitch
            driftTimer -= dt; if (driftTimer <= 0.0f) { driftTimer = 0.25f + 0.25f * std::abs (rng.next()); driftTarget = rng.next(); }
            driftNow += (driftTarget - driftNow) * std::min (1.0f, dt * 3.0f);
            glottis.setRd (2.7f - 2.3f * std::min (1.0f, std::max (0.0f, c.effort + 0.25f * (c.air - 0.6f))));
        }

        /** Render n samples (mono) into out, adding. */
        void render (float* out, int n)
        {
            const float dtS = 1.0f / (float) sr;
            const float atk = 1.0f - (float) std::exp (-1.0 / (std::max (0.002f, c.attack) * tract.rate)), rel = 1.0f - (float) std::exp (-6.908 / (std::max (0.005f, c.release) * tract.rate));      // Release is the time to fall 60 dB (until 2.26 it was the time to fall 8.7 dB, so a 350 ms release rang for 2.4 s)
            const float fast = 1.0f - (float) std::exp (-1.0 / (0.006 * tract.rate));
            // vibrato comes in after a delay; the note starts a little under and is pulled up
            const float vibIn = std::min (1.0f, std::max (0.0f, (noteAge - c.vibDelay) / 0.25f));
            const float scoopNow = -c.scoop * (float) std::exp (-noteAge / 0.06f);
            float pk = 0.0f;
            for (int i = 0; i < n; ++i)
            {
                vibPhase += c.vibRate * dtS; if (vibPhase >= 1.0f) vibPhase -= 1.0f;
                const float cents = c.vibCents * vibIn * (float) std::sin (2.0 * pi * vibPhase) + c.drift * driftNow + scoopNow + jitter;
                const double f = hz * std::pow (2.0, cents / 1200.0);
                const double inc = f / tract.rate;
                float acc = 0.0f;
                for (int s = 0; s < steps; ++s)
                {
                    glottis.phase += inc;
                    if (glottis.phase >= 1.0)
                    {
                        glottis.phase -= 1.0;
                        jitter = c.rough * 55.0f * rng.next();
                        weakPeriod = ! weakPeriod;
                    }
                    const float target = voiceTarget * (gateOn || closing ? 1.0f : 0.0f);
                    voiceAmp += (target - voiceAmp) * (target > voiceAmp ? (queue.empty() && inVowel && vowelAge < 0.2f ? std::max (atk, fast * 0.5f) : atk) : (closing && queue.empty() ? rel : fast));
                    aspAmp += (aspTarget - aspAmp) * fast;
                    hissNow += (hissTarget - hissNow) * fast;
                    const float white = rng.next();
                    const float open = glottis.openness (glottis.phase);
                    float periodGain = 1.0f + c.rough * 0.35f * rng.next() * 0.2f;
                    if (weakPeriod) periodGain *= 1.0f - 0.75f * c.fry;
                    const float pressure = 0.25f + 0.75f * c.air;
                    const float voiced = glottis.value (glottis.phase) * voiceAmp * periodGain * pressure;
                    const float breathAmt = (c.breath * 0.6f + (1.0f - c.effort) * 0.12f) * voiceAmp * (0.3f + 0.7f * open) + aspAmp * 0.9f;
                    const float asp = aspBp.process (white) * breathAmt * pressure * 1.6f;
                    tract.noiseGain = hissNow * pressure * 0.55f;
                    hissLp1 += (hissBp2.process (hissBp.process (white)) - hissLp1) * hissLpCoef; hissLp2 += (hissLp1 - hissLp2) * hissLpCoef;
                    acc += tract.step (voiced + asp, hissLp2 * 4.0f);
                }
                const float y = acc / (float) steps * 0.33f;
                out[i] += y; pk = std::max (pk, std::abs (y));
            }
            level = std::max (pk, level * 0.95f);
        }
    };

    //==================================================================================================================
    // Mouth drums and creatures: the same throat, driven by a short script instead of a syllable. A drum is what a
    // beatboxer does - a closure let go, a hiss, a thump of voice through nearly shut lips - and it sounds at the
    // moment the note arrives: the mouth starts in its closed position, so there is nothing to wait for.
    struct Seg
    {
        float ms = 50.0f;             // how long (0 with hold = until the key is let go)
        Shape shape;                  // where the mouth goes
        float voice = 0.0f;           // voicing 0..1
        float f0a = 110.0f, f0b = 110.0f;   // pitch at the start and the end of the segment
        float hissA = 0.0f, hissB = 0.0f, hissHz = 4000.0f;
        float asp = 0.0f;             // breath noise at the folds
        float rd = 1.0f;              // 0.3 pressed .. 2.7 breathy
        float trem = 0.0f;            // amplitude pulses a second (a trill, a croak, a purr)
        float burst = 0.0f, burstX = 0.97f;   // a closure let go at the start of the segment, and where
        bool hold = false;            // stay here while the key is down
    };
    struct Gesture
    {
        const char* name = ""; float cm = 16.5f; int n = 0; Seg s[8]; float rough = 0.0f, fry = 0.0f; int chokeGroup = 0; bool creature = false;
    };

    inline Shape shapeOf (Ph vowel, float lip = -1.0f, float velum = 0.0f)
    {
        const auto& v = vowelShape (vowel); Shape s; s.tongueX = v.tongueX; s.tongueD = v.tongueD; s.mouthD = v.mouthD; s.pharynxD = v.pharynxD; s.lipD = lip >= 0.0f ? lip : v.lipD; s.velum = velum; return s;
    }
    inline Shape narrowed (Shape s, float x, float d)   { s.consX = x; s.consD = d; return s; }
    inline Seg seg (float ms, Shape sh, float voice, float f0a, float f0b, float hissA, float hissB, float hissHz, float burst = 0.0f, float burstX = 0.97f, float rd = 1.0f, float trem = 0.0f, float asp = 0.0f, bool hold = false)
    {
        Seg g; g.ms = ms; g.shape = sh; g.voice = voice; g.f0a = f0a; g.f0b = f0b; g.hissA = hissA; g.hissB = hissB; g.hissHz = hissHz; g.burst = burst; g.burstX = burstX; g.rd = rd; g.trem = trem; g.asp = asp; g.hold = hold; return g;
    }

    constexpr int numDrums = 16, numCreatures = 8, numGestures = numDrums + numCreatures;
    inline const Gesture& gesture (int i)
    {
        static const std::array<Gesture, numGestures> g = []
        {
            std::array<Gesture, numGestures> a; int k = 0;
            auto add = [&] (const char* name, float cm, std::initializer_list<Seg> segs, float rough = 0.0f, float fry = 0.0f, int choke = 0, bool creature = false)
            {
                auto& x = a[(size_t) k++]; x.name = name; x.cm = cm; x.rough = rough; x.fry = fry; x.chokeGroup = choke; x.creature = creature; x.n = 0; for (auto& sg : segs) x.s[x.n++] = sg;
            };
            const Shape oo = shapeOf (UW), ooShut = shapeOf (UW, 0.0f), aa = shapeOf (AA), ao = shapeOf (AO), ax = shapeOf (AX), ih = shapeOf (IH), ae = shapeOf (AE), ow = shapeOf (OW);
            const Shape teeth = narrowed (shapeOf (AX), 0.975f, 0.16f), ess = narrowed (shapeOf (IH), 0.88f, 0.12f), esh = narrowed (shapeOf (IH), 0.79f, 0.16f);
            const Shape tee = narrowed (shapeOf (IH), 0.87f, 0.0f), kay = narrowed (shapeOf (AX), 0.62f, 0.0f);
            // ---- the kit (notes 36-51) ----
            add ("Deep Kick", 19.0f,    { seg (0, ooShut, 0, 0, 0, 0, 0, 900, 0, 0.97f), seg (110, shapeOf (UW, 0.45f), 1.0f, 150, 42, 0, 0, 900, 0.9f, 0.97f, 0.6f), seg (40, shapeOf (UW, 0.3f), 0, 42, 40, 0, 0, 900) });
            add ("Punch Kick", 16.5f,   { seg (0, ooShut, 0, 0, 0, 0, 0, 1200, 0, 0.97f), seg (60, shapeOf (OW, 0.55f), 1.0f, 210, 60, 0, 0, 1200, 1.0f, 0.97f, 0.5f), seg (25, shapeOf (OW, 0.4f), 0, 60, 55, 0, 0, 1200) });
            add ("Lip Snare", 16.5f,    { seg (0, shapeOf (AX, 0.0f), 0, 0, 0, 0, 0, 1800), seg (130, teeth, 0, 0, 0, 1.0f, 0.0f, 4600, 0.9f, 0.97f) });
            add ("K Snare", 16.5f,      { seg (0, kay, 0, 0, 0, 0, 0, 2200), seg (150, esh, 0, 0, 0, 0.95f, 0.0f, 3300, 1.0f, 0.62f) });
            add ("Inward Snare", 15.5f, { seg (0, kay, 0, 0, 0, 0, 0, 2600), seg (60, esh, 0, 0, 0, 0.6f, 1.0f, 3800, 0.8f, 0.62f), seg (170, ess, 0, 0, 0, 1.0f, 0.0f, 5200) });
            add ("Rimshot", 15.0f,      { seg (0, kay, 0, 0, 0, 0, 0, 2400), seg (28, shapeOf (AX), 0, 0, 0, 0.25f, 0.0f, 2400, 1.2f, 0.62f) });
            add ("Closed Hat", 15.0f,   { seg (0, tee, 0, 0, 0, 0, 0, 5500), seg (45, ess, 0, 0, 0, 0.9f, 0.0f, 5500, 0.5f, 0.87f) }, 0, 0, 1);
            add ("Half Hat", 15.0f,     { seg (0, tee, 0, 0, 0, 0, 0, 5500), seg (110, ess, 0, 0, 0, 0.9f, 0.0f, 5300, 0.5f, 0.87f) }, 0, 0, 1);
            add ("Open Hat", 15.0f,     { seg (0, tee, 0, 0, 0, 0, 0, 5500), seg (60, ess, 0, 0, 0, 0.7f, 0.9f, 5200, 0.5f, 0.87f), seg (260, ess, 0, 0, 0, 0.9f, 0.0f, 5000) }, 0, 0, 1);
            add ("Tongue Click", 15.0f, { seg (0, narrowed (shapeOf (OW), 0.84f, 0.0f), 0, 0, 0, 0, 0, 2600), seg (22, shapeOf (OW, 0.9f), 0, 0, 0, 0.1f, 0.0f, 2600, 1.4f, 0.84f) });
            add ("Lip Pop", 16.0f,      { seg (0, shapeOf (AO, 0.0f), 0, 0, 0, 0, 0, 800), seg (30, shapeOf (AO, 1.2f), 0, 0, 0, 0.08f, 0.0f, 800, 1.3f, 0.97f) });
            add ("Crash", 15.5f,        { seg (0, shapeOf (AX, 0.0f), 0, 0, 0, 0, 0, 3400), seg (120, esh, 0, 0, 0, 1.0f, 0.85f, 3600, 0.8f, 0.97f), seg (650, ess, 0, 0, 0, 0.85f, 0.0f, 4800) });
            add ("Lip Roll", 17.0f,     { seg (0, shapeOf (AX, 0.5f), 0.9f, 95, 95, 0.1f, 0.1f, 900, 0.5f, 0.97f, 0.8f, 26.0f, 0.0f, true), seg (70, shapeOf (AX, 0.4f), 0, 95, 80, 0, 0, 900) });
            add ("Throat Bass", 19.5f,  { seg (0, shapeOf (AO, 0.5f), 1.0f, 55, 55, 0, 0, 900, 0.3f, 0.97f, 0.45f, 0.0f, 0.0f, true), seg (90, shapeOf (AO, 0.4f), 0, 55, 50, 0, 0, 900) }, 0.1f, 0.35f);
            add ("Hum", 17.0f,          { seg (0, shapeOf (AX, 0.0f, 1.0f), 0.9f, 110, 110, 0, 0, 900, 0, 0.97f, 1.2f, 0.0f, 0.0f, true), seg (120, shapeOf (AX, 0.0f, 1.0f), 0, 110, 105, 0, 0, 900) });
            add ("Siren", 15.0f,        { seg (450, oo, 0.9f, 300, 900, 0, 0, 900, 0, 0.97f, 1.0f), seg (450, oo, 0.9f, 900, 300, 0, 0, 900, 0, 0.97f, 1.0f, 0.0f, 0.0f, true), seg (120, oo, 0, 300, 250, 0, 0, 900) });
            // ---- creatures (notes 60-67) ----
            add ("Songbird", 6.0f,      { seg (70, ih, 0.8f, 2400, 3900, 0, 0, 900, 0, 0.97f, 2.6f), seg (40, ih, 0, 3900, 3900, 0, 0, 900), seg (60, ih, 0.8f, 3400, 2600, 0, 0, 900, 0, 0.97f, 2.6f), seg (35, ih, 0, 2600, 2600, 0, 0, 900),
                                          seg (50, ih, 0.8f, 2800, 4200, 0, 0, 900, 0, 0.97f, 2.6f), seg (30, ih, 0, 4200, 4200, 0, 0, 900), seg (160, ih, 0.8f, 3600, 3000, 0, 0, 900, 0, 0.97f, 2.6f, 30.0f), seg (40, ih, 0, 3000, 3000, 0, 0, 900) }, 0, 0, 0, true);
            add ("Frog", 7.0f,          { seg (260, shapeOf (AX, 0.6f), 1.0f, 190, 170, 0, 0, 900, 0, 0.97f, 0.6f, 24.0f), seg (120, shapeOf (AX, 0.3f), 0, 170, 170, 0, 0, 900), seg (320, shapeOf (AO, 0.6f), 1.0f, 180, 150, 0, 0, 900, 0, 0.97f, 0.6f, 22.0f), seg (60, ax, 0, 150, 150, 0, 0, 900) }, 0.3f, 0, 0, true);
            add ("Wolf", 15.0f,         { seg (350, oo, 0.9f, 240, 520, 0, 0, 900, 0, 0.97f, 1.1f), seg (0, ow, 1.0f, 520, 540, 0, 0, 900, 0, 0.97f, 1.0f, 0.0f, 0.0f, true), seg (700, ao, 0.8f, 540, 280, 0, 0, 900, 0, 0.97f, 1.3f), seg (150, ao, 0, 280, 240, 0, 0, 900) }, 0.05f, 0, 0, true);
            add ("Big Cat", 14.0f,      { seg (250, shapeOf (AA, 1.2f), 1.0f, 110, 85, 0, 0, 900, 0, 0.97f, 0.5f, 28.0f, 0.2f), seg (0, aa, 1.0f, 85, 80, 0, 0, 900, 0, 0.97f, 0.5f, 26.0f, 0.2f, true), seg (450, shapeOf (AA, 1.0f), 0.7f, 80, 60, 0, 0, 900, 0, 0.97f, 0.8f, 22.0f, 0.3f), seg (120, ax, 0, 60, 55, 0, 0, 900) }, 0.9f, 0.4f, 0, true);
            add ("Owl", 9.0f,           { seg (190, oo, 0.9f, 370, 380, 0, 0, 900, 0, 0.97f, 1.6f), seg (130, oo, 0, 380, 380, 0, 0, 900), seg (120, oo, 0.9f, 380, 380, 0, 0, 900, 0, 0.97f, 1.6f), seg (70, oo, 0, 380, 380, 0, 0, 900), seg (420, oo, 0.9f, 385, 340, 0, 0, 900, 0, 0.97f, 1.6f), seg (100, oo, 0, 340, 330, 0, 0, 900) }, 0, 0, 0, true);
            add ("Seal", 17.0f,         { seg (230, ae, 1.0f, 230, 180, 0, 0, 900, 0, 0.97f, 0.6f), seg (110, ax, 0, 180, 180, 0, 0, 900), seg (260, ae, 1.0f, 240, 170, 0, 0, 900, 0, 0.97f, 0.6f), seg (90, ax, 0, 170, 160, 0, 0, 900) }, 0.7f, 0.2f, 0, true);
            add ("Monkey", 9.0f,        { seg (90, oo, 0.9f, 520, 700, 0, 0, 900, 0, 0.97f, 1.0f), seg (50, oo, 0, 700, 700, 0, 0, 900), seg (90, oo, 0.9f, 560, 760, 0, 0, 900, 0, 0.97f, 1.0f), seg (50, oo, 0, 760, 760, 0, 0, 900), seg (240, aa, 1.0f, 800, 620, 0, 0, 900, 0, 0.97f, 0.7f), seg (60, ax, 0, 620, 600, 0, 0, 900) }, 0.15f, 0, 0, true);
            add ("Monster", 19.5f,      { seg (300, shapeOf (AO, 0.9f), 1.0f, 70, 52, 0, 0, 900, 0, 0.97f, 0.4f, 14.0f, 0.3f), seg (0, aa, 1.0f, 52, 48, 0, 0, 900, 0, 0.97f, 0.4f, 12.0f, 0.3f, true), seg (600, shapeOf (AO, 0.7f), 0.8f, 48, 36, 0, 0, 900, 0, 0.97f, 0.6f, 10.0f, 0.4f), seg (150, ax, 0, 36, 34, 0, 0, 900) }, 1.0f, 0.7f, 0, true);
            return a;
        }();
        return g[(size_t) std::min (numGestures - 1, std::max (0, i))];
    }

    /** One mouth playing one gesture. */
    struct Mouth
    {
        Tract tract; Glottis glottis; Rng rng; BandPass aspBp, hissBp, hissBp2;
        double sr = 48000.0; int steps = 2;
        const Gesture* g = nullptr; int at = 0; float t = 0.0f; bool keyDown = false, finished = true;
        float tune = 0.0f, decay = 1.0f, air = 0.8f, punch = 1.0f, throat = 0.0f;       // set before start
        float voiceAmp = 0, hissNow = 0, aspNow = 0, hissLp1 = 0, hissLp2 = 0, hissLpCoef = 0.3f, tremPhase = 0, jitter = 0, level = 0; bool weak = false;
        float voiceT = 0, hissT = 0, aspT = 0, f0 = 110, trem = 0; double jitterMul = 1.0;

        void prepare (double rate, uint32_t seed)   { sr = rate; steps = rate < 80000.0 ? 2 : 1; rng.seed (seed); finished = true; g = nullptr; aspBp.set (rate * steps, 1100.0, 0.6); }
        float segLength (const Seg& sg, int index) const   { return sg.ms * 0.001f * (index > 0 ? decay : 1.0f); }
        void enter (int index)
        {
            at = index; t = 0.0f;
            if (g == nullptr || at >= g->n) { finished = true; return; }
            const Seg& sg = g->s[at];
            if (sg.burst > 0.0f)
            {
                tract.burstAt = std::min (tract.n - 2, std::max (2, (int) std::lround (sg.burstX * tract.n)));
                tract.burst = sg.burst * punch * (0.4f + 0.6f * air) * 0.6f; tract.burstDecay = (float) std::exp (-1.0 / (0.008 * tract.rate));
            }
            const float hz = sg.hissHz * std::pow (2.0f, tune / 12.0f);
            hissBp.set (tract.rate, hz, 1.4); hissBp2.set (tract.rate, hz, 1.4); hissLpCoef = 1.0f - (float) std::exp (-2.0 * pi * std::min (9000.0, hz * 1.5) / tract.rate);
            glottis.setRd (sg.rd);
        }
        void start (const Gesture& gest, uint32_t seed)
        {
            g = &gest; rng.seed (seed); keyDown = true; finished = false;
            tract.configure (sr * steps, std::min (26.0f, std::max (5.9f, gest.cm + throat)));
            tract.setShape (gest.s[0].shape); tract.reset();                     // already in position: nothing to wait for
            glottis.phase = 0; voiceAmp = hissNow = aspNow = 0; hissLp1 = hissLp2 = 0; tremPhase = 0; jitter = 0; weak = false; jitterMul = 1.0; aspBp.reset(); hissBp.reset(); hissBp2.reset();
            enter (0);
        }
        void stop()   { keyDown = false; }
        /** Cut short (a closed hat on an open one): let the sound fall away in a few milliseconds. */
        void choke()  { if (g != nullptr && ! finished) { keyDown = false; at = g->n; voiceT = hissT = aspT = 0; } }

        void control (float dt)
        {
            if (g == nullptr || finished) return;
            if (at >= g->n)
            {
                voiceT = hissT = aspT = 0;
                if (voiceAmp < 0.001f && hissNow < 0.001f && aspNow < 0.001f && tract.burst < 0.001f) finished = true;
                return;
            }
            const Seg& sg = g->s[at]; const float len = segLength (sg, at);
            t += dt;
            const float u = len > 0.0f ? std::min (1.0f, t / len) : 0.0f;
            voiceT = sg.voice; hissT = sg.hissA + (sg.hissB - sg.hissA) * u; aspT = sg.asp; trem = sg.trem;
            f0 = (sg.f0a + (sg.f0b - sg.f0a) * u) * std::pow (2.0f, tune / 12.0f);
            tract.setShape (sg.shape);
            const float a = 1.0f - (float) std::exp (-dt / 0.006f);
            tract.articulate (a, a);
            const bool done = sg.hold ? (! keyDown && t >= 0.03f) : t >= len;       // a held sound lasts while the key is down (30 ms at least)
            if (done) enter (at + 1);
        }
        void render (float* out, int n)
        {
            if (g == nullptr || finished) return;
            const float fast = 1.0f - (float) std::exp (-1.0 / (0.003 * tract.rate)), dtT = 1.0f / (float) tract.rate; float pk = 0.0f;
            const bool hissing = hissT > 0.0f || hissNow > 1.0e-4f || tract.burst > 1.0e-4f || std::abs (hissLp2) > 1.0e-6f;     // a hum has no hiss to filter
            for (int i = 0; i < n; ++i)
            {
                float acc = 0.0f;
                for (int s = 0; s < steps; ++s)
                {
                    glottis.phase += (double) f0 * jitterMul / tract.rate;
                    if (glottis.phase >= 1.0) { glottis.phase -= 1.0; jitter = g->rough * 70.0f * rng.next(); jitterMul = std::pow (2.0, jitter / 1200.0); weak = ! weak; }
                    voiceAmp += (voiceT - voiceAmp) * fast; hissNow += (hissT - hissNow) * fast; aspNow += (aspT - aspNow) * fast;
                    float pulse = 1.0f;
                    if (trem > 0.0f) { tremPhase += trem * dtT; if (tremPhase >= 1.0f) tremPhase -= 1.0f; pulse = 0.08f + 0.92f * std::pow (0.5f - 0.5f * (float) std::cos (2.0 * pi * tremPhase), 2.0f); }
                    const float white = rng.next(), open = glottis.openness (glottis.phase);
                    const float periodGain = (weak ? 1.0f - 0.75f * g->fry : 1.0f) * (1.0f + 0.07f * g->rough * rng.next());
                    const float voiced = glottis.value (glottis.phase) * voiceAmp * periodGain * pulse * (0.25f + 0.75f * air);
                    const float asp = aspBp.process (white) * (aspNow * (0.3f + 0.7f * open) * voiceAmp + 0.05f * voiceAmp) * pulse * air * 1.6f;
                    if (hissing) { hissLp1 += (hissBp2.process (hissBp.process (white)) - hissLp1) * hissLpCoef; hissLp2 += (hissLp1 - hissLp2) * hissLpCoef; }
                    tract.noiseGain = hissNow * (0.25f + 0.75f * air) * 0.55f;
                    acc += tract.step (voiced + asp, hissLp2 * 4.0f);
                }
                const float y = acc / (float) steps * 0.33f; out[i] += y; pk = std::max (pk, std::abs (y));
            }
            level = std::max (pk, level * 0.95f);
        }
    };
}
