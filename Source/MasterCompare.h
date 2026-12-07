#pragma once
// Squelchmoth 2.2 - MasterCompare: what mastering actually DID to the song, in numbers and in words.
//
// "Does it sound better?" is not a question a program can answer. "What changed?" is, and most of the time it is
// the question the owner is really asking: the master came back louder, and louder always sounds better for the
// first ten seconds, so the only way to judge it is to see what was traded for the volume. This measures a before
// and an after and reports the trade: how much louder, how much dynamic range went, where the tone moved, what
// happened to the stereo picture and the low end in mono, and whether the ceiling is safe for streaming.
//
// It never says "better". It says what changed, flags what is likely to be a problem, and leaves the verdict where
// it belongs.

#include <JuceHeader.h>

namespace MasterCompare
{
    struct Picture
    {
        bool ok = false;
        double seconds = 0;
        double lufs = -100, lra = 0, truePeakDb = -100, samplePeakDb = -100, rmsDb = -100;
        double crestDb = 0;                 // sample peak minus RMS: how much transient is left
        double bands[6] {};                 // dB relative to the whole: sub, low, low-mid, mid, high, air
        double correlation = 0;             // +1 mono, 0 wide, negative out of phase
        double sideDb = -100;               // side energy against mid
        double monoLowLossDb = 0;           // how much low end is lost when the mix is summed to mono
        double shortTermSpreadDb = 0;       // how much the loudness moves over the song (macro dynamics)
    };

    static const char* bandName (int i)
    {
        static const char* n[6] = { "sub (below 60 Hz)", "low (60-250 Hz)", "low mid (250 Hz - 1 kHz)",
                                    "mid (1-4 kHz)", "high (4-10 kHz)", "air (above 10 kHz)" };
        return n[juce::jlimit (0, 5, i)];
    }

    /** Everything that can be measured from the samples themselves. Loudness figures are filled in by the caller
        (the engine's own R128 meter measures the file), so this stays testable without a file on disk. */
    inline Picture measure (const float* L, const float* R, int n, double sr)
    {
        Picture p;
        if (L == nullptr || n < 1024 || sr <= 0) return p;
        p.ok = true; p.seconds = n / sr;
        const bool stereo = R != nullptr;

        double sum2 = 0, mid2 = 0, side2 = 0, lr = 0, l2 = 0, r2 = 0; float peak = 0;
        for (int i = 0; i < n; ++i)
        {
            const double a = L[i], b = stereo ? R[i] : L[i];
            peak = juce::jmax (peak, (float) juce::jmax (std::abs (a), std::abs (b)));
            sum2 += (a * a + b * b) * 0.5;
            const double m = (a + b) * 0.5, s = (a - b) * 0.5;
            mid2 += m * m; side2 += s * s;
            lr += a * b; l2 += a * a; r2 += b * b;
        }
        p.samplePeakDb = juce::Decibels::gainToDecibels ((float) peak, -120.0f);
        p.rmsDb = juce::Decibels::gainToDecibels ((float) std::sqrt (sum2 / n), -120.0f);
        p.crestDb = p.samplePeakDb - p.rmsDb;
        p.correlation = (l2 > 0 && r2 > 0) ? lr / std::sqrt (l2 * r2) : 1.0;
        p.sideDb = 10.0 * std::log10 ((side2 + 1e-12) / (mid2 + 1e-12));

        // band energies, from one FFT pass over the whole thing
        {
            const int fftOrder = 11, fftSize = 1 << fftOrder;     // 2048
            juce::dsp::FFT fft (fftOrder);
            std::vector<float> buf ((size_t) fftSize * 2, 0.0f), win ((size_t) fftSize);
            for (int i = 0; i < fftSize; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * i / (fftSize - 1));
            std::array<double, 6> acc {}; double total = 0;
            const double binHz = sr / fftSize;
            const double edges[7] = { 0, 60, 250, 1000, 4000, 10000, sr * 0.5 };
            for (int start = 0; start + fftSize <= n; start += fftSize)
            {
                std::fill (buf.begin(), buf.end(), 0.0f);
                for (int i = 0; i < fftSize; ++i) buf[(size_t) i] = (float) (((double) L[start + i] + (stereo ? R[start + i] : L[start + i])) * 0.5) * win[(size_t) i];
                fft.performFrequencyOnlyForwardTransform (buf.data(), true);
                for (int b = 1; b <= fftSize / 2; ++b)
                {
                    const double hz = b * binHz, e = (double) buf[(size_t) b] * buf[(size_t) b];
                    total += e;
                    for (int k = 0; k < 6; ++k) if (hz >= edges[k] && hz < edges[k + 1]) { acc[(size_t) k] += e; break; }
                }
            }
            for (int k = 0; k < 6; ++k) p.bands[k] = 10.0 * std::log10 ((acc[(size_t) k] + 1e-15) / (total + 1e-15));
        }

        // what the low end loses when it is summed to mono - the one stereo fault that reaches a club or a phone
        if (stereo)
        {
            juce::IIRFilter lpL, lpM;
            lpL.setCoefficients (juce::IIRCoefficients::makeLowPass (sr, 120.0));
            lpM.setCoefficients (juce::IIRCoefficients::makeLowPass (sr, 120.0));
            double sumStereo = 0, sumMono = 0;
            for (int i = 0; i < n; ++i)
            {
                const float a = lpL.processSingleSampleRaw (0.5f * (L[i] + R[i]));     // the mono sum, low passed
                const float b = lpM.processSingleSampleRaw (L[i]);                      // one side's own low end
                sumMono += (double) a * a; sumStereo += (double) b * b;
            }
            p.monoLowLossDb = 10.0 * std::log10 ((sumMono + 1e-15) / (sumStereo + 1e-15));
        }

        // macro dynamics: how far the loudest three seconds sit above the quietest, over the whole song
        {
            const int win = (int) (sr * 3.0);
            std::vector<double> blocks;
            for (int start = 0; start + win <= n; start += win / 2)
            {
                double s2 = 0;
                for (int i = start; i < start + win; ++i) { const double a = L[i], b = stereo ? R[i] : L[i]; s2 += (a * a + b * b) * 0.5; }
                const double db = 10.0 * std::log10 (s2 / win + 1e-15);
                if (db > -70.0) blocks.push_back (db);
            }
            if (blocks.size() >= 3)
            {
                std::sort (blocks.begin(), blocks.end());
                p.shortTermSpreadDb = blocks[(size_t) (blocks.size() * 9 / 10)] - blocks[(size_t) (blocks.size() / 10)];
            }
        }
        return p;
    }

    /** The two pictures side by side, in words, with the trade named and nothing called "better". */
    inline juce::String describe (const Picture& before, const Picture& after,
                                  const juce::String& beforeName = "before", const juce::String& afterName = "after")
    {
        if (! before.ok || ! after.ok) return "One of the two could not be measured.";
        juce::String s;
        auto d = [] (double x, int dp = 1) { return (x >= 0 ? "+" : "") + juce::String (x, dp); };

        s << "What mastering did, measured: \"" << beforeName << "\" against \"" << afterName << "\".\n\n";

        const double dLufs = after.lufs - before.lufs;
        s << "LOUDNESS   " << juce::String (before.lufs, 1) << " -> " << juce::String (after.lufs, 1) << " LUFS ("
          << d (dLufs) << " LU)\n"
          << "           true peak " << juce::String (before.truePeakDb, 1) << " -> " << juce::String (after.truePeakDb, 1) << " dBTP\n";
        if (after.truePeakDb > -1.0)
            s << "           ! above -1 dBTP. A lossy encoder (Spotify, YouTube, AAC) can push this over and distort. "
                 "Most services turn it down anyway, so the loudness is not buying what it costs.\n";

        const double dCrest = after.crestDb - before.crestDb, dLra = after.lra - before.lra;
        s << "DYNAMICS   crest " << juce::String (before.crestDb, 1) << " -> " << juce::String (after.crestDb, 1) << " dB ("
          << d (dCrest) << "), loudness range " << juce::String (before.lra, 1) << " -> " << juce::String (after.lra, 1) << " LU ("
          << d (dLra) << ")\n"
          << "           the song's loud and quiet parts are now " << juce::String (after.shortTermSpreadDb, 1)
          << " dB apart (was " << juce::String (before.shortTermSpreadDb, 1) << ")\n";
        if (dCrest < -4.0)
            s << "           ! the transients took most of this. " << juce::String (-dCrest, 1)
              << " dB of crest is a lot to give up - check the snare and the kick still hit.\n";

        s << "TONE       ";
        juce::StringArray moved;
        for (int k = 0; k < 6; ++k)
        {
            const double dk = after.bands[k] - before.bands[k];
            if (std::abs (dk) >= 0.7) moved.add (juce::String (bandName (k)) + " " + d (dk) + " dB");
        }
        s << (moved.isEmpty() ? juce::String ("no band moved by as much as 0.7 dB - the balance is the same") : moved.joinIntoString (", ")) << "\n";

        s << "STEREO     correlation " << juce::String (before.correlation, 2) << " -> " << juce::String (after.correlation, 2)
          << ", side against mid " << juce::String (before.sideDb, 1) << " -> " << juce::String (after.sideDb, 1) << " dB\n";
        if (after.correlation < 0.2)
            s << "           ! correlation under 0.2. This will thin out badly on a phone or a club system.\n";
        if (after.monoLowLossDb < -3.0)
            s << "           ! the low end loses " << juce::String (-after.monoLowLossDb, 1)
              << " dB when it is summed to mono. Put the bottom back in the middle.\n";

        s << "\nWhat this does NOT say is whether it is better. Louder always sounds better for ten seconds, which is "
             "why the trade above matters more than the number: play both at the SAME loudness before you decide.\n";
        return s;
    }
}
