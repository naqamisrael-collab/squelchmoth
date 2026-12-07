#include <JuceHeader.h>
#include "MasterCompare.h"
#include <random>
static int passed = 0, failed = 0;
static void check (bool ok, const juce::String& w) { std::printf ("  %s %s\n", ok ? "PASS" : "FAIL", w.toRawUTF8()); (ok ? passed : failed)++; }

struct Mix { std::vector<float> L, R; double sr = 48000.0; };

// a mix with verses and choruses: a kick, a bass, a pad and hats, quiet sections and loud ones
static Mix makeMix (double sr, double seconds)
{
    Mix m; m.sr = sr;
    const int n = (int) (sr * seconds);
    m.L.assign ((size_t) n, 0.0f); m.R.assign ((size_t) n, 0.0f);
    std::mt19937 rng (5); std::uniform_real_distribution<float> uni (-1.0f, 1.0f);
    const double beat = 60.0 / 100.0;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr;
        const double sectionGain = std::fmod (t, 16.0) < 8.0 ? 0.45 : 1.0;          // verse then chorus
        double a = 0.08 * std::sin (2 * M_PI * 55.0 * t);                            // bass, centred
        a += 0.05 * std::sin (2 * M_PI * 220.0 * t) + 0.04 * std::sin (2 * M_PI * 330.0 * t);
        double l = a, r = a;
        const double pad = 0.03 * std::sin (2 * M_PI * 440.0 * t);
        l += pad; r += 0.03 * std::sin (2 * M_PI * 441.5 * t);                       // a little width up top
        const double inBeat = std::fmod (t, beat);
        if (inBeat < 0.09) { const double e = std::exp (-inBeat * 45.0); const double f = 45 + 90 * e; l += 0.55 * std::sin (2 * M_PI * f * t) * e; r += 0.55 * std::sin (2 * M_PI * f * t) * e; }
        if (std::fmod (t, beat / 2) < 0.012) { const double h = uni (rng) * 0.05 * std::exp (-std::fmod (t, beat / 2) * 300.0); l += h; r += h * 0.8; }
        m.L[(size_t) i] = (float) (l * sectionGain); m.R[(size_t) i] = (float) (r * sectionGain);
    }
    return m;
}

// "mastering": make-up gain into a hard limiter, with a high shelf - the usual trade
static Mix master (const Mix& in, double driveDb, double shelfDb)
{
    Mix out = in;
    juce::IIRFilter sL, sR;
    sL.setCoefficients (juce::IIRCoefficients::makeHighShelf (in.sr, 6000.0, 0.7, (float) juce::Decibels::decibelsToGain (shelfDb)));
    sR.setCoefficients (juce::IIRCoefficients::makeHighShelf (in.sr, 6000.0, 0.7, (float) juce::Decibels::decibelsToGain (shelfDb)));
    const float g = (float) juce::Decibels::decibelsToGain (driveDb);
    for (size_t i = 0; i < out.L.size(); ++i)
    {
        float l = sL.processSingleSampleRaw (out.L[i] * g), r = sR.processSingleSampleRaw (out.R[i] * g);
        out.L[i] = std::tanh (l * 1.2f) * 0.85f; out.R[i] = std::tanh (r * 1.2f) * 0.85f;
    }
    return out;
}

int main()
{
    const double sr = 48000.0;
    std::printf ("== MasterCompare ==\n");
    auto mix = makeMix (sr, 34.0);
    auto mastered = master (mix, 9.0, 2.5);

    auto a = MasterCompare::measure (mix.L.data(), mix.R.data(), (int) mix.L.size(), sr);
    auto b = MasterCompare::measure (mastered.L.data(), mastered.R.data(), (int) mastered.L.size(), sr);
    check (a.ok && b.ok, "both mixes measure");
    std::printf ("     before: rms %.1f crest %.1f corr %.2f side %.1f air %.1f spread %.1f\n", a.rmsDb, a.crestDb, a.correlation, a.sideDb, a.bands[5], a.shortTermSpreadDb);
    std::printf ("     after : rms %.1f crest %.1f corr %.2f side %.1f air %.1f spread %.1f\n", b.rmsDb, b.crestDb, b.correlation, b.sideDb, b.bands[5], b.shortTermSpreadDb);

    check (b.rmsDb > a.rmsDb + 4.0, "the mastered version measures louder (" + juce::String (b.rmsDb - a.rmsDb, 1) + " dB RMS)");
    check (b.crestDb < a.crestDb - 1.0, "and gave up crest to get there (" + juce::String (b.crestDb - a.crestDb, 1) + " dB)");
    check (b.bands[4] > a.bands[4] || b.bands[5] > a.bands[5], "the high shelf shows up in the top two bands");
    check (b.shortTermSpreadDb < a.shortTermSpreadDb, "the loud and quiet sections are closer together than they were");

    // the report must name the trade, flag a hot ceiling, and refuse to say "better"
    a.lufs = -16.0; a.lra = 9.0; a.truePeakDb = -6.0;
    b.lufs = -7.5;  b.lra = 4.0; b.truePeakDb = -0.4;
    const auto words = MasterCompare::describe (a, b, "mix", "master");
    check (words.contains ("LOUDNESS") && words.contains ("+8.5 LU"), "the report states the loudness change in LU");
    check (words.contains ("above -1 dBTP"), "a true peak over -1 dBTP is flagged for lossy encoders");
    check (words.contains ("DYNAMICS") && words.contains ("crest"), "the dynamics trade is stated");
    check (words.contains ("does NOT say is whether it is better") && words.contains ("SAME loudness"),
           "and it refuses to call it better, telling you to match loudness before judging");

    // a mix whose low end is out of phase must be caught
    Mix wide = mix;
    for (size_t i = 0; i < wide.R.size(); ++i) wide.R[i] = -wide.R[i];
    auto w = MasterCompare::measure (wide.L.data(), wide.R.data(), (int) wide.L.size(), sr);
    w.lufs = -10; w.truePeakDb = -2; w.lra = 5;
    const auto wideWords = MasterCompare::describe (a, w, "mix", "out of phase");
    check (w.correlation < 0.0, "an out-of-phase master measures a negative correlation (" + juce::String (w.correlation, 2) + ")");
    check (wideWords.contains ("thin out badly") || wideWords.contains ("summed to mono"),
           "and the report warns what that does on a phone or in a club");

    std::printf ("\n== %d passed, %d failed ==\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
