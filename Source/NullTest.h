#pragma once
// The null test: two versions of the same audio compared sample for sample - what is left when one is taken from the
// other. Engineers do it by hand (import both, flip one's polarity, listen to the sum); here it is measured: how loud
// the difference is, where it starts, where it is worst, which part of the spectrum it is in, and - when the two are
// not the same - whether one is simply the other moved, turned up or down, or flipped.
#include <JuceHeader.h>

namespace NullTest
{
    /** Self-test only: called between the two bounces (and the two stem passes) of a session null test, so the test can
        make the session differ on purpose and see the tracks named. Empty in the app. */
    inline std::function<void()> betweenBouncesForTests;

    struct Result
    {
        bool ok = false; juce::String error;
        double sampleRate = 0; int channels = 0; juce::int64 lengthA = 0, lengthB = 0, compared = 0;
        juce::int64 differing = 0;                     // samples (over every channel) that are not bit-for-bit the same
        double levelDb = -200, diffDb = -200, diffPeakDb = -200;      // A's RMS, the difference's RMS and peak (dBFS)
        double firstSeconds = -1, worstSeconds = -1, worstDb = -200;  // where the difference starts; its loudest 100 ms
        double bandDb[3] = { -200, -200, -200 };       // the difference under 200 Hz, 200 Hz to 4 kHz, above 4 kHz
        // what B is to A, when it is not the same:
        int offsetSamples = 0;                         // B is A this many samples later (negative: earlier)
        double gainDb = 0;                             // ...and this much louder
        bool flipped = false;                          // ...with its polarity turned over
        double afterDb = -200;                         // the difference's RMS once those three are undone
    };

    inline double db (double meanSquare)   { return 10.0 * std::log10 (meanSquare + 1.0e-20); }

    /** RMS-style mean square of a - g * b[shifted by off], over the overlap. */
    inline double residual (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, int off, double g, juce::int64& count)
    {
        const int ch = juce::jmin (a.getNumChannels(), b.getNumChannels()); double s = 0; count = 0;
        const int i0 = juce::jmax (0, -off), i1 = juce::jmin (a.getNumSamples(), b.getNumSamples() - off);
        for (int c = 0; c < ch; ++c)
        {
            const float* x = a.getReadPointer (c); const float* y = b.getReadPointer (c);
            for (int i = i0; i < i1; ++i) { const double d = (double) x[i] - g * (double) y[i + off]; s += d * d; }
        }
        count = (juce::int64) juce::jmax (0, i1 - i0) * ch;
        return count > 0 ? s / (double) count : 0.0;
    }

    inline Result compare (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, double sampleRate, int maxOffsetSamples = 2048)
    {
        Result r; r.sampleRate = sampleRate; r.channels = juce::jmin (a.getNumChannels(), b.getNumChannels());
        r.lengthA = a.getNumSamples(); r.lengthB = b.getNumSamples();
        const int n = juce::jmin (a.getNumSamples(), b.getNumSamples()), ch = r.channels;
        if (n <= 0 || ch <= 0) { r.error = "Nothing to compare: one of the two is empty."; return r; }
        r.ok = true; r.compared = n;

        // as they are
        double sA = 0, sD = 0, peak = 0; juce::int64 first = -1;
        const int win = juce::jmax (1, (int) (0.1 * sampleRate)); std::vector<double> perWin ((size_t) (n / win + 1), 0.0);
        for (int c = 0; c < ch; ++c)
        {
            const float* x = a.getReadPointer (c); const float* y = b.getReadPointer (c);
            for (int i = 0; i < n; ++i)
            {
                const double d = (double) x[i] - (double) y[i];
                sA += (double) x[i] * x[i]; sD += d * d;
                if (x[i] != y[i]) { ++r.differing; if (first < 0 || i < first) first = i; peak = juce::jmax (peak, std::abs (d)); perWin[(size_t) (i / win)] += d * d; }
            }
        }
        const double cnt = (double) n * ch;
        r.levelDb = db (sA / cnt); r.diffDb = db (sD / cnt); r.diffPeakDb = 20.0 * std::log10 (peak + 1.0e-10);
        if (first >= 0) r.firstSeconds = (double) first / sampleRate;
        { size_t w = 0; for (size_t k = 1; k < perWin.size(); ++k) if (perWin[k] > perWin[w]) w = k;
          if (r.differing > 0) { r.worstSeconds = (double) w * win / sampleRate; r.worstDb = db (perWin[w] / ((double) win * ch)); } }
        r.afterDb = r.diffDb;
        if (r.differing == 0) return r;

        // where in the spectrum the difference is: two one-pole splits at 200 Hz and 4 kHz
        {
            const double k1 = 1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 200.0 / sampleRate), k2 = 1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 4000.0 / sampleRate);
            double e[3] = { 0, 0, 0 };
            for (int c = 0; c < ch; ++c)
            {
                const float* x = a.getReadPointer (c); const float* y = b.getReadPointer (c); double lo = 0, mid = 0;
                for (int i = 0; i < n; ++i)
                {
                    const double d = (double) x[i] - (double) y[i];
                    lo += k1 * (d - lo); mid += k2 * (d - mid);
                    e[0] += lo * lo; e[1] += (mid - lo) * (mid - lo); e[2] += (d - mid) * (d - mid);
                }
            }
            for (int k = 0; k < 3; ++k) r.bandDb[k] = db (e[k] / cnt);
        }

        // is B simply A moved, turned up or down, or flipped? The offset that lines them up best (on a mono mix of the
        // loudest two seconds), then the gain that fits best at that offset.
        {
            const int seg = juce::jmin (n, (int) (2.0 * sampleRate)); int at = 0;
            if (n > seg)
            {
                std::vector<double> e ((size_t) (n / win + 1), 0.0);
                for (int i = 0; i < n; ++i) { const double v = a.getSample (0, i); e[(size_t) (i / win)] += v * v; }
                const int span = seg / win; double best = -1; double run = 0;
                for (int k = 0; k < (int) e.size(); ++k) { run += e[(size_t) k]; if (k >= span) run -= e[(size_t) (k - span)]; if (k >= span - 1 && run > best) { best = run; at = juce::jmax (0, (k - span + 1) * win); } }
                at = juce::jmin (at, n - seg);
            }
            std::vector<double> ma ((size_t) seg), mb ((size_t) n);
            for (int i = 0; i < seg; ++i) { double v = 0; for (int c = 0; c < ch; ++c) v += a.getSample (c, at + i); ma[(size_t) i] = v; }
            for (int i = 0; i < n; ++i) { double v = 0; for (int c = 0; c < ch; ++c) v += b.getSample (c, i); mb[(size_t) i] = v; }
            double bestCorr = 0; int bestOff = 0;
            for (int off = -maxOffsetSamples; off <= maxOffsetSamples; ++off)
            {
                if (at + off < 0 || at + off + seg > n) continue;
                double s = 0; for (int i = 0; i < seg; i += 2) s += ma[(size_t) i] * mb[(size_t) (at + off + i)];
                if (std::abs (s) > std::abs (bestCorr)) { bestCorr = s; bestOff = off; }
            }
            // least-squares gain of A onto B at that offset: a ~ g * b
            double sab = 0, sbb = 0;
            const int i0 = juce::jmax (0, -bestOff), i1 = juce::jmin (n, n - bestOff);
            for (int c = 0; c < ch; ++c) { const float* x = a.getReadPointer (c); const float* y = b.getReadPointer (c); for (int i = i0; i < i1; ++i) { sab += (double) x[i] * y[i + bestOff]; sbb += (double) y[i + bestOff] * y[i + bestOff]; } }
            if (sbb > 1.0e-18)
            {
                const double g = sab / sbb; juce::int64 c2 = 0;
                const double after = db (residual (a, b, bestOff, g, c2));
                // only worth saying when undoing it takes at least 12 dB off the difference
                if (std::abs (g) > 1.0e-6 && after < r.diffDb - 12.0)
                {
                    r.offsetSamples = bestOff; r.flipped = g < 0; r.gainDb = -20.0 * std::log10 (std::abs (g)); r.afterDb = after;
                    if (std::abs (r.gainDb) < 0.005) r.gainDb = 0;
                }
            }
        }
        return r;
    }

    /** Reads both files whole (as float) and compares them. differenceFile, when given, receives A minus B as a 32-bit float WAV. */
    inline Result compareFiles (const juce::File& fa, const juce::File& fb, const juce::File& differenceFile = {})
    {
        Result r; juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> ra (fm.createReaderFor (fa)), rb (fm.createReaderFor (fb));
        if (ra == nullptr) { r.error = "Cannot read " + fa.getFullPathName(); return r; }
        if (rb == nullptr) { r.error = "Cannot read " + fb.getFullPathName(); return r; }
        if (std::abs (ra->sampleRate - rb->sampleRate) > 0.5) { r.error = "The two files are at different sample rates (" + juce::String (ra->sampleRate, 0) + " and " + juce::String (rb->sampleRate, 0) + " Hz): a null test needs the same rate."; return r; }
        if (ra->lengthInSamples > 60 * 60 * 192000ll || rb->lengthInSamples > 60 * 60 * 192000ll) { r.error = "Too long to compare in one go."; return r; }
        const int ch = (int) juce::jmin (ra->numChannels, rb->numChannels);
        juce::AudioBuffer<float> a (ch, (int) ra->lengthInSamples), b (ch, (int) rb->lengthInSamples);
        ra->read (&a, 0, a.getNumSamples(), 0, true, true); rb->read (&b, 0, b.getNumSamples(), 0, true, true);
        r = compare (a, b, ra->sampleRate);
        if (r.ok && differenceFile != juce::File())
        {
            const int n = (int) r.compared; juce::AudioBuffer<float> d (ch, n);
            for (int c = 0; c < ch; ++c) for (int i = 0; i < n; ++i) d.setSample (c, i, a.getSample (c, i) - b.getSample (c, i));
            differenceFile.deleteFile();
            if (auto out = differenceFile.createOutputStream())
            {
                juce::WavAudioFormat wav;
                if (auto* w = wav.createWriterFor (out.get(), ra->sampleRate, (unsigned int) ch, 32, {}, 0)) { out.release(); std::unique_ptr<juce::AudioFormatWriter> wr (w); wr->writeFromAudioSampleBuffer (d, 0, n); }
            }
        }
        return r;
    }

    inline juce::String clock (double seconds)   { const int m = (int) (seconds / 60.0); return juce::String (m) + ":" + juce::String (seconds - 60.0 * m, 3).paddedLeft ('0', 6); }

    /** The result in words a person can act on. */
    inline juce::String describe (const Result& r)
    {
        if (! r.ok) return r.error;
        juce::String s;
        if (r.differing == 0)
        {
            s << "They null: every one of " << juce::String (r.compared * r.channels) << " samples is the same.";
            if (r.lengthA != r.lengthB) s << " (One file is " << juce::String (std::abs (r.lengthA - r.lengthB)) << " samples longer; the part they share is identical.)";
            return s;
        }
        const double rel = r.diffDb - r.levelDb;
        s << "They do not null. The difference is " << juce::String (r.diffDb, 1) << " dBFS (" << juce::String (rel, 1) << " dB against the audio itself, peak " << juce::String (r.diffPeakDb, 1) << " dBFS), in "
          << juce::String (r.differing) << " of " << juce::String (r.compared * r.channels) << " samples. It starts at " << clock (r.firstSeconds) << " and is loudest around " << clock (r.worstSeconds) << " (" << juce::String (r.worstDb, 1) << " dBFS).";
        s << " By range: under 200 Hz " << juce::String (r.bandDb[0], 1) << ", 200 Hz to 4 kHz " << juce::String (r.bandDb[1], 1) << ", above 4 kHz " << juce::String (r.bandDb[2], 1) << " dBFS.";
        if (r.diffDb < -120.0) s << " That is below the last bit of a 24-bit file: dither or rounding, nothing to hear.";
        else if (r.afterDb < r.diffDb - 12.0)
        {
            juce::StringArray what;
            if (r.offsetSamples != 0) what.add (juce::String (std::abs (r.offsetSamples)) + " samples " + (r.offsetSamples > 0 ? "later" : "earlier") + " (" + juce::String (1000.0 * std::abs (r.offsetSamples) / r.sampleRate, 2) + " ms)");
            if (std::abs (r.gainDb) >= 0.005) what.add (juce::String (std::abs (r.gainDb), 2) + " dB " + (r.gainDb > 0 ? "louder" : "quieter"));
            if (r.flipped) what.add ("with its polarity flipped");
            s << " The second is the first " << what.joinIntoString (", ") << ": with that undone the difference is " << juce::String (r.afterDb, 1) << " dBFS.";
        }
        if (r.lengthA != r.lengthB) s << " (Lengths differ by " << juce::String (std::abs (r.lengthA - r.lengthB)) << " samples; only the shared part was compared.)";
        return s;
    }
}
