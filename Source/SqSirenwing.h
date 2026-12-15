#pragma once
// Sirenwing (2.23): the vocal chain. One plug-in holding eight stages in the order a vocal is mixed - Clean, Tune,
// De-Ess, Tone, Dynamics, Colour, Doubles, Space - each stage one of the Vocal Suite's own processors with one of its
// presets, so nothing here is a cut-down copy of a processor: the tuner is Moth Tune, the compressor is Siren Comp.
// A STYLE (SqSirenwingStyles.h) fills all eight stages at once. LISTEN measures the take on the track; FIT sets the
// chain to what was measured and says which number led to which change. It is a Hive Rack underneath (same audio
// path, same saved state), so a stage opens to the full plug-in and any Signature effect can be put in any stage.
#include "SqSirenwingStyles.h"
#include "VoiceCheck.h"
#include <complex>

namespace SirenListen
{
    /** What Listen measured. The VoiceCheck numbers are only valid when `pitched` is true (it needs sung or spoken
        pitch to tell voice from room); the level and brightness numbers always are. */
    struct Heard
    {
        bool ok = false, pitched = false;
        double seconds = 0;
        double peakDb = -120, loudDb = -120;       // the peak, and the level the loud lines sit at (90th percentile of 50 ms RMS)
        double spreadDb = 0;                       // loud lines against quiet ones (90th - 20th percentile of the sung frames)
        double brightDb = -120;                    // energy above 5 kHz against 300 Hz - 3 kHz
        double floorDb = -120; int gapFrames = 0;  // the full-band level between lines (median of the 50 ms frames at least 20 dB under the loud lines)
        VoiceCheck::Result v;
        juce::String file;
    };

    inline Heard analyse (const float* mono, int n, double sr)
    {
        Heard h; if (mono == nullptr || n < (int) (sr * 1.0) || sr <= 0) return h;
        h.seconds = n / sr;
        const int w = juce::jmax (16, (int) (sr * 0.05));
        std::vector<double> fr;
        float pk = 0;
        for (int i = 0; i + w <= n; i += w)
        {
            double s2 = 0; for (int k = i; k < i + w; ++k) { s2 += (double) mono[k] * mono[k]; pk = juce::jmax (pk, std::abs (mono[k])); }
            fr.push_back (10.0 * std::log10 (s2 / w + 1.0e-12));
        }
        if (fr.empty() || pk < 1.0e-4f) return h;
        h.peakDb = 20.0 * std::log10 ((double) pk);
        auto sorted = fr; std::sort (sorted.begin(), sorted.end());
        h.loudDb = sorted[(size_t) juce::jmin ((int) sorted.size() - 1, (int) (sorted.size() * 0.9))];
        std::vector<double> sung; for (auto d : fr) if (d > h.loudDb - 30.0) sung.push_back (d);
        std::sort (sung.begin(), sung.end());
        if (sung.size() >= 10) h.spreadDb = sung[(size_t) (sung.size() * 0.9)] - sung[(size_t) (sung.size() * 0.2)];
        { std::vector<double> gaps; for (auto d : fr) if (d < h.loudDb - 20.0) gaps.push_back (d);
          std::sort (gaps.begin(), gaps.end()); h.gapFrames = (int) gaps.size(); if (! gaps.empty()) h.floorDb = gaps[gaps.size() / 2]; }
        // brightness over the sung frames only, so a noisy room between lines does not count as a bright voice
        {
            juce::IIRFilter hp1, hp2, bl, bh;
            hp1.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, juce::jmin (5000.0, sr * 0.45)));
            hp2.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, juce::jmin (5000.0, sr * 0.45)));
            bl.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, 300.0));
            bh.setCoefficients (juce::IIRCoefficients::makeLowPass (sr, 3000.0));
            double a = 0, b = 0;
            for (int i = 0; i < n; ++i)
            {
                const float hi = hp2.processSingleSampleRaw (hp1.processSingleSampleRaw (mono[i]));
                const float md = bh.processSingleSampleRaw (bl.processSingleSampleRaw (mono[i]));
                const size_t f = (size_t) (i / w);
                if (f < fr.size() && fr[f] > h.loudDb - 30.0) { a += (double) hi * hi; b += (double) md * md; }
            }
            h.brightDb = 10.0 * std::log10 ((a + 1.0e-12) / (b + 1.0e-12));
        }
        h.v = VoiceCheck::analyse (mono, n, sr);
        h.pitched = h.v.ok;
        h.ok = true;
        return h;
    }

    inline juce::var toVar (const Heard& h)
    {
        auto* o = new juce::DynamicObject(); juce::var v (o);
        auto r1 = [] (double d) { return std::round (d * 10.0) / 10.0; };
        o->setProperty ("file", h.file); o->setProperty ("seconds", r1 (h.seconds));
        o->setProperty ("peak_dbfs", r1 (h.peakDb)); o->setProperty ("loud_lines_dbfs", r1 (h.loudDb));
        o->setProperty ("loud_to_quiet_db", r1 (h.spreadDb)); o->setProperty ("brightness_db", r1 (h.brightDb));
        o->setProperty ("pitched", h.pitched);
        if (h.gapFrames >= 5) o->setProperty ("noise_floor_dbfs", r1 (h.floorDb));
        if (h.pitched)
        {
            o->setProperty ("range", VoiceCheck::noteName (h.v.lowMidi) + " to " + VoiceCheck::noteName (h.v.highMidi));
            o->setProperty ("hum_hz", h.v.humDb > -60.0 ? r1 (h.v.humHz) : 0.0); o->setProperty ("hum_db", r1 (h.v.humDb));
            o->setProperty ("gaps_fall_db", h.v.roomDb > -119.0 ? r1 (-h.v.roomDb) : 0.0);
            o->setProperty ("plosives", h.v.plosives); o->setProperty ("sibilance_percent", r1 (h.v.sibilantShare * 100.0));
            o->setProperty ("low_end_over_mids_db", r1 (h.v.proximityDb)); o->setProperty ("clipped_samples", h.v.clippedSamples);
        }
        return v;
    }
    inline juce::String n0 (double d) { return juce::String (juce::roundToInt (d)); }      // juce::String with 0 decimal places prints every decimal of a double
    inline juce::String lines (const Heard& h)
    {
        if (! h.ok) return "Nothing measured yet.";
        juce::String s;
        s << "LEVEL   loud lines " << juce::String (h.loudDb, 1) << " dBFS, peak " << juce::String (h.peakDb, 1) << " dBFS\n"
          << "RANGE   loud to quiet " << juce::String (h.spreadDb, 1) << " dB\n"
          << "TOP     " << juce::String (h.brightDb, 1) << " dB above 5 kHz against the mids\n"
          << "FLOOR   " << (h.gapFrames >= 5 ? juce::String (h.floorDb, 1) + " dBFS between lines" : juce::String ("the take never goes quiet long enough to measure")) << "\n";
        if (h.pitched)
        {
            if (h.v.roomDb > -119.0) s << "GAPS    fall " << n0 (-h.v.roomDb) << " dB between lines\n";
            if (h.v.humDb > -60.0) s << "HUM     " << SirenListen::n0 (h.v.humHz) << " Hz at " << SirenListen::n0 (h.v.humDb) << " dB\n";
            s << "ESS     " << SirenListen::n0 (h.v.sibilantShare * 100.0) << " % of the voice\n"
              << "LOW END " << juce::String (h.v.proximityDb, 1) << " dB over the mids, " << h.v.plosives << " pops\n"
              << "NOTES   " << VoiceCheck::noteName (h.v.lowMidi) << " to " << VoiceCheck::noteName (h.v.highMidi) << "\n";
        }
        else s << "No steady pitch found, so room, hum and ess were not measured.\n";
        return s;
    }
}

//==============================================================================
/** Match (2.24): the long-term tone of a reference vocal against the tone of this take AFTER the chain, as 24
    third-octave bands, and the equaliser that closes the difference. It matches tone only - the balance of lows,
    mids and highs averaged over the sung parts. It does not change who is singing, the tuning, the dynamics or the space. */
namespace SirenMatch
{
    static constexpr int numBands = 24;
    static constexpr float maxDb = 9.0f;
    inline double centreHz (int k) { return 80.0 * std::pow (2.0, k / 3.0); }       // 80 Hz ... 16.3 kHz
    using Bands = std::array<double, numBands>;

    /** Average power in each band over the frames within 30 dB of the loud ones (so silence and room do not count). */
    /** `right`, when given, makes this a CENTRE measure (2.31): it averages the product of the two channels at each
        frequency, so what is the same in both (the middle of the picture, where a lead vocal sits) adds up and what is
        panned to a side or different in each channel averages away. It is not a vocal separator: a bass and a snare in the middle still count. */
    inline bool ltas (const float* mono, int n, double sr, Bands& outDb, const float* right = nullptr)
    {
        const int order = 12, N = 1 << order, hop = N / 2;
        if (mono == nullptr || n < N * 4 || sr <= 0) return false;
        juce::dsp::FFT fft (order);
        std::vector<float> win ((size_t) N), buf ((size_t) N * 2), bufR ((size_t) N * 2);
        for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / (float) N);
        std::vector<double> lev;
        for (int p = 0; p + N <= n; p += hop) { double s2 = 0; for (int i = 0; i < N; ++i) { const double v = right != nullptr ? 0.5 * ((double) mono[p + i] + right[p + i]) : (double) mono[p + i]; s2 += v * v; } lev.push_back (10.0 * std::log10 (s2 / N + 1.0e-14)); }
        auto sorted = lev; std::sort (sorted.begin(), sorted.end());
        const double gate = sorted[(size_t) juce::jmin ((int) sorted.size() - 1, (int) (sorted.size() * 0.9))] - 30.0;
        std::vector<double> acc ((size_t) N / 2 + 1, 0.0); int used = 0;
        for (size_t f = 0; f < lev.size(); ++f)
        {
            if (lev[f] < gate) continue;
            const int p = (int) f * hop;
            for (int i = 0; i < N; ++i) buf[(size_t) i] = mono[p + i] * win[(size_t) i];
            std::fill (buf.begin() + N, buf.end(), 0.0f);
            if (right == nullptr)
            {
                fft.performFrequencyOnlyForwardTransform (buf.data());
                for (int b = 0; b <= N / 2; ++b) acc[(size_t) b] += (double) buf[(size_t) b] * buf[(size_t) b];
            }
            else
            {
                for (int i = 0; i < N; ++i) bufR[(size_t) i] = right[p + i] * win[(size_t) i];
                std::fill (bufR.begin() + N, bufR.end(), 0.0f);
                fft.performRealOnlyForwardTransform (buf.data(), true); fft.performRealOnlyForwardTransform (bufR.data(), true);
                for (int b = 0; b <= N / 2; ++b)
                {
                    const double lr = buf[(size_t) b * 2], li = buf[(size_t) b * 2 + 1], rr = bufR[(size_t) b * 2], ri = bufR[(size_t) b * 2 + 1];
                    acc[(size_t) b] += lr * rr + li * ri;        // the cross-spectrum: what is the same in both channels adds up frame after frame, what is not averages away
                }
            }
            ++used;
        }
        if (used < 8) return false;
        if (right != nullptr) for (auto& a : acc) a = juce::jmax (a, 0.0);
        for (int k = 0; k < numBands; ++k)
        {
            const double lo = centreHz (k) * std::pow (2.0, -1.0 / 6.0), hi = centreHz (k) * std::pow (2.0, 1.0 / 6.0);
            const int b0 = juce::jmax (1, (int) std::ceil (lo * N / sr)), b1 = juce::jmin (N / 2, (int) std::floor (hi * N / sr));
            double s = 0; int cnt = 0; for (int b = b0; b <= b1; ++b) { s += acc[(size_t) b]; ++cnt; }
            outDb[(size_t) k] = cnt > 0 && hi < sr * 0.47 ? 10.0 * std::log10 (s / used + 1.0e-20) : -300.0;
        }
        return true;
    }
    /** What to add to `mine` to reach `ref`: the difference with the overall level taken out (average over 200 Hz - 8 kHz),
        eased across neighbouring bands and held inside +-9 dB. A band either signal does not reach is left alone. */
    inline std::array<float, numBands> curve (const Bands& ref, const Bands& mine)
    {
        std::array<double, numBands> d {}; std::array<bool, numBands> ok {};
        double refMax = -300, mineMax = -300; for (int k = 0; k < numBands; ++k) { refMax = juce::jmax (refMax, ref[(size_t) k]); mineMax = juce::jmax (mineMax, mine[(size_t) k]); }
        double mean = 0; int cnt = 0;
        for (int k = 0; k < numBands; ++k)
        {
            ok[(size_t) k] = ref[(size_t) k] > refMax - 70.0 && mine[(size_t) k] > mineMax - 70.0;
            d[(size_t) k] = ok[(size_t) k] ? ref[(size_t) k] - mine[(size_t) k] : 0.0;
            if (ok[(size_t) k] && centreHz (k) >= 200.0 && centreHz (k) <= 8000.0) { mean += d[(size_t) k]; ++cnt; }
        }
        mean = cnt > 0 ? mean / cnt : 0.0;
        std::array<float, numBands> out {};
        for (int k = 0; k < numBands; ++k)
        {
            if (! ok[(size_t) k]) { out[(size_t) k] = 0; continue; }
            auto at = [&] (int j) { j = juce::jlimit (0, numBands - 1, j); return ok[(size_t) j] ? d[(size_t) j] - mean : d[(size_t) k] - mean; };
            out[(size_t) k] = (float) juce::jlimit ((double) -maxDb, (double) maxDb, 0.25 * at (k - 1) + 0.5 * at (k) + 0.25 * at (k + 1));
        }
        return out;
    }
    inline double peakDbAt (const juce::IIRCoefficients& c, double hz, double sr)
    {
        const double w = 2.0 * juce::MathConstants<double>::pi * hz / sr;
        const std::complex<double> z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2.0 * w);
        const auto num = (double) c.coefficients[0] + (double) c.coefficients[1] * z1 + (double) c.coefficients[2] * z2;
        const auto den = 1.0 + (double) c.coefficients[3] * z1 + (double) c.coefficients[4] * z2;
        return 20.0 * std::log10 (std::abs (num / den) + 1.0e-12);
    }
    /** 24 bell filters in a row whose COMBINED response passes through the wanted curve at every band centre (bells
        overlap, so each bell's own gain is solved for; fifteen passes bring the centres within a tenth of a dB). */
    inline void design (const std::array<float, numBands>& wantDb, double sr, std::array<juce::IIRCoefficients, numBands>& out, std::array<bool, numBands>& active)
    {
        const double Q = 4.318;
        std::array<double, numBands> g {};
        for (int k = 0; k < numBands; ++k) { active[(size_t) k] = centreHz (k) < sr * 0.42; g[(size_t) k] = active[(size_t) k] ? (double) wantDb[(size_t) k] * 0.6 : 0.0; }
        auto build = [&] { for (int k = 0; k < numBands; ++k) if (active[(size_t) k]) out[(size_t) k] = juce::IIRCoefficients::makePeakFilter (sr, centreHz (k), Q, (float) std::pow (10.0, g[(size_t) k] / 20.0)); };
        for (int it = 0; it < 15; ++it)
        {
            build();
            for (int k = 0; k < numBands; ++k)
            {
                if (! active[(size_t) k]) continue;
                double resp = 0; for (int j = 0; j < numBands; ++j) if (active[(size_t) j]) resp += peakDbAt (out[(size_t) j], centreHz (k), sr);
                g[(size_t) k] = juce::jlimit (-15.0, 15.0, g[(size_t) k] + 0.7 * ((double) wantDb[(size_t) k] - resp));
            }
        }
        build();
    }
    inline double responseDb (const std::array<juce::IIRCoefficients, numBands>& c, const std::array<bool, numBands>& active, double hz, double sr)
    { double r = 0; for (int j = 0; j < numBands; ++j) if (active[(size_t) j]) r += peakDbAt (c[(size_t) j], hz, sr); return r; }
}

namespace SirenMatch
{
    /** secStart / secEnd (seconds on the song's timeline; 2.34): the curve is kept for that stretch of the song only. */
    struct Range { double refStart = 0, refEnd = 0, takeStart = 0, takeEnd = 0; bool centre = false; double secStart = -1, secEnd = -1; };
    struct Section { double start = 0, end = 0; juce::String ref; std::array<float, numBands> gains {}; };
    constexpr int maxSections = 8;
}

//==============================================================================
class SqSirenwingPlugin : public SqHiveRackPlugin
{
public:
    SQ_COLOUR_IDENTITY (SqSirenwingPlugin, "Sirenwing", "sqmSirenwing", "Sirenwing")
    enum Stage { clean, tune, deEss, tone, dynamics, colour, doubles, space, numStages };
    static juce::StringArray stageNames() { return { "Clean", "Tune", "De-Ess", "Tone", "Dynamics", "Colour", "Doubles", "Space" }; }
    /** The processors made for each stage (any Signature effect can still be put in any stage). */
    static juce::StringArray stageChoices (int i)
    {
        switch (i)
        {
            case clean:    return { "Clean Room" };
            case tune:     return { "Moth Tune", "Moth Tune FX 2" };
            case deEss:    return { "Hush De-Ess 2", "Sibyl De-Ess" };
            case tone:     return { "Siren EQ", "Mic Closet" };
            case dynamics: return { "Siren Comp" };
            case colour:   return { "Cinder", "Ember Tape", "Exhale", "Masquerade", "Larva Filter 2", "Mutant" };
            case doubles:  return { "Double Wing 2", "Hive Choir", "Mirror Shift" };
            case space:    return { "Siren Verb", "Wingbeat Echo" };
            default:       return {};
        }
    }

    SqSirenwingPlugin (te::PluginCreationInfo info) : SqHiveRackPlugin (info)
    {
        auto um = getUndoManager();
        style.referTo (state, "style", um, -1);
        heard.referTo (state, "heard", nullptr, {});
        matchCurve.referTo (state, "matchCurve", um, {}); matchAmount.referTo (state, "matchAmount", um, 100.0f); matchRef.referTo (state, "matchRef", um, {}); matchSections.referTo (state, "matchSections", um, {});
        loadedStyle = (int) std::round ((double) state.getProperty ("style", -1));
    }
    ~SqSirenwingPlugin() override { notifyListenersOfDeletion(); }

    juce::CachedValue<int> style;
    juce::CachedValue<juce::String> heard;        // what Listen last measured, as the face shows it
    juce::CachedValue<juce::String> matchCurve, matchRef;     // 24 band gains in dB ("" = no match), and the reference's file name
    juce::CachedValue<juce::String> matchSections;            // 2.34: curves that hold for a stretch of the song: "start|end|ref|g0,g1,..." joined by ';'
    juce::CachedValue<float> matchAmount;                     // 0-100 %: how much of the curve is applied
    int loadedStyle = -1;
    juce::StringArray lastFit;                    // what Fit last changed and why

    // ---------------------------------------------------------------- styles
    static int findStyle (const juce::String& name)
    {
        const auto& ss = SirenStyles::styles();
        for (int i = 0; i < (int) ss.size(); ++i) if (juce::String (ss[(size_t) i].name).equalsIgnoreCase (name)) return i;
        for (int i = 0; i < (int) ss.size(); ++i) if (juce::String (ss[(size_t) i].name).fromFirstOccurrenceOf (" | ", false, false).equalsIgnoreCase (name)) return i;
        for (int i = 0; i < (int) ss.size(); ++i) if (juce::String (ss[(size_t) i].name).containsIgnoreCase (name)) return i;
        return -1;
    }
    juce::String styleName() const
    {
        const auto& ss = SirenStyles::styles();
        return loadedStyle >= 0 && loadedStyle < (int) ss.size() ? juce::String (ss[(size_t) loadedStyle].name) : juce::String ("(custom)");
    }
    /** Loads style k into all eight stages. The song's key stays on the tuner; the last chain can be brought back. */
    void applyStyle (int k)
    {
        resetProps (getUndoManager());
        state.setProperty ("style", k, getUndoManager());
    }
    void resetProps (juce::UndoManager* um) override
    {
        if (! restoring) { pushUndo(); rememberKey(); }
        style.setValue (-1, um); loadedStyle = -1;
        if (! restoring) { matchCurve.setValue ({}, um); matchRef.setValue ({}, um); matchSections.setValue ({}, um); }     // a match was measured against the old chain
        SqHiveRackPlugin::resetProps (um);
    }
    void valueTreePropertyChanged (juce::ValueTree& v, const juce::Identifier& id) override
    {
        if (v == state && id == juce::Identifier ("style") && ! restoring)
        {
            const int k = (int) std::round ((double) state.getProperty ("style", -1));
            if (k != loadedStyle) loadStyle (k);
        }
        if (v == state && (id == juce::Identifier ("matchCurve") || id == juce::Identifier ("matchAmount") || id == juce::Identifier ("matchSections"))) redesignMatch();
        SqHiveRackPlugin::valueTreePropertyChanged (v, id);
    }

    // ---------------------------------------------------------------- stages
    bool stageOn (int i) const { auto* p = slotPlugin (i); return p != nullptr && p->isEnabled(); }
    void setStageOn (int i, bool on) { if (auto* p = slotPlugin (i)) { p->setEnabled (on); changed(); } }
    /** Puts a processor (and one of its presets) in a stage; the tuner keeps the song's key. */
    juce::String setStage (int i, const juce::String& pluginName, const juce::String& presetName)
    {
        if (i < 0 || i >= numStages) return "Stage must be 1-8 or one of " + stageNames().joinIntoString (", ");
        pushUndo(); rememberKey();
        auto e = setSlot (i, pluginName, presetName);
        if (e.isEmpty()) { restoreKey(); loadedStyle = -1; state.setProperty ("style", -1, nullptr); }
        return e;
    }
    SqTunePlugin* tuner() const
    {
        for (int i = 0; i < numSlots; ++i) if (auto* t = dynamic_cast<SqTunePlugin*> (slotPlugin (i))) return t;
        return nullptr;
    }
    double getLatencySeconds() override
    {
        double t = 0; for (int i = 0; i < numSlots; ++i) if (auto* p = slotPlugin (i)) if (p->isEnabled()) t += p->getLatencySeconds();
        return t;
    }


    // ---------------------------------------------------------------- match
    bool hasMatch() const { return matchCurve.get().isNotEmpty() || matchSections.get().isNotEmpty(); }
    /** The curves that hold for a stretch of the song, in time order (2.34). */
    std::vector<SirenMatch::Section> sections() const
    {
        std::vector<SirenMatch::Section> out;
        for (auto& e : juce::StringArray::fromTokens (matchSections.get(), ";", ""))
        {
            const auto f = juce::StringArray::fromTokens (e, "|", ""); if (f.size() < 4) continue;
            SirenMatch::Section sc; sc.start = f[0].getDoubleValue(); sc.end = f[1].getDoubleValue(); sc.ref = f[2];
            const auto t = juce::StringArray::fromTokens (f[3], ",", "");
            for (int k = 0; k < SirenMatch::numBands && k < t.size(); ++k) sc.gains[(size_t) k] = juce::jlimit (-SirenMatch::maxDb, SirenMatch::maxDb, t[k].getFloatValue());
            if (sc.end > sc.start && (int) out.size() < SirenMatch::maxSections) out.push_back (sc);
        }
        std::sort (out.begin(), out.end(), [] (const SirenMatch::Section& a, const SirenMatch::Section& b) { return a.start < b.start; });
        return out;
    }
    void writeSections (const std::vector<SirenMatch::Section>& v)
    {
        juce::StringArray all;
        for (auto& sc : v) { juce::StringArray g; for (float x : sc.gains) g.add (juce::String (x, 2)); all.add (juce::String (sc.start, 3) + "|" + juce::String (sc.end, 3) + "|" + sc.ref.replaceCharacters ("|;", "  ") + "|" + g.joinIntoString (",")); }
        matchSections.setValue (all.joinIntoString (";"), getUndoManager());
    }
    /** Takes one section's curve away (1 = the earliest); the others and the curve for everywhere else stay (2.38). */
    bool removeSection (int oneBased)
    {
        auto v = sections(); if (oneBased < 1 || oneBased > (int) v.size()) return false;
        pushUndo(); v.erase (v.begin() + (oneBased - 1)); writeSections (v); redesignMatch(); changed(); return true;
    }
    /** Which curve is in force at a time on the song's line: 0 = the one for everywhere else, 1.. = a section. */
    int sectionAt (double seconds) const { const auto v = sections(); for (int i = 0; i < (int) v.size(); ++i) if (seconds >= v[(size_t) i].start && seconds < v[(size_t) i].end) return i + 1; return 0; }
    /** Where a time on the song's line falls in the take's file, or -1 when no clip of this track is there. */
    double takeTimeAt (double seconds) const
    {
        auto* t = dynamic_cast<te::AudioTrack*> (const_cast<SqSirenwingPlugin*> (this)->getOwnerTrack()); if (t == nullptr) return -1;
        for (auto c : t->getClips())
            if (auto* wc = dynamic_cast<te::WaveAudioClip*> (c))
            { const auto pos = wc->getPosition(); if (seconds >= pos.getStart().inSeconds() && seconds < pos.getEnd().inSeconds()) return seconds - pos.getStart().inSeconds() + pos.getOffset().inSeconds(); }
        return -1;
    }
    juce::File takeFileAt (double seconds) const
    {
        auto* t = dynamic_cast<te::AudioTrack*> (const_cast<SqSirenwingPlugin*> (this)->getOwnerTrack()); if (t == nullptr) return {};
        for (auto c : t->getClips())
            if (auto* wc = dynamic_cast<te::WaveAudioClip*> (c))
            { const auto pos = wc->getPosition(); if (seconds >= pos.getStart().inSeconds() && seconds < pos.getEnd().inSeconds()) return te::AudioFile (wc->getPlaybackFile()).getFile(); }
        return {};
    }
    std::array<float, SirenMatch::numBands> matchBands() const
    {
        std::array<float, SirenMatch::numBands> b {}; const auto t = juce::StringArray::fromTokens (matchCurve.get(), ",", "");
        for (int k = 0; k < SirenMatch::numBands && k < t.size(); ++k) b[(size_t) k] = juce::jlimit (-SirenMatch::maxDb, SirenMatch::maxDb, t[k].getFloatValue());
        return b;
    }
    void clearMatch() { pushUndo(); matchCurve.setValue ({}, getUndoManager()); matchRef.setValue ({}, getUndoManager()); matchSections.setValue ({}, getUndoManager()); changed(); }
    /** The equaliser's combined response at a frequency, as it is running now (for the face and the tests). */
    double matchResponseDb (double hz, int which = -1) const
    {
        if (! matchOn.load()) return 0.0;
        const int k = juce::jlimit (0, juce::jmax (0, designedCount - 1), which < 0 ? liveIdx.load() : which);
        return SirenMatch::responseDb (designedSet[(size_t) k].c, designedSet[(size_t) k].act, hz, designedRate);
    }
    int sectionPlaying() const { return liveIdx.load(); }
    juce::File takeFile() const
    {
        juce::File file; auto* t = dynamic_cast<te::AudioTrack*> (const_cast<SqSirenwingPlugin*> (this)->getOwnerTrack());
        if (t == nullptr) return file;
        double longest = 0;
        for (auto c : t->getClips())
            if (auto* wc = dynamic_cast<te::WaveAudioClip*> (c))
            { const double len = wc->getPosition().getLength().inSeconds(); if (len > longest) { longest = len; file = te::AudioFile (wc->getPlaybackFile()).getFile(); } }
        return file;
    }
    static bool readFile (const juce::File& f, juce::AudioBuffer<float>& stereo, double& fileSr, double maxSeconds, double startSeconds = 0.0, double endSeconds = 0.0, bool* wasStereo = nullptr)
    {
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
        if (r == nullptr || r->sampleRate <= 0) return false;
        const juce::int64 s0 = juce::jlimit ((juce::int64) 0, (juce::int64) r->lengthInSamples, (juce::int64) (juce::jmax (0.0, startSeconds) * r->sampleRate));
        juce::int64 avail = (juce::int64) r->lengthInSamples - s0; if (endSeconds > startSeconds) avail = juce::jmin (avail, (juce::int64) ((endSeconds - startSeconds) * r->sampleRate));
        const int n = (int) juce::jmin ((juce::int64) (r->sampleRate * maxSeconds), avail);
        if (n < 8) return false;
        stereo.setSize (2, n); r->read (&stereo, 0, n, s0, true, true);
        if (r->numChannels < 2) stereo.copyFrom (1, 0, stereo, 0, 0, n);
        if (wasStereo != nullptr) *wasStereo = r->numChannels >= 2;
        fileSr = r->sampleRate; return true;
    }
    static std::vector<float> toMono (const juce::AudioBuffer<float>& b)
    { std::vector<float> m ((size_t) b.getNumSamples()); for (int i = 0; i < b.getNumSamples(); ++i) m[(size_t) i] = 0.5f * (b.getSample (0, i) + b.getSample (1, i)); return m; }
    /** Runs audio through a private copy of this chain (same stages, same settings, Match off), faster than real time. */
    bool renderThroughChain (juce::AudioBuffer<float>& io, double fileSr)
    {
        flushPluginStateToValueTree();
        auto st = state.createCopy(); st.removeProperty (te::IDs::id, nullptr); st.setProperty ("matchCurve", juce::String(), nullptr); st.setProperty ("matchSections", juce::String(), nullptr);
        auto np = edit.engine.getPluginManager().createNewPlugin (edit, st);
        auto* c = dynamic_cast<SqSirenwingPlugin*> (np.get()); if (c == nullptr) return false;
        const int block = 512;
        te::PluginInitialisationInfo info { te::TimePosition(), fileSr, block };
        c->baseClassInitialise (info);
        te::MidiMessageArray midi;
        for (int pos = 0; pos < io.getNumSamples(); pos += block)
        {
            const int n = juce::jmin (block, io.getNumSamples() - pos);
            float* ch[2] = { io.getWritePointer (0, pos), io.getWritePointer (1, pos) };
            juce::AudioBuffer<float> view (ch, 2, n); midi.clear();
            te::PluginRenderContext rc (&view, 0, n, &midi, 0.0, te::TimeRange (te::TimePosition::fromSeconds (pos / fileSr), te::TimeDuration::fromSeconds (n / fileSr)), true, false, true, false);
            c->applyToBuffer (rc);
        }
        c->baseClassDeinitialise();
        return true;
    }
    /** Which part of each file to compare (seconds; an end of 0 = to the end), and whether to take only the middle of a stereo reference. */
    using MatchRange = SirenMatch::Range;
    struct MatchReport { juce::String refName, takeName; bool centreUsed = false; double refSeconds = 0, takeSeconds = 0; std::array<float, SirenMatch::numBands> curve {}; float biggest = 0; double biggestHz = 0; int held = 0; };
    /** Reads the reference, runs this track's take through the chain as it is now, and sets the Match equaliser to the
        difference in tone. Returns an error text or empty. */
    juce::String matchTo (const juce::File& ref, MatchReport& rep, juce::File take = {}, MatchRange range = {})
    {
        if (! ref.existsAsFile()) return "No file at \"" + ref.getFullPathName() + "\"";
        const bool forSection = range.secEnd > range.secStart && range.secStart >= 0;
        if (forSection)
        {
            // a stretch of the song: the take is whatever of this track plays there, unless the caller said otherwise
            if ((int) sections().size() >= SirenMatch::maxSections && sectionAt (range.secStart) == 0) return "There are already " + juce::String (SirenMatch::maxSections) + " sections with their own curve. Clear the match to start again.";
            if (take == juce::File()) take = takeFileAt (range.secStart);
            if (take == juce::File()) return "No clip of this track plays at that point in the song";
            if (range.takeEnd <= range.takeStart) { const double a0 = takeTimeAt (range.secStart); if (a0 < 0) return "No clip of this track plays at that point in the song"; range.takeStart = a0; range.takeEnd = a0 + (range.secEnd - range.secStart); }
        }
        if (take == juce::File()) take = takeFile();
        if (take == juce::File()) return "No audio clip on this track to compare with the reference. Record or import the vocal first.";
        juce::AudioBuffer<float> rb, tb; double rsr = 0, tsr = 0; bool refStereo = false;
        if (! readFile (ref, rb, rsr, 180.0, range.refStart, range.refEnd, &refStereo)) return "\"" + ref.getFileName() + "\" is not audio this program can read";
        if (! readFile (take, tb, tsr, 90.0, range.takeStart, range.takeEnd)) return "\"" + take.getFileName() + "\" is not audio this program can read";
        SirenMatch::Bands R, T;
        rep.centreUsed = range.centre && refStereo;
        if (rep.centreUsed) { if (! SirenMatch::ltas (rb.getReadPointer (0), rb.getNumSamples(), rsr, R, rb.getReadPointer (1))) return "\"" + ref.getFileName() + "\" has too little in the middle of its stereo picture to take a tone from"; }
        else { const auto m = toMono (rb); if (! SirenMatch::ltas (m.data(), (int) m.size(), rsr, R)) return "\"" + ref.getFileName() + "\" is too short or too quiet to take a tone from (it needs a second or more of voice)"; }
        if (! renderThroughChain (tb, tsr)) return "Could not run the take through the chain";
        { const auto m = toMono (tb); if (! SirenMatch::ltas (m.data(), (int) m.size(), tsr, T)) return "The take is too short or too quiet to compare"; }
        rep.curve = SirenMatch::curve (R, T); rep.refName = ref.getFileName(); rep.takeName = take.getFileName(); rep.refSeconds = rb.getNumSamples() / rsr; rep.takeSeconds = tb.getNumSamples() / tsr;
        juce::StringArray txt;
        for (int k = 0; k < SirenMatch::numBands; ++k)
        {
            txt.add (juce::String (rep.curve[(size_t) k], 2));
            if (std::abs (rep.curve[(size_t) k]) > std::abs (rep.biggest)) { rep.biggest = rep.curve[(size_t) k]; rep.biggestHz = SirenMatch::centreHz (k); }
            if (std::abs (rep.curve[(size_t) k]) >= SirenMatch::maxDb - 0.01f) ++rep.held;
        }
        pushUndo();
        if (forSection)
        {
            auto v = sections();
            v.erase (std::remove_if (v.begin(), v.end(), [&] (const SirenMatch::Section& o) { return o.start < range.secEnd && o.end > range.secStart; }), v.end());      // a new section replaces what it overlaps
            if ((int) v.size() >= SirenMatch::maxSections) return "There are already " + juce::String (SirenMatch::maxSections) + " sections with their own curve";
            SirenMatch::Section sc; sc.start = range.secStart; sc.end = range.secEnd; sc.ref = ref.getFileName(); sc.gains = rep.curve; v.push_back (sc);
            writeSections (v);
        }
        else
        {
            matchRef.setValue (ref.getFileName() + (rep.centreUsed ? "  (its centre)" : ""), getUndoManager());
            matchCurve.setValue (txt.joinIntoString (","), getUndoManager());
        }
        redesignMatch(); changed();
        return {};
    }
    void initialise (const te::PluginInitialisationInfo& info) override
    {
        SqHiveRackPlugin::initialise (info);
        for (auto& bk : matchFilters) for (auto& ch : bk) for (auto& f : ch) f.reset();
        fadeBuf.setSize (2, juce::jmax (64, info.blockSizeSamples * 2), false, true, true);
        bankA = 0; fading = false; liveIdx.store (0); heldIdx = -1;
        redesignMatch();
    }
    void applyToBuffer (const te::PluginRenderContext& fc) override
    {
        SqHiveRackPlugin::applyToBuffer (fc);
        if (fc.destBuffer == nullptr || fc.bufferNumSamples <= 0 || ! matchOn.load (std::memory_order_relaxed)) return;
        if (matchDirty.load (std::memory_order_acquire))
        {
            const juce::SpinLock::ScopedTryLockType tl (matchLock);
            if (tl.isLocked()) { liveSet = pendingSet; liveCount = pendingCount; liveStarts = pendingStarts; liveEnds = pendingEnds; heldIdx = -1; fading = false; matchDirty.store (false, std::memory_order_release); }
        }
        // which curve this moment of the song has (2.34): a section's own, or the one for everywhere else
        const double now = fc.editTime.getStart().inSeconds() + 0.06; int want = 0;      // (2.35: the fade starts 60 ms early, so it is half done on the bar line)
        for (int i = 1; i < liveCount; ++i) if (now >= liveStarts[(size_t) i] && now < liveEnds[(size_t) i]) { want = i; break; }
        auto load = [this] (int bank, int idx, bool clear)
        {
            for (int c = 0; c < 2; ++c) for (int k = 0; k < SirenMatch::numBands; ++k)
            { auto& f = matchFilters[(size_t) bank][(size_t) c][(size_t) k]; if (liveSet[(size_t) idx].act[(size_t) k]) f.setCoefficients (liveSet[(size_t) idx].c[(size_t) k]); if (clear) f.reset(); }
        };
        if (heldIdx < 0) { heldIdx = want; load (bankA, heldIdx, false); liveIdx.store (heldIdx); }                    // first block, or the curves were redesigned
        else if (want != heldIdx && ! fading) { fadeTo = want; load (1 - bankA, fadeTo, true); fading = true; fadePos = 0; fadeLen = juce::jmax (1, (int) (0.12 * sr)); }
        auto& b = *fc.destBuffer; const int nch = juce::jmin (2, b.getNumChannels()); const int n = fc.bufferNumSamples;
        auto run = [this] (int bank, int idx, int c, float* d, int num) { for (int k = 0; k < SirenMatch::numBands; ++k) if (liveSet[(size_t) idx].act[(size_t) k]) matchFilters[(size_t) bank][(size_t) c][(size_t) k].processSamples (d, num); };
        const bool cross = fading && n <= fadeBuf.getNumSamples();
        if (fading && ! cross) { bankA = 1 - bankA; heldIdx = fadeTo; fading = false; liveIdx.store (heldIdx); }       // (a block too long to cross-fade: just change over)
        for (int c = 0; c < nch; ++c)
        {
            float* d = b.getWritePointer (c, fc.bufferStartSample);
            if (cross)
            {
                // the old curve and the new one both run for an eighth of a second and are mixed across: no step, no zip
                float* e = fadeBuf.getWritePointer (c); std::copy (d, d + n, e);
                run (bankA, heldIdx, c, d, n); run (1 - bankA, fadeTo, c, e, n);
                for (int i = 0; i < n; ++i) { const float w = juce::jmin (1.0f, (float) (fadePos + i) / (float) fadeLen); d[i] += (e[i] - d[i]) * w; }
            }
            else run (bankA, heldIdx, c, d, n);
            for (int i = 0; i < n; ++i) if (! std::isfinite (d[i])) d[i] = 0;
        }
        if (cross) { fadePos += n; if (fadePos >= fadeLen) { bankA = 1 - bankA; heldIdx = fadeTo; fading = false; liveIdx.store (heldIdx); } }
        float po = 0; for (int c = 0; c < nch; ++c) po = juce::jmax (po, b.getMagnitude (c, fc.bufferStartSample, fc.bufferNumSamples)); levelOut = po;
    }

    // ---------------------------------------------------------------- undo (the rack's slots are not on the edit's undo list)
    bool canUndo() const { return ! undoStack.empty(); }
    bool undoLast()
    {
        if (undoStack.empty()) return false;
        auto t = undoStack.back(); undoStack.pop_back();
        for (int i = state.getNumChildren(); --i >= 0;) if (state.getChild (i).hasType ("HIVESLOT")) state.removeChild (i, nullptr);
        for (int i = 0; i < t.getNumChildren(); ++i) state.appendChild (t.getChild (i).createCopy(), nullptr);
        rebuildFromState();
        loadedStyle = (int) t.getProperty ("style", -1); state.setProperty ("style", loadedStyle, nullptr);
        bank.params[(size_t) input]->setParameter ((float) (double) t.getProperty ("input", 0.0), juce::sendNotification);
        loadedStyleEdited = (bool) t.getProperty ("edited", false); lastFit.clear();
        matchRef.setValue (t.getProperty ("matchRef", {}).toString(), nullptr); matchCurve.setValue (t.getProperty ("matchCurve", {}).toString(), nullptr); matchSections.setValue (t.getProperty ("matchSections", {}).toString(), nullptr); redesignMatch();
        changed();
        return true;
    }

    // ---------------------------------------------------------------- listen and fit
    /** Measures the longest audio clip on this plug-in's track (or `file`). Returns an error text or empty. */
    juce::String listen (SirenListen::Heard& h, juce::File file = {})
    {
        if (file == juce::File())
        {
            auto* t = dynamic_cast<te::AudioTrack*> (getOwnerTrack());
            if (t == nullptr) return "Sirenwing is not on an audio track";
            double longest = 0;
            for (auto c : t->getClips())
                if (auto* wc = dynamic_cast<te::WaveAudioClip*> (c))
                {
                    const double len = wc->getPosition().getLength().inSeconds();
                    if (len > longest) { longest = len; file = te::AudioFile (wc->getPlaybackFile()).getFile(); }
                }
            if (file == juce::File()) return "No audio clip on \"" + t->getName() + "\" to listen to. Record or import the vocal first.";
        }
        if (! file.existsAsFile()) return "No file at \"" + file.getFullPathName() + "\"";
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (file));
        if (r == nullptr) return "\"" + file.getFileName() + "\" is not audio this program can read";
        const int n = (int) juce::jmin ((juce::int64) (r->sampleRate * 300.0), (juce::int64) r->lengthInSamples);
        if (n < (int) r->sampleRate) return "That is under a second of audio.";
        juce::AudioBuffer<float> buf ((int) juce::jmax (1u, r->numChannels), n);
        r->read (&buf, 0, n, 0, true, true);
        std::vector<float> mono ((size_t) n);
        for (int i = 0; i < n; ++i) { double s = 0; for (int ch = 0; ch < buf.getNumChannels(); ++ch) s += buf.getSample (ch, i); mono[(size_t) i] = (float) (s / buf.getNumChannels()); }
        h = SirenListen::analyse (mono.data(), n, r->sampleRate);
        h.file = file.getFileName();
        if (! h.ok) return "\"" + file.getFileName() + "\" is silent.";
        lastHeard = h; heard.setValue (SirenListen::lines (h), nullptr);
        changed();
        return {};
    }
    SirenListen::Heard lastHeard;

    /** The level the chain's presets are set up for: loud lines at this many dBFS (RMS). */
    static constexpr double targetLoudDb = -18.0;

    /** Sets the chain to what Listen measured. Every change is one line: the number, the rule, what was set.
        The rules are fixed and written here in full; nothing is learned or guessed at run time. */
    juce::StringArray fit (const SirenListen::Heard& h)
    {
        juce::StringArray out; if (! h.ok) return out;
        using SirenListen::n0;
        pushUndo();
        auto setP = [] (te::Plugin* p, const char* id, float v) -> float
        {
            if (p == nullptr) return 0;
            if (auto* ap = findParam (*p, id)) { ap->setParameter (ap->getValueRange().clipValue (v), juce::sendNotification); return ap->getCurrentValue(); }
            return 0;
        };
        auto getP = [] (te::Plugin* p, const char* id) -> float { if (p != nullptr) if (auto* ap = findParam (*p, id)) return ap->getCurrentValue(); return 0; };
        auto presetIn = [this] (int stage, const char* plug, const char* preset) { rememberKey(); setSlot (stage, plug, preset); restoreKey(); };

        // 1. level: every compressor and de-esser threshold in the chain assumes loud lines near -18 dBFS
        {
            const float g = (float) juce::jlimit (-24.0, 12.0, targetLoudDb - h.loudDb);
            const float room = (float) juce::jmax (0.0, -1.0 - h.peakDb);          // never push the take's own peak past -1 dBFS
            const float use = std::round (juce::jmin (g, room) * 2.0f) / 2.0f;
            bank.params[(size_t) input]->setParameter (use, juce::sendNotification);
            out.add ("Input " + juce::String (use > 0 ? "+" : "") + juce::String (use, 1) + " dB: loud lines sit at " + juce::String (h.loudDb, 1) + " dBFS, the chain is set up for "
                     + SirenListen::n0 (targetLoudDb) + (use < g - 0.4f ? " (held back so the " + juce::String (h.peakDb, 1) + " dBFS peak stays under -1)" : juce::String()));
        }
        // 2. clean: hum first, then noise by the level between lines; a quiet take gets nothing
        if (h.pitched && h.v.humDb > -50.0) { presetIn (clean, "Clean Room", "Hum & Buzz | Hum Only Auto"); out.add ("Clean -> Hum Only Auto: " + n0 (h.v.humHz) + " Hz hum at " + n0 (h.v.humDb) + " dB (acts above -50)"); }
        else if (h.gapFrames < 5)       out.add ("Clean left as the style set it: the take never goes quiet long enough to measure its noise floor");
        else if (h.floorDb > -45.0)     { presetIn (clean, "Clean Room", "Noise & Hiss | Broadband Strong"); out.add ("Clean -> Broadband Strong: " + juce::String (h.floorDb, 1) + " dBFS between lines (above -45)"); }
        else if (h.floorDb > -55.0)     { presetIn (clean, "Clean Room", "One Knob | Standard Clean"); out.add ("Clean -> Standard Clean: " + juce::String (h.floorDb, 1) + " dBFS between lines (-55 to -45)"); }
        else if (h.floorDb > -68.0)     { presetIn (clean, "Clean Room", "One Knob | Light Clean"); out.add ("Clean -> Light Clean: " + juce::String (h.floorDb, 1) + " dBFS between lines (-68 to -55)"); }
        else if (slotPlugin (clean) != nullptr) { setStageOn (clean, false); out.add ("Clean off: " + juce::String (h.floorDb, 1) + " dBFS between lines is already under -68"); }
        if (h.pitched)
        {
            if (h.v.roomDb > -18.0) out.add ("Note, nothing changed: between lines the sound only falls " + n0 (-h.v.roomDb) + " dB. A ringing room reads like that, and so does a take sung without gaps - if you can hear the room, try stage 1, Clean Room, a Rooms preset.");

            // 3. de-ess: a lot of ess gets more range, very little gets less (the stage stays on - Tone and Dynamics bring ess up)
            if (auto* d = dynamic_cast<SqHushDeEss2Plugin*> (slotPlugin (deEss)))
            {
                const double pc = h.v.sibilantShare * 100.0;
                if (pc > 25.0)      { const float a = setP (d, "softRange", getP (d, "softRange") + 4.0f), b = setP (d, "hardRange", getP (d, "hardRange") + 3.0f); out.add ("De-Ess range up to " + SirenListen::n0 (a) + " / " + SirenListen::n0 (b) + " dB: ess is " + SirenListen::n0 (pc) + " % of the voice (above 25)"); }
                else if (pc < 6.0)  { const float a = setP (d, "softRange", getP (d, "softRange") - 3.0f), b = setP (d, "hardRange", getP (d, "hardRange") - 3.0f); out.add ("De-Ess range down to " + SirenListen::n0 (a) + " / " + SirenListen::n0 (b) + " dB: ess is only " + SirenListen::n0 (pc) + " % of the voice (under 6)"); }
            }
            // 4. tone: a boomy close mic gets the low cut raised
            if (auto* q = dynamic_cast<SqSirenEqPlugin*> (slotPlugin (tone)))
            {
                if (h.v.proximityDb > 6.0)
                {
                    const float want = h.v.proximityDb > 10.0 ? 140.0f : 110.0f;
                    if (getP (q, "hpFreq") < want) { setP (q, "hpFreq", want); out.add ("Tone low cut " + SirenListen::n0 (want) + " Hz: the low end is " + juce::String (h.v.proximityDb, 1) + " dB over the mids (above 6)"); }
                }
                else if (h.v.plosives >= 3 && getP (q, "hpFreq") < 90.0f) { setP (q, "hpFreq", 90.0f); out.add ("Tone low cut 90 Hz: " + juce::String (h.v.plosives) + " pops under 120 Hz (3 or more)"); }
            }
        }
        // 5. tone: a dull or a sharp top (measured against the mids over the sung parts only)
        if (auto* q = dynamic_cast<SqSirenEqPlugin*> (slotPlugin (tone)))
        {
            if (h.brightDb < -36.0)      { const float a = setP (q, "airGain", getP (q, "airGain") + 3.0f); out.add ("Tone Air +3 dB (now " + juce::String (a, 1) + "): the top is " + juce::String (h.brightDb, 1) + " dB against the mids (duller than -36)"); }
            else if (h.brightDb > -14.0) { const float a = setP (q, "airGain", getP (q, "airGain") - 3.0f); out.add ("Tone Air -3 dB (now " + juce::String (a, 1) + "): the top is " + juce::String (h.brightDb, 1) + " dB against the mids (brighter than -14)"); }
        }
        // 6. dynamics: a very uneven take is caught earlier, an already even one later
        if (auto* c = dynamic_cast<SqSirenCompPlugin*> (slotPlugin (dynamics)))
        {
            if (h.spreadDb > 15.0)     { const float a = setP (c, "thr1", getP (c, "thr1") - 3.0f); out.add ("Dynamics threshold 3 dB lower (now " + juce::String (a, 1) + " dB): loud and quiet lines are " + juce::String (h.spreadDb, 1) + " dB apart (above 15)"); }
            else if (h.spreadDb < 6.0) { const float a = setP (c, "thr1", getP (c, "thr1") + 4.0f); out.add ("Dynamics threshold 4 dB higher (now " + juce::String (a, 1) + " dB): the take is already even, " + juce::String (h.spreadDb, 1) + " dB loud to quiet (under 6)"); }
        }
        if (h.pitched && h.v.clippedSamples > 0) out.add ("Not fixable here: " + juce::String (h.v.clippedSamples) + " samples of this take are clipped. Record it again lower.");
        loadedStyleEdited = true;
        lastFit = out;
        changed();
        return out;
    }
    bool loadedStyleEdited = false;

private:
    struct MatchDesign { std::array<juce::IIRCoefficients, SirenMatch::numBands> c; std::array<bool, SirenMatch::numBands> act {}; };
    using DesignSet = std::array<MatchDesign, SirenMatch::maxSections + 1>;       // [0] everywhere else, [1..] the sections
    std::array<std::array<std::array<juce::IIRFilter, SirenMatch::numBands>, 2>, 2> matchFilters;      // two banks, so one curve can fade into the next
    DesignSet pendingSet, liveSet, designedSet; int pendingCount = 1, liveCount = 1, designedCount = 1; double designedRate = 44100.0;
    std::array<double, SirenMatch::maxSections + 1> pendingStarts {}, pendingEnds {}, liveStarts {}, liveEnds {};
    juce::AudioBuffer<float> fadeBuf; int bankA = 0, heldIdx = -1, fadeTo = 0, fadePos = 0, fadeLen = 1; bool fading = false; std::atomic<int> liveIdx { 0 };
    juce::SpinLock matchLock; std::atomic<bool> matchDirty { false }, matchOn { false };
    void redesignMatch()
    {
        const float amt = juce::jlimit (0.0f, 100.0f, matchAmount.get()) / 100.0f;
        if (! hasMatch() || amt < 0.005f) { matchOn.store (false); return; }
        const double sr = this->sr > 0 ? this->sr : 44100.0; designedRate = sr;      // (before the engine has started there is still a curve to draw)
        DesignSet set; std::array<double, SirenMatch::maxSections + 1> st {}, en {}; int count = 1;
        { std::array<float, SirenMatch::numBands> want {}; if (matchCurve.get().isNotEmpty()) { want = matchBands(); for (auto& w : want) w *= amt; } SirenMatch::design (want, sr, set[0].c, set[0].act); }
        for (auto& sc : sections()) { auto want = sc.gains; for (auto& w : want) w *= amt; SirenMatch::design (want, sr, set[(size_t) count].c, set[(size_t) count].act); st[(size_t) count] = sc.start; en[(size_t) count] = sc.end; ++count; }
        { const juce::SpinLock::ScopedLockType sl (matchLock); pendingSet = set; pendingCount = count; pendingStarts = st; pendingEnds = en; }
        designedSet = set; designedCount = count;
        matchDirty.store (true, std::memory_order_release); matchOn.store (true);
    }
    std::vector<juce::ValueTree> undoStack;
    int keptRoot = -1, keptScale = -1;

    void pushUndo()
    {
        bool any = false; for (int i = 0; i < numSlots; ++i) any = any || slotPlugin (i) != nullptr;
        if (! any) return;
        writeSlotsToState();
        juce::ValueTree t ("SIRENSNAP"); t.setProperty ("style", loadedStyle, nullptr); t.setProperty ("input", (double) bank[input], nullptr); t.setProperty ("edited", loadedStyleEdited, nullptr); t.setProperty ("matchCurve", matchCurve.get(), nullptr); t.setProperty ("matchRef", matchRef.get(), nullptr); t.setProperty ("matchSections", matchSections.get(), nullptr);
        for (int i = 0; i < state.getNumChildren(); ++i) if (state.getChild (i).hasType ("HIVESLOT")) t.appendChild (state.getChild (i).createCopy(), nullptr);
        undoStack.push_back (t);
        if (undoStack.size() > 12) undoStack.erase (undoStack.begin());
    }
    void rememberKey()
    {
        if (auto* t = tuner()) { keptRoot = t->keyRoot.get(); keptScale = t->scaleIndex.get(); }
        else if (keptRoot < 0 && edit.state.hasProperty ("sqmKeyRoot")) { keptRoot = (int) edit.state["sqmKeyRoot"]; keptScale = (int) edit.state.getProperty ("sqmKeyScale", 0); }
    }
    void restoreKey()
    {
        if (keptRoot < 0) return;
        if (auto* t = tuner()) { t->keyRoot.setValue (keptRoot, nullptr); t->scaleIndex.setValue (keptScale, nullptr); }
    }
    void loadStyle (int k)
    {
        const auto& ss = SirenStyles::styles();
        if (k < 0 || k >= (int) ss.size()) { loadedStyle = -1; return; }
        const auto& s = ss[(size_t) k];
        for (int i = 0; i < numStages; ++i)
        {
            if (s.slots[i].plugin[0] == 0) clearSlot (i);
            else setSlot (i, s.slots[i].plugin, s.slots[i].preset);
        }
        routing.setValue (0, nullptr);
        restoreKey();
        loadedStyle = k; loadedStyleEdited = false;
        changed();
    }
};
