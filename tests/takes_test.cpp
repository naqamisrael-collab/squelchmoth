#include <JuceHeader.h>
#include "TakeRank.h"
#include <random>
static int passed = 0, failed = 0;
static void check (bool ok, const juce::String& w) { std::printf ("  %s %s\n", ok ? "PASS" : "FAIL", w.toRawUTF8()); (ok ? passed : failed)++; }
static double mtof (double m) { return 440.0 * std::pow (2.0, (m - 69.0) / 12.0); }

// a sung line: four phrases, each three notes, with a gap between phrases
static std::vector<float> makeTake (double sr, double centsOff, bool clip, double noiseDb, double wobbleCents, double gainDb = -6.0)
{
    const double noteLen = 0.5, gap = 0.6;
    const int notes[12] = { 60, 62, 64,  65, 64, 62,  67, 65, 64,  60, 64, 67 };
    const double total = 4 * (3 * noteLen + gap) + 0.5;
    std::vector<float> x ((size_t) (sr * total), 0.0f);
    std::mt19937 rng (3); std::normal_distribution<float> nd (0.0f, 1.0f);
    const float noise = (float) juce::Decibels::decibelsToGain (noiseDb);
    for (auto& v : x) v = nd (rng) * noise;
    double t = 0.2; double ph = 0;
    for (int p = 0; p < 4; ++p)
    {
        for (int k = 0; k < 3; ++k)
        {
            const int midi = notes[p * 3 + k];
            const int a = (int) (t * sr), len = (int) (noteLen * sr);
            for (int i = 0; i < len && a + i < (int) x.size(); ++i)
            {
                const double tt = i / sr;
                const double wob = wobbleCents * std::sin (2 * M_PI * 5.5 * tt) / 100.0;
                const double f = mtof (midi + centsOff / 100.0 + wob);
                ph += 2 * M_PI * f / sr;
                const double env = juce::jmin (1.0, tt / 0.02) * juce::jmin (1.0, (noteLen - tt) / 0.05);
                double s = std::sin (ph) + 0.4 * std::sin (2 * ph) + 0.2 * std::sin (3 * ph) + 0.1 * std::sin (4 * ph);
                x[(size_t) (a + i)] += (float) (s * 0.3 * env * juce::Decibels::decibelsToGain (gainDb) / 0.5);
            }
            t += noteLen;
        }
        t += gap;
    }
    if (clip) for (auto& v : x) v = juce::jlimit (-1.0f, 1.0f, v * 6.0f);
    return x;
}

int main()
{
    const double sr = 48000.0;
    std::printf ("== TakeRank ==\n");
    auto good  = makeTake (sr, 3.0,  false, -70.0, 2.0);
    auto flat  = makeTake (sr, -42.0, false, -70.0, 2.0);
    auto clipd = makeTake (sr, 3.0,  true,  -70.0, 2.0);
    auto noisy = makeTake (sr, 3.0,  false, -34.0, 2.0);
    auto wobbly= makeTake (sr, 3.0,  false, -70.0, 35.0);

    auto rg = TakeRank::analyse (good.data(),  (int) good.size(),  sr, "good");
    auto rf = TakeRank::analyse (flat.data(),  (int) flat.size(),  sr, "flat");
    auto rc = TakeRank::analyse (clipd.data(), (int) clipd.size(), sr, "clipped");
    auto rn = TakeRank::analyse (noisy.data(), (int) noisy.size(), sr, "noisy");
    auto rw = TakeRank::analyse (wobbly.data(),(int) wobbly.size(),sr, "wobbly");

    check (rg.ok && rf.ok && rc.ok && rn.ok && rw.ok, "all five takes analyse");
    std::printf ("     good: cents %.1f inTune %.0f%% wobble %.1f peak %.1f noise %.1f clipped %d score %.1f phrases %d\n",
                 rg.centsOff, rg.inTuneShare * 100, rg.wobbleCents, rg.peakDb, rg.noiseFloorDb, rg.clippedSamples, rg.score, rg.phrases.size());
    std::printf ("     flat: cents %.1f  | clipped: clipped %d  | noisy: noise %.1f  | wobbly: wobble %.1f\n",
                 rf.centsOff, rc.clippedSamples, rn.noiseFloorDb, rw.wobbleCents);

    check (rg.phrases.size() == 4, "the good take is heard as four phrases (" + juce::String (rg.phrases.size()) + ")");
    check (rg.centsOff < 15.0, "a take sung 3 cents sharp measures under 15 cents off (" + juce::String (rg.centsOff, 1) + ")");
    check (rf.centsOff > 25.0, "a take sung 42 cents flat measures over 25 cents off (" + juce::String (rf.centsOff, 1) + ")");
    check (rc.clippedSamples > 0 && rg.clippedSamples == 0, "clipping is found only in the clipped take");
    check (rn.noiseFloorDb > rg.noiseFloorDb + 15.0, "the noisy take's room is at least 15 dB louder between phrases ("
           + juce::String (rn.noiseFloorDb, 1) + " against " + juce::String (rg.noiseFloorDb, 1) + ")");
    check (rw.wobbleCents > rg.wobbleCents + 3.0, "the wobbly take moves more while holding a note ("
           + juce::String (rw.wobbleCents, 1) + " against " + juce::String (rg.wobbleCents, 1) + ")");
    check (rg.score > rf.score && rg.score > rc.score && rg.score > rn.score && rg.score > rw.score,
           "the clean take ranks above the flat, clipped, noisy and wobbly ones");

    // the comp: phrase 2 of the flat take is the only one sung in tune, so the comp must take it from there
    auto mixed = makeTake (sr, -42.0, false, -70.0, 2.0);
    {   auto fixed = makeTake (sr, 2.0, false, -70.0, 2.0);
        const int a = (int) (1.6 * sr), b = juce::jmin ((int) mixed.size(), (int) (3.4 * sr));
        for (int i = a; i < b; ++i) mixed[(size_t) i] = fixed[(size_t) i]; }
    auto rm = TakeRank::analyse (mixed.data(), (int) mixed.size(), sr, "flat but one good phrase");
    juce::Array<TakeRank::Report> set; set.add (rf); set.add (rm);
    auto plan = TakeRank::comp (set);
    check (plan.size() == 4, "the comp covers every phrase (" + juce::String (plan.size()) + ")");
    int fromMixed = 0; for (auto& c : plan) if (c.take == 1) ++fromMixed;
    std::printf ("     comp: ");
    for (auto& c : plan) std::printf ("p%d<-take%d(%.0f) ", c.phrase + 1, c.take + 1, c.score);
    std::printf ("\n");
    {   // every choice must carry the winning take's own phrase times. They did not once: comp() held a reference
        // into the temporary that juce::Array::operator[] returns, so the score read correctly and the start and
        // end came out of freed memory as zeros.
        bool timesMatch = true;
        for (auto& c : plan)
        {
            const auto& win = set.getReference (c.take).phrases.getReference (c.phrase);
            if (std::abs (c.start - win.start) > 1.0e-9 || std::abs (c.end - win.end) > 1.0e-9 || c.end <= c.start) timesMatch = false;
        }
        check (timesMatch, "every comp choice carries the winning take's own phrase times, and none is empty");
    }
    check (fromMixed >= 1 && fromMixed < plan.size(),
           "it takes the repaired phrase from the second take and leaves the rest (" + juce::String (fromMixed) + " of " + juce::String (plan.size()) + ")");

    std::printf ("\n== %d passed, %d failed ==\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
