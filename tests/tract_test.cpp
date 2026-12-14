// tract_test.cpp - the voice engine on its own, without the app (about a second to build and run).
//   tract_test          the checks
//   tract_test --fit    search the articulator settings that put each vowel's resonances on the published formants
//   tract_test --wav f "text" [hz]   sing the text to a 16-bit mono wav
#include "../Source/SqVoiceTractDsp.h"
#include <cstdio>
#include <cstring>
#include <complex>
#include <chrono>
#include <cstdarg>
using namespace SqTract;

static void fft (std::vector<std::complex<double>>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = -2.0 * pi / (double) len; const std::complex<double> wl (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len) { std::complex<double> w (1); for (size_t k = 0; k < len / 2; ++k) { auto u = a[i + k], v = a[i + k + len / 2] * w; a[i + k] = u + v; a[i + k + len / 2] = u - v; w *= wl; } }
    }
}
// the tract's first three resonances for a shape: its impulse response, peak-picked
static std::array<double, 3> formants (const Shape& s, float cm, double rate = 96000.0, size_t N = 16384)
{
    Tract t; t.configure (rate, cm); t.setShape (s); t.reset();
    std::vector<std::complex<double>> x (N);
    for (size_t i = 0; i < N; ++i) x[i] = t.step (i == 0 ? 1.0f : 0.0f, 0.0f) * (0.5 - 0.5 * std::cos (2 * pi * (i + N) / (2.0 * N)));
    fft (x);
    std::array<double, 3> f { 0, 0, 0 }; int k = 0; const double hzPer = rate / N;
    std::vector<double> m (N / 2); for (size_t i = 0; i < N / 2; ++i) m[i] = std::abs (x[i]);
    for (size_t i = (size_t) (150 / hzPer); i < (size_t) (4500 / hzPer) && k < 3; ++i)
        if (m[i] > m[i - 1] && m[i] >= m[i + 1] && m[i] > m[i - 3] && m[i] > m[i + 3])
        {
            const double a = m[i - 1], b = m[i], c = m[i + 1], off = 0.5 * (a - c) / (a - 2 * b + c);
            f[(size_t) k++] = (i + off) * hzPer;
        }
    return f;
}
struct Target { Ph p; double f1, f2, f3; };
// Peterson and Barney's averages for men (1952); AX is the neutral tube
static const Target targets[] = { { IY, 270, 2290, 3010 }, { IH, 390, 1990, 2550 }, { EH, 530, 1840, 2480 }, { AE, 660, 1720, 2410 }, { AA, 730, 1090, 2440 },
                                  { AO, 570, 840, 2410 }, { UH, 440, 1020, 2240 }, { UW, 300, 870, 2240 }, { AH, 640, 1190, 2390 }, { ER, 490, 1350, 1690 },
                                  { EY, 440, 2050, 2600 }, { OW, 470, 900, 2300 }, { AX, 500, 1500, 2500 } };
static Shape toShape (const VowelShape& v)   { Shape s; s.tongueX = v.tongueX; s.tongueD = v.tongueD; s.mouthD = v.mouthD; s.pharynxD = v.pharynxD; s.lipD = v.lipD; return s; }
static double err (const std::array<double, 3>& f, const Target& t)
{
    if (f[0] <= 0 || f[1] <= 0 || f[2] <= 0) return 99;
    auto e = [] (double a, double b) { const double d = std::log2 (a / b); return d * d; };
    return e (f[0], t.f1) + e (f[1], t.f2) + 0.4 * e (f[2], t.f3);
}
static int passed = 0, failed = 0;
static void check (bool ok, const char* fmt, ...)
{
    char buf[512]; va_list ap; va_start (ap, fmt); vsnprintf (buf, sizeof buf, fmt, ap); va_end (ap);
    std::printf ("  %s %s\n", ok ? "PASS" : "FAIL", buf); (ok ? passed : failed)++;
}
static std::string syl (const std::string& text)
{
    std::string o; for (auto& s : toSyllables (text)) { if (! o.empty()) o += " | "; for (Ph p : s.onset) { o += phName (p); o += ' '; } o += phName (s.vowel); for (Ph p : s.coda) { o += ' '; o += phName (p); } }
    return o;
}
static std::vector<float> sing (const std::string& text, double hz, double sr, double noteSecs, Controls c = Controls(), float cm = 16.5f, uint32_t seed = 7)
{
    Singer s; s.prepare (sr, cm, seed); s.c = c; auto sy = toSyllables (text); std::vector<float> out;
    const int chunk = 32;
    for (size_t k = 0; k < std::max<size_t> (1, sy.size()); ++k)
    {
        if (! sy.empty()) s.start (sy[k], hz, false);
        const int n = (int) (noteSecs * sr);
        for (int i = 0; i < n; i += chunk) { s.control ((float) (chunk / sr)); const size_t at = out.size(); out.resize (at + chunk, 0.0f); s.render (out.data() + at, chunk); }
        s.stop();
        for (int i = 0; i < (int) (0.3 * sr); i += chunk) { s.control ((float) (chunk / sr)); const size_t at = out.size(); out.resize (at + chunk, 0.0f); s.render (out.data() + at, chunk); }
    }
    return out;
}
static double pitchOf (const std::vector<float>& x, size_t from, size_t len, double sr)
{
    double best = 0; int bl = 0;
    for (int lag = (int) (sr / 1000); lag < (int) (sr / 60); ++lag) { double s = 0; for (size_t i = from; i < from + len; ++i) s += x[i] * x[i + (size_t) lag]; if (s > best * 1.02) { best = s; bl = lag; } }
    auto c = [&] (int lag) { double s = 0; for (size_t i = from; i < from + len; ++i) s += x[i] * x[i + (size_t) lag]; return s; };
    const double a = c (bl - 1), b = c (bl), d = c (bl + 1); return sr / (bl + 0.5 * (a - d) / (a - 2 * b + d));
}
// spectral centroid over a window, in Hz
static double centroid (const std::vector<float>& x, size_t from, double sr)
{
    const size_t N = 4096; std::vector<std::complex<double>> a (N); for (size_t i = 0; i < N; ++i) a[i] = from + i < x.size() ? x[from + i] * (0.5 - 0.5 * std::cos (2 * pi * i / N)) : 0.0; fft (a);
    double num = 0, den = 0; for (size_t i = 1; i < N / 2; ++i) { const double m = std::norm (a[i]); num += m * i * sr / N; den += m; } return den > 0 ? num / den : 0;
}
static double rms (const std::vector<float>& x, size_t a, size_t b)   { double s = 0; b = std::min (b, x.size()); for (size_t i = a; i < b; ++i) s += x[i] * x[i]; return std::sqrt (s / std::max<size_t> (1, b - a)); }

int main (int argc, char** argv)
{
    if (argc > 1 && std::strcmp (argv[1], "--fit") == 0)
    {
        // The search starts from a shape a phonetics text would draw for the vowel and is charged for leaving it: the
        // formants alone are satisfied by shapes no mouth makes (the first, unconstrained fit put the neutral vowel's lips
        // nearly shut), and a glide between two such shapes passes through nonsense.
        Rng r; r.seed (99);
        for (auto& t : targets)
        {
            const VowelShape prior = vowelShape (t.p);
            auto cost = [&] (const VowelShape& v)
            {
                auto q = [] (float a, float b, float scale) { const float d = (a - b) / scale; return (double) d * d; };
                return err (formants (toShape (v), 16.5f, 96000.0, 4096), t)
                     + 0.012 * (q (v.tongueX, prior.tongueX, 0.12f) + q (v.tongueD, prior.tongueD, 0.5f) + q (v.mouthD, prior.mouthD, 0.6f) + q (v.pharynxD, prior.pharynxD, 0.6f) + q (v.lipD, prior.lipD, 0.5f));
            };
            VowelShape best = prior; double be = cost (best); float span = 0.35f;
            for (int it = 0; it < 6000; ++it)
            {
                VowelShape v = best; v.tongueX = std::min (0.86f, std::max (0.22f, v.tongueX + 0.3f * span * r.next())); v.tongueD = std::max (0.3f, v.tongueD + span * r.next());
                v.mouthD = std::max (0.8f, v.mouthD + span * r.next()); v.pharynxD = std::max (0.5f, v.pharynxD + span * r.next()); v.lipD = std::max (0.35f, v.lipD + span * r.next());
                const double e = cost (v); if (e < be) { be = e; best = v; }
                if (it % 1000 == 999) span *= 0.6f;
            }
            auto f = formants (toShape (best), 16.5f);
            std::printf ("            /* %s */ { %.3ff, %.3ff, %.3ff, %.3ff, %.3ff },   // %.0f %.0f %.0f for %.0f %.0f %.0f\n", phName (t.p), best.tongueX, best.tongueD, best.mouthD, best.pharynxD, best.lipD, f[0], f[1], f[2], t.f1, t.f2, t.f3);
        }
        return 0;
    }
    if (argc > 3 && std::strcmp (argv[1], "--wav") == 0)
    {
        const double sr = 48000, hz = argc > 4 ? std::atof (argv[4]) : 196.0; auto x = sing (argv[3], hz, sr, 0.55);
        FILE* f = std::fopen (argv[2], "wb"); const uint32_t n = (uint32_t) x.size() * 2, rate = (uint32_t) sr, br = rate * 2, riff = 36 + n, sixteen = 16; const uint16_t pcm = 1, ch = 1, ba = 2, bits = 16;
        std::fwrite ("RIFF", 1, 4, f); std::fwrite (&riff, 4, 1, f); std::fwrite ("WAVEfmt ", 1, 8, f); std::fwrite (&sixteen, 4, 1, f); std::fwrite (&pcm, 2, 1, f); std::fwrite (&ch, 2, 1, f); std::fwrite (&rate, 4, 1, f); std::fwrite (&br, 4, 1, f); std::fwrite (&ba, 2, 1, f); std::fwrite (&bits, 2, 1, f); std::fwrite ("data", 1, 4, f); std::fwrite (&n, 4, 1, f);
        for (float v : x) { const int16_t s = (int16_t) std::lround (std::max (-1.0f, std::min (1.0f, v)) * 32767.0f); std::fwrite (&s, 2, 1, f); }
        std::fclose (f); return 0;
    }

    std::printf ("== the voice engine ==\n");
    // 1. vowels land on the published formants
    for (auto& t : targets)
    {
        auto f = formants (toShape (vowelShape (t.p)), 16.5f);
        const double e1 = 100 * (f[0] / t.f1 - 1), e2 = 100 * (f[1] / t.f2 - 1);
        check (std::abs (e1) < 5.0 && std::abs (e2) < 5.0, "%s: F1 %.0f Hz (%+.1f %%), F2 %.0f Hz (%+.1f %%), F3 %.0f Hz for %.0f / %.0f / %.0f", phName (t.p), f[0], e1, f[1], e2, f[2], t.f1, t.f2, t.f3);
    }
    // 2. size scales the resonances the way a longer throat does
    {
        auto a = formants (toShape (vowelShape (AX)), 13.0f), b = formants (toShape (vowelShape (AX)), 19.5f);
        check (a[1] / b[1] > 1.38 && a[1] / b[1] < 1.62, "a 13 cm tract resonates %.2f times higher than a 19.5 cm one (lengths: 1.50)", a[1] / b[1]);
    }
    // 3. words to sounds
    check (syl ("hello") == "HH AX | L OW", "hello -> %s", syl ("hello").c_str());
    check (syl ("singing") == "S IH | NG IH NG" || syl ("singing") == "S IH NG | IH NG", "singing -> %s", syl ("singing").c_str());
    check (syl ("make") == "M EY K", "make -> %s", syl ("make").c_str());
    check (syl ("street") == "S T R IY T", "street -> %s", syl ("street").c_str());
    check (syl ("[D EY1 Z IY0]") == "D EY | Z IY", "[D EY1 Z IY0] -> %s", syl ("[D EY1 Z IY0]").c_str());
    check (toSyllables ("la ~ la").size() == 3, "la ~ la is three notes");
    check (syl ("the night is over") == "DH AX | N AY T | IH Z | OW | V ER", "the night is over -> %s", syl ("the night is over").c_str());
    // 4. sings in tune, and the same twice
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        Controls c; c.vibCents = 0; c.drift = 0; c.scoop = 0; auto x = sing ("[AA]", 220.0, sr, 1.0, c);
        const double hz = pitchOf (x, (size_t) (0.4 * sr), (size_t) (0.2 * sr), sr), cents = 1200 * std::log2 (hz / 220.0);
        bool finite = true; float pk = 0; for (float v : x) { finite = finite && std::isfinite (v); pk = std::max (pk, std::abs (v)); }
        check (finite && std::abs (cents) < 3.0 && pk > 0.05f && pk < 1.0f, "%.0f Hz: A3 sung at %.2f Hz (%+.1f cents), peak %.1f dBFS", sr, hz, cents, 20 * std::log10 (pk));
    }
    {
        auto a = sing ("hello world", 196.0, 48000, 0.4), b = sing ("hello world", 196.0, 48000, 0.4); bool same = a.size() == b.size(); for (size_t i = 0; same && i < a.size(); ++i) same = a[i] == b[i];
        check (same, "two renders of the same words are identical to the bit");
    }
    // 5. consonants are there: S is hiss (bright, no pitch), M hums through the nose, a stop is silent then bursts
    {
        const double sr = 48000; Controls c; c.vibCents = 0;
        auto s = sing ("[S AA]", 196, sr, 0.5, c), a = sing ("[AA]", 196, sr, 0.5, c);
        const double cs = centroid (s, (size_t) (0.03 * sr), sr), ca = centroid (a, (size_t) (0.25 * sr), sr);
        check (cs > 4000 && cs < 9500 && cs > 2.5 * ca, "S: centroid %.0f Hz against %.0f Hz for the vowel", cs, ca);
        auto m = sing ("[M AA]", 196, sr, 0.5, c);
        const double lm = rms (m, (size_t) (0.03 * sr), (size_t) (0.07 * sr)), la = rms (m, (size_t) (0.25 * sr), (size_t) (0.35 * sr));
        check (lm > 0.02 * la && lm < 0.8 * la && centroid (m, (size_t) (0.02 * sr), sr) < 1200, "M: a hum %.1f dB under the vowel, centroid %.0f Hz", 20 * std::log10 (lm / la), centroid (m, (size_t) (0.02 * sr), sr));
        auto t = sing ("[T AA]", 196, sr, 0.5, c);
        const double closed = rms (t, (size_t) (0.02 * sr), (size_t) (0.05 * sr)), burst = rms (t, (size_t) (0.064 * sr), (size_t) (0.085 * sr));
        check (closed < 0.25 * burst && burst > 0.002, "T: closed %.1f dB under its burst", 20 * std::log10 ((closed + 1e-9) / burst));
        auto ap = sing ("[AA P]", 196, sr, 0.4, c); bool fin = true; for (float v : ap) fin = fin && std::isfinite (v);
        check (fin && rms (ap, ap.size() - (size_t) (0.05 * sr), ap.size()) < 1e-4, "a closing consonant ends in silence (%.1f dBFS)", 20 * std::log10 (rms (ap, ap.size() - (size_t) (0.05 * sr), ap.size()) + 1e-12));
    }
    // 6. effort and breath do what they say
    {
        const double sr = 48000; Controls lo, hi; lo.vibCents = hi.vibCents = 0; lo.effort = 0.1f; hi.effort = 0.9f;
        const double cl = centroid (sing ("[AA]", 196, sr, 0.6, lo), (size_t) (0.3 * sr), sr), ch = centroid (sing ("[AA]", 196, sr, 0.6, hi), (size_t) (0.3 * sr), sr);
        check (ch > 1.15 * cl, "pressed is brighter than breathy: centroid %.0f against %.0f Hz", ch, cl);
    }
    // 7. cost
    {
        const double sr = 48000; auto t0 = std::chrono::steady_clock::now(); auto x = sing ("[AA]", 196, sr, 10.0);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), pct = 100.0 * secs / (x.size() / sr);
        check (pct < 4.0, "one voice at 48 kHz costs %.2f %% of a core on this machine", pct);
    }
    // 8. a choir: two singers on one note are two people (their waveforms do not line up), and sixteen fit in half a core
    {
        const double sr = 48000; Controls c; auto a = sing ("[AA]", 220.0, sr, 1.0, c, 16.5f, 11), b = sing ("[AA]", 220.0 * std::pow (2.0, 9.0 / 1200.0), sr, 1.0, c, 15.3f, 9001);
        double sab = 0, saa = 0, sbb = 0; for (size_t i = (size_t) (0.3 * sr); i < (size_t) (0.9 * sr); ++i) { sab += a[i] * b[i]; saa += a[i] * a[i]; sbb += b[i] * b[i]; }
        const double corr = sab / std::sqrt (saa * sbb);
        check (std::abs (corr) < 0.6, "two singers a few cents and 1.2 cm apart: correlation %.2f", corr);
        auto t0 = std::chrono::steady_clock::now(); double len = 0;
        for (int k = 0; k < 16; ++k) { auto x = sing ("[AA]", 110.0 * std::pow (2.0, k / 12.0), sr, 4.0, c, 13.0f + 0.4f * k, 100 + k); len = x.size() / sr; }
        const double pct = 100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / len;
        check (pct < 50.0, "sixteen voices at 48 kHz cost %.1f %% of a core on this machine", pct);
    }
    // 8b. Release is the time to fall 60 dB (2.26; it used to be the time to fall 8.7 dB)
    {
        const double sr = 48000; Controls c; c.release = 0.2f; c.breath = 0.0f;
        auto x = sing ("[AA]", 220.0, sr, 0.7, c);
        const size_t end = (size_t) (0.7 * sr);
        const double held = rms (x, end - (size_t) (0.1 * sr), end), half = rms (x, end + (size_t) (0.09 * sr), end + (size_t) (0.11 * sr)), full = rms (x, end + (size_t) (0.19 * sr), end + (size_t) (0.21 * sr));
        const double dHalf = 20 * std::log10 (held / (half + 1e-12)), dFull = 20 * std::log10 (held / (full + 1e-12));
        check (dHalf > 22 && dHalf < 38 && dFull > 50 && dFull < 72, "a 200 ms release: %.1f dB down after 100 ms, %.1f dB down after 200 ms", dHalf, dFull);
    }
    // 8c. one held note through two syllables (2.28): "hot" then "dog" keeps the T - the mouth closes between the vowels
    {
        const double sr = 48000; Controls c; c.breath = 0.0f;
        auto run = [&] (bool keepCoda)
        {
            Singer s; s.prepare (sr, 16.5f, 7); s.c = c; auto sy = toSyllables ("hot dog"); std::vector<float> out; const int chunk = 32;
            auto go = [&] (double secs) { for (int i = 0; i < (int) (secs * sr); i += chunk) { s.control ((float) (chunk / sr)); const size_t at = out.size(); out.resize (at + chunk, 0.0f); s.render (out.data() + at, chunk); } };
            s.start (sy[0], 150.0, false); go (0.35);
            if (keepCoda) s.follow (sy[1], 150.0); else s.start (sy[1], 150.0, true);
            go (0.35); s.stop(); go (0.3);
            return out;
        };
        auto quietest = [&] (const std::vector<float>& x) { double m = 1e9; for (double t = 0.33; t < 0.50; t += 0.005) m = std::min (m, rms (x, (size_t) (t * sr), (size_t) ((t + 0.015) * sr))); return m; };
        const auto a = run (true), b = run (false);
        const double vowel = rms (a, (size_t) (0.2 * sr), (size_t) (0.3 * sr)), qa = quietest (a), qb = quietest (b);
        check (qa < 0.12 * vowel && qa < 0.5 * qb, "hot dog on one held note: with the T kept the mouth closes to %.1f dB under the vowel between the words (%.1f dB without it)", 20 * std::log10 (vowel / (qa + 1e-12)), 20 * std::log10 (vowel / (qb + 1e-12)));
    }
    // 8c2. a stop let go into another consonant is no louder than a stop let go into a vowel (2.32). Before, "it you",
    //      "it he", "each way" could come out many times louder than the vowels: the burst went in against a closed wall.
    {
        const double sr = 44100; const int chunk = 32;
        auto peakOf = [&] (const std::string& text, double hz, double stepS, double* vowel = nullptr)
        {
            Singer s; s.prepare (sr, 16.5f, 7); s.c.vibCents = 0; s.c.scoop = 0; auto sy = toSyllables (text); std::vector<float> o;
            auto go = [&] (double secs) { for (int i = 0; i < (int) (secs * sr); i += chunk) { s.control ((float) (chunk / sr)); const size_t at = o.size(); o.resize (at + chunk, 0.0f); s.render (o.data() + at, chunk); } };
            s.start (sy[0], hz, false); go (stepS); if (vowel != nullptr) { double m = 0; for (size_t i = o.size() / 2; i < o.size(); ++i) m = std::max (m, (double) std::fabs (o[i])); *vowel = m; }
            for (size_t k = 1; k < sy.size(); ++k) { s.follow (sy[k], s.hz); go (stepS); }
            s.stop(); go (0.3);
            double m = 0; for (float v : o) m = std::max (m, (double) std::fabs (v)); return m;
        };
        double worst = 0, worstRatio = 0; std::string which; int runs = 0;
        for (const char* f : { "it", "up", "ok", "ad", "ab", "ag", "each", "edge" }) for (const char* g : { "you", "we", "a", "e", "ray", "lay", "me", "no", "see", "to", "do", "he" })
            for (double hz : { 123.5, 330.0 }) for (double st : { 0.168, 0.18 })
            {
                double vowel = 0; const std::string t = std::string ("a ") + f + " " + g; const double p = peakOf (t, hz, st, &vowel); ++runs;
                if (p > worst) { worst = p; which = t; }
                worstRatio = std::max (worstRatio, p / (vowel + 1e-9));
            }
        check (worst < 0.95 && worstRatio < 5.0, "%d runs of a stop into the next word (it you, each see, edge way ...): the loudest instant is %.2f (%s), %.1f times its opening vowel (2.31: 12.9)", runs, worst, which.c_str(), worstRatio);
        // every closing consonant into every opening one (2.33): 21 x 23 pairs, three vowels, on one held note
        {
            const char* C[] = { "P", "B", "M", "T", "D", "N", "K", "G", "NG", "F", "V", "TH", "DH", "S", "Z", "SH", "ZH", "CH", "JH", "HH", "L", "R", "W", "Y" };
            double w2 = 0; std::string wh; int n2 = 0, over = 0;
            for (const char* c1 : C) for (const char* c2 : C) for (const char* v2 : { "AA1", "IY1", "UW1" })
            {
                const std::string a = c1, b = c2; if (a == "HH" || a == "W" || a == "Y" || b == "NG") continue;
                const std::string t = "[AA1 " + a + "] [" + b + " " + v2 + "]"; const double pk = peakOf (t, 110.0, 0.14); ++n2;
                if (pk > 0.5) ++over; if (pk > w2) { w2 = pk; wh = t; }
            }
            check (w2 < 1.25 && over < n2 / 20, "%d joins of a closing consonant to an opening one: the loudest instant is %.2f (%s), and %d pass 0.5 (vowels peak near 0.2)", n2, w2, wh.c_str(), over);
        }
        // and the burst is still there: a T before a vowel is heard above the closure before it
        {
            Singer s; s.prepare (sr, 16.5f, 7); s.c.vibCents = 0; s.c.scoop = 0; s.c.breath = 0; auto sy = toSyllables ("a ta"); std::vector<float> o;
            auto go = [&] (double secs) { for (int i = 0; i < (int) (secs * sr); i += chunk) { s.control ((float) (chunk / sr)); const size_t at = o.size(); o.resize (at + chunk, 0.0f); s.render (o.data() + at, chunk); } };
            s.start (sy[0], 160, false); go (0.25); const size_t mark = o.size(); s.follow (sy[1], 160); go (0.3);
            double quiet = 1e9, loudAfter = 0; size_t qAt = mark;
            for (size_t i = mark; i + 256 < mark + (size_t) (0.12 * sr); i += 64) { const double r = rms (o, i, i + 256); if (r < quiet) { quiet = r; qAt = i; } }
            for (size_t i = qAt; i + 128 < qAt + (size_t) (0.03 * sr); i += 32) loudAfter = std::max (loudAfter, rms (o, i, i + 128));
            check (loudAfter > 20.0 * quiet && loudAfter > 0.02, "a T before a vowel still pops: %.1f dB above the closure within 30 ms", 20 * std::log10 (loudAfter / (quiet + 1e-12)));
        }
    }
    // 8d. word stress and phrases (2.29; no dictionary in this test, so stress comes from spellings and the rules)
    {
        auto pat = [] (const std::string& text) { std::string o; for (auto& s : toSyllables (text)) { o += (char) ('0' + s.stress); if (s.phraseEnd) o += '/'; } return o; };
        check (pat ("[B AH0 N AE1 N AH0]") == "010/", "a spelled word keeps its stress digits: %s", pat ("[B AH0 N AE1 N AH0]").c_str());
        check (pat ("the cat is on the mat") == "010001/", "small joining words carry no beat: the cat is on the mat -> %s", pat ("the cat is on the mat").c_str());
        check (pat ("hello, world. go") == "10/1/1/" || pat ("hello, world. go") == "01/1/1/", "commas and full stops end phrases: hello, world. go -> %s", pat ("hello, world. go").c_str());
    }
    // 8f. Spanish by rule, leaned-on words and questions (2.31)
    {
        auto pat = [] (const std::string& text) { std::string o; for (auto& s : toSyllables (text)) { o += (char) ('0' + s.stress); if (s.phraseEnd) o += s.question ? '?' : '/'; } return o; };
        check (syl ("es: hola") == "AO | L AA" && syl ("es: gracias") == "G R AA | S Y AA S" && syl ("es: corazón") == "K AO | R AA | S AO N" && syl ("es: quiero") == "K Y EH | R AO" && syl ("es: lluvia") == "Y UW | B Y AA" && syl ("es: niño") == "N IY N | Y AO",
               "Spanish by rule: hola %s, gracias %s, corazon %s, quiero %s, lluvia %s, nino %s", syl ("es: hola").c_str(), syl ("es: gracias").c_str(), syl ("es: corazón").c_str(), syl ("es: quiero").c_str(), syl ("es: lluvia").c_str(), syl ("es: niño").c_str());
        check (pat ("es: hola corazón feliz, la música") == "10001/01100/" || pat ("es: hola corazón feliz, la música") == "100010" "1/0100/", "Spanish stress: hola corazon feliz, la musica -> %s", pat ("es: hola corazón feliz, la música").c_str());
        check (pat ("i said NO") == "113/" && pat ("the *cat* sat") == "031/" && pat ("is it you? yes.") == "000?1/", "leaned-on words and questions: %s  %s  %s", pat ("i said NO").c_str(), pat ("the *cat* sat").c_str(), pat ("is it you? yes.").c_str());
    }
    // 8e. the last stage (2.30): untouched under -3 dBFS, never over -0.3 dBFS, no step where it starts
    {
        float worst = 0, top = 0; bool same = true;
        for (float x = -4.0f; x <= 4.0f; x += 0.001f) { const float y = softCeiling (x); top = std::max (top, std::abs (y)); if (std::abs (x) <= 0.7f && y != x) same = false; worst = std::max (worst, std::abs (softCeiling (x + 0.001f) - y)); }
        check (same && top < 0.9665f && top > 0.95f && worst <= 0.00101f, "the ceiling leaves everything under -3 dBFS alone and tops out at %.2f dBFS, with no step", 20 * std::log10 (top));
    }
    // 9. mouth drums and creatures
    {
        const double sr = 48000;
        auto hit = [&] (int which, double held, double total, float tune = 0.0f) {
            Mouth m; m.prepare (sr, 3); m.tune = tune; m.start (gesture (which), 77); std::vector<float> out; const int chunk = 64; bool up = false;
            for (int i = 0; i < (int) (total * sr); i += chunk) { if (! up && i >= (int) (held * sr)) { m.stop(); up = true; } m.control ((float) (chunk / sr)); const size_t at = out.size(); out.resize (at + chunk, 0.0f); m.render (out.data() + at, chunk); }
            return out; };
        auto onsetMs = [&] (const std::vector<float>& x) { float pk = 0; for (float v : x) pk = std::max (pk, std::abs (v)); for (size_t i = 0; i < x.size(); ++i) if (std::abs (x[i]) > 0.05f * pk) return 1000.0 * i / sr; return 1e9; };
        auto lengthMs = [&] (const std::vector<float>& x) { double pk = 0; for (size_t i = 0; i + 240 < x.size(); i += 240) pk = std::max (pk, rms (x, i, i + 240)); size_t last = 0; for (size_t i = 0; i + 240 < x.size(); i += 240) if (rms (x, i, i + 240) > 0.03 * pk) last = i + 240; return 1000.0 * last / sr; };
        bool allSound = true; double worstOnset = 0; std::string quiet;
        for (int k = 0; k < numGestures; ++k)
        {
            auto x = hit (k, 0.25, 2.0); float pk = 0; bool fin = true; for (float v : x) { pk = std::max (pk, std::abs (v)); fin = fin && std::isfinite (v); }
            if (! fin || pk < 0.01f || pk > 1.0f || rms (x, x.size() - 2400, x.size()) > 1e-4) { allSound = false; quiet += gesture (k).name; quiet += ' '; }
            if (k < 12) worstOnset = std::max (worstOnset, onsetMs (x));          // the struck ones; a hum swells in
        }
        check (allSound, "all %d drums and creatures sound, stay finite and end in silence %s", numGestures, quiet.c_str());
        check (worstOnset < 5.0, "every struck drum reaches a twentieth of its peak within %.2f ms of its note (that is its own attack: nothing is waited for)", worstOnset);
        const auto kick = hit (0, 0.1, 1.0), snare = hit (3, 0.1, 1.0), hat = hit (6, 0.1, 1.0), ohat = hit (8, 0.1, 1.5), click = hit (9, 0.1, 1.0);
        const double ck = centroid (kick, (size_t) (0.01 * sr), sr), cs = centroid (snare, (size_t) (0.005 * sr), sr), ch = centroid (hat, 0, sr);
        check (ck < 500 && cs > 1800 && ch > 4000, "kick, snare and hat sit where they should: centroids %.0f, %.0f and %.0f Hz", ck, cs, ch);
        check (lengthMs (ohat) > 2.5 * lengthMs (hat) && lengthMs (click) < 60, "the open hat rings %.0f ms, the closed one %.0f ms, the tongue click %.0f ms", lengthMs (ohat), lengthMs (hat), lengthMs (click));
        const auto hum = hit (14, 0.8, 1.2), humUp = hit (14, 0.8, 1.2, 7.0f);
        const double h0 = pitchOf (hum, (size_t) (0.3 * sr), (size_t) (0.2 * sr), sr), h7 = pitchOf (humUp, (size_t) (0.3 * sr), (size_t) (0.2 * sr), sr);
        check (std::abs (1200 * std::log2 (h0 / 110.0)) < 5 && std::abs (1200 * std::log2 (h7 / h0) - 700) < 5, "the hum holds %.1f Hz while the key is down, and Tune +7 moves it %.0f cents", h0, 1200 * std::log2 (h7 / h0));
        check (lengthMs (hit (13, 1.0, 1.6)) > 900 && lengthMs (hit (13, 0.1, 1.6)) < 400, "the throat bass lasts as long as its key: %.0f ms held a second, %.0f ms tapped", lengthMs (hit (13, 1.0, 1.6)), lengthMs (hit (13, 0.1, 1.6)));
        const auto bird = hit (16, 0.3, 1.2), monster = hit (23, 0.8, 2.2);
        check (centroid (bird, (size_t) (0.02 * sr), sr) > 2200 && centroid (monster, (size_t) (0.3 * sr), sr) < centroid (bird, (size_t) (0.02 * sr), sr) / 3.0, "a songbird is high and a monster is low: centroids %.0f and %.0f Hz", centroid (bird, (size_t) (0.02 * sr), sr), centroid (monster, (size_t) (0.3 * sr), sr));
        auto a = hit (3, 0.1, 0.6), b = hit (3, 0.1, 0.6); bool same = true; for (size_t i = 0; i < a.size(); ++i) same = same && a[i] == b[i];
        check (same, "the same hit twice is identical to the bit");
        auto t0 = std::chrono::steady_clock::now(); double len = 0; for (int k = 0; k < 12; ++k) { auto x = hit (13, 3.9, 4.0); len = x.size() / sr; }
        const double pct = 100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / len;
        check (pct < 40.0, "twelve mouths at once - the worst case, twelve held throat basses on the longest throat - cost %.1f %% of a core", pct);
    }
    std::printf ("== %d passed, %d failed ==\n", passed, failed);
    return failed ? 1 : 0;
}
