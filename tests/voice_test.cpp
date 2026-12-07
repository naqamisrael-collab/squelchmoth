#include <JuceHeader.h>
#include "VoiceCheck.h"
#include <random>
static int passed = 0, failed = 0;
static void check (bool ok, const juce::String& w) { std::printf ("  %s %s\n", ok ? "PASS" : "FAIL", w.toRawUTF8()); (ok ? passed : failed)++; }
static double mtof (double m) { return 440.0 * std::pow (2.0, (m - 69.0) / 12.0); }

// a singer walking up and down a range, loudest in the middle of it
static std::vector<float> sing (double sr, int lowMidi, int highMidi, double noiseDb = -70.0)
{
    std::vector<float> x;
    std::mt19937 rng (4); std::uniform_real_distribution<float> uni (-1.0f, 1.0f);
    const double noteLen = 0.45, gap = 0.08;
    double ph = 0;
    auto addNote = [&] (int midi)
    {
        const int len = (int) (sr * noteLen);
        const double mid = 0.5 * (lowMidi + highMidi);
        const double easy = 1.0 - juce::jmin (1.0, std::abs (midi - mid) / (0.5 * (highMidi - lowMidi) + 1e-9));
        const double amp = 0.10 + 0.22 * easy;                       // loudest in the middle of the range
        for (int i = 0; i < len; ++i)
        {
            const double t = i / sr; ph += 2 * M_PI * mtof (midi) / sr;
            const double env = juce::jmin (1.0, t / 0.03) * juce::jmin (1.0, (noteLen - t) / 0.06);
            double v = std::sin (ph) + 0.45 * std::sin (2 * ph) + 0.22 * std::sin (3 * ph) + 0.1 * std::sin (4 * ph);
            x.push_back ((float) (v * amp * env / 1.8));
        }
        for (int i = 0; i < (int) (sr * gap); ++i) x.push_back (0.0f);
    };
    for (int m = lowMidi; m <= highMidi; ++m) addNote (m);
    for (int m = highMidi; m >= lowMidi; --m) addNote (m);
    const float noise = (float) juce::Decibels::decibelsToGain (noiseDb);
    std::mt19937 r2 (8); std::normal_distribution<float> nd (0.0f, 1.0f);
    for (auto& v : x) v += nd (r2) * noise;
    return x;
}

int main()
{
    const double sr = 48000.0;
    std::printf ("== VoiceCheck ==\n");
    auto clean = sing (sr, 48, 69);                 // C3 to A4
    auto r = VoiceCheck::analyse (clean.data(), (int) clean.size(), sr);
    check (r.ok, "a clean warm-up measures");
    std::printf ("     range %s-%s, strong %s-%s, hum %.0f dB, room %.0f dB, plosives %d, noise %.0f\n",
                 VoiceCheck::noteName (r.lowMidi).toRawUTF8(), VoiceCheck::noteName (r.highMidi).toRawUTF8(),
                 VoiceCheck::noteName (r.strongLowMidi).toRawUTF8(), VoiceCheck::noteName (r.strongHighMidi).toRawUTF8(),
                 r.humDb, r.roomDb, r.plosives, r.noiseFloorDb);
    check (std::abs (r.lowMidi - 48.0) <= 2.0 && std::abs (r.highMidi - 69.0) <= 2.0,
           "the range it heard is the range that was sung, within two semitones");
    check (r.strongLowMidi > r.lowMidi && r.strongHighMidi < r.highMidi,
           "the strong zone sits inside the range, not at its edges");
    check (! r.minorKeys.isEmpty() || ! r.majorKeys.isEmpty(), "it recommends keys");
    const auto words = VoiceCheck::describe (r);
    check (words.contains ("Keys that put the hook where this voice is strong") && words.contains ("not the keys this voice can reach"),
           "and says plainly that this is about where the big note lands, not about what can be reached");
    check (words.contains ("in this room, on this day"), "and that the range is what it heard today, not a verdict on the singer");
    check (r.advice.isEmpty(), "a clean quiet take earns no advice (" + juce::String (r.advice.size()) + " notes)");

    // 60 Hz hum
    { auto h = clean; for (size_t i = 0; i < h.size(); ++i) h[i] += (float) (0.015 * std::sin (2 * M_PI * 60.0 * i / sr));
      auto rh = VoiceCheck::analyse (h.data(), (int) h.size(), sr);
      check (std::abs (rh.humHz - 60.0) < 0.1 && rh.humDb > -40.0, "60 Hz hum is found (" + juce::String (rh.humDb, 0) + " dB)");
      check (VoiceCheck::describe (rh).contains ("hum"), "and the advice names it before the session");
      check (std::abs (rh.lowMidi - r.lowMidi) <= 1.0,
             "and the hum is NOT counted as the lowest note sung - 60 Hz is B1 and dragged the range an octave down ("
             + VoiceCheck::noteName (rh.lowMidi) + " against " + VoiceCheck::noteName (r.lowMidi) + ")"); }

    // plosives: low-frequency thumps with no pitch
    { auto p = clean;
      for (int k = 1; k <= 6; ++k)
      { const int a = (int) (sr * 0.9 * k); for (int i = 0; i < (int) (sr * 0.05) && a + i < (int) p.size(); ++i)
            p[(size_t)(a+i)] += (float) (0.5 * std::sin (2 * M_PI * 45.0 * i / sr) * std::exp (-i / (sr * 0.012))); }
      auto rp = VoiceCheck::analyse (p.data(), (int) p.size(), sr);
      check (rp.plosives >= 3, "plosive bursts are counted (" + juce::String (rp.plosives) + ")");
      check (VoiceCheck::describe (rp).contains ("pop filter"), "and the advice is a pop filter or singing off-axis"); }

    // a live room: a dense decaying tail added to the dry take
    { auto wet = clean;
      std::mt19937 rr (21); std::uniform_real_distribution<float> u2 (-1.0f, 1.0f);
      const int taps = 600; std::vector<int> d (taps); std::vector<float> g (taps);
      for (int k = 0; k < taps; ++k) { d[k] = (int) (sr * (0.01 + 0.5 * (k / (double) taps))); g[k] = (float) (u2 (rr) * 0.5 * std::exp (-3.0 * k / (double) taps)); }
      for (int i = (int) wet.size() - 1; i >= 0; --i)
      { float acc = 0; for (int k = 0; k < taps; ++k) { const int j = i - d[k]; if (j >= 0) acc += clean[(size_t) j] * g[k]; } wet[(size_t) i] += acc * 0.25f; }
      auto rw = VoiceCheck::analyse (wet.data(), (int) wet.size(), sr);
      check (rw.roomDb > -18.0, "a live room fills the gaps between notes (" + juce::String (rw.roomDb, 0) + " dB below the singing)");
      check (VoiceCheck::describe (rw).contains ("The room rings"), "and the advice is to move off the wall before recording");
      check (r.roomDb < -18.0, "while a dry room drops away between notes (" + juce::String (r.roomDb, 0) + " dB)"); }

    // a clipped take
    { auto c = clean; for (auto& v : c) v = juce::jlimit (-1.0f, 1.0f, v * 9.0f);
      auto rc = VoiceCheck::analyse (c.data(), (int) c.size(), sr);
      check (rc.clippedSamples > 0 && VoiceCheck::describe (rc).contains ("already clipped"),
             "a clipped take is called clipped, with the gain advice"); }

    // too little to go on
    { std::vector<float> tiny ((size_t) (sr * 1.0), 0.0f);
      check (! VoiceCheck::analyse (tiny.data(), (int) tiny.size(), sr).ok, "a second of silence is refused, not guessed at"); }

    std::printf ("\n== %d passed, %d failed ==\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
