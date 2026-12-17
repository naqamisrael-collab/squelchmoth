#pragma once
// Squelchmoth 1.15 "Beat Intelligence" - L1: the Reference Listener's DSP core (te-free, tested by tests/reference_test.cpp).
//
// Hears a finished instrumental the way a producer does, from the stereo mix alone:
//   tempo + beat grid (onset envelope -> tempogram -> dynamic-programming beat tracker), downbeats and bar grid,
//   swing, a 16-step drum grid per bar (kick / snare-clap / hat bands, hat rolls), key (chroma vs key profiles),
//   chords per half bar (templates incl. 7ths / sus, bass-weighted) as Roman numerals, sections (bar self-similarity +
//   novelty, repeated parts get the same letter, named Intro / Hook / Verse / Bridge / Outro by energy and repetition),
//   the sub / 808 line (pitch, glides, octave jumps), the element count per section, and the mix profile (spectral
//   balance per band, per-band stereo width, sidechain pump depth).
// Everything is measured; nothing of the recording is stored or copied (super prompt 1.15 section 2).

#include <JuceHeader.h>
#include <vector>
#include <array>
#include <cmath>
#include <algorithm>
#include <numeric>
#include <map>

namespace SqRef
{
    constexpr double analysisRate = 22050.0;
    constexpr int fftOrder = 11, fftSize = 1 << fftOrder, hop = 256;   // 93 ms window, 11.6 ms hop
    constexpr double onsetLag = 0.024;   // a flux peak lands this long before the attack's frame centre (measured on test hits)

    static const char* noteNames[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };

    //==========================================================================
    struct DrumBar { std::array<float, 16> kick {}, snare {}, hat {}; int hatRolls = 0;      // 0..1 hit strength per step
                     std::array<float, 16> kickLate {};               // 2.43: how far after its line a kick was played, in steps (0: on it)
                     std::vector<std::array<float, 2>> hatExtra;      // 2.39: hats BETWEEN the steps - a roll's thirty-seconds and triplets - as { place in the bar in steps (2.5, 6.667 ...), strength }
                     int rollBeats = 0; };                             // which of the bar's four beats held a roll (bit per beat)
    struct Chord   { double startSec = 0; int root = -1; juce::String quality, name, roman; float confidence = 0; };
    struct Section { int startBar = 0, bars = 0; char letter = 'A'; juce::String name; float energyDb = -100; int elements = 0; juce::StringArray elementList; };
    struct SubNote { double startSec = 0, lengthSec = 0; float midi = 0; bool glide = false; };

    struct Result
    {
        bool ok = false; juce::String error;
        double seconds = 0, sampleRate = 0;
        double bpm = 0, bpmConfidence = 0; juce::Array<double> bpmCandidates;
        std::vector<double> beats;          // seconds
        int downbeatPhase = 0;              // beat index of the first downbeat
        std::vector<double> bars;           // bar start times (seconds)
        double swing = 0.5;                 // 0.5 = straight 16ths, 0.66 = triplet swing (off-16th position in the 8th)
        int keyRoot = 0; bool minor = false; float keyConfidence = 0; juce::String keyName;
        std::vector<Chord> chords;
        std::vector<DrumBar> drums;
        std::vector<Section> sections;
        std::vector<SubNote> sub;
        int subGlides = 0, subOctaveJumps = 0; float subPresence = 0;   // sub share of total energy
        // mix profile
        std::array<float, 6> bandDb {};     // sub 20-60, low 60-250, low-mid 250-2k, presence 2-6k, air 6-11k (rel. to total), + total dB
        std::array<float, 3> widthBands {}; // side/mid energy ratio: < 150 Hz, 150 Hz - 2 kHz, > 2 kHz
        float pumpDb = 0;                   // gain swing at the beat period in the 300 Hz - 3 kHz band (sidechain feel)
        float hatDensity = 0;               // hat hits per beat (average)
        double swingEighth = 0.5;           // the same as swing, for the eighth after each beat: a song read at twice its tempo swings there (2.40)
        double hitLead = 0;                 // seconds from a grid line to where the hits on it start (negative: the hits come first); added to everything written (2.40)
        int swingPairs = 0;                 // how many on-beat / off-beat hat pairs the swing was measured from (2.40)
        float hatsBetween = 0;              // share of the gaps BETWEEN sixteenth steps that hold a hat-like hit (see transcribeDrums)
    };

    //==========================================================================
    namespace detail
    {
        inline std::vector<float> resample (const float* in, int n, double fromRate, double toRate)
        {
            if (std::abs (fromRate - toRate) < 1.0) return std::vector<float> (in, in + n);
            // anti-alias low-pass (simple windowed-sinc FIR) then linear interpolation
            const double ratio = fromRate / toRate;
            std::vector<float> filtered (in, in + n);
            if (ratio > 1.0)
            {
                const int taps = 63; const double fc = 0.45 / ratio; std::vector<float> h (taps); double sum = 0;
                for (int i = 0; i < taps; ++i) { const double x = i - (taps - 1) / 2.0; const double w = 0.42 - 0.5 * std::cos (2 * juce::MathConstants<double>::pi * i / (taps - 1)) + 0.08 * std::cos (4 * juce::MathConstants<double>::pi * i / (taps - 1));
                    h[(size_t) i] = (float) ((x == 0 ? 2 * fc : std::sin (2 * juce::MathConstants<double>::pi * fc * x) / (juce::MathConstants<double>::pi * x)) * w); sum += h[(size_t) i]; }
                for (auto& v : h) v = (float) (v / sum);
                for (int i = 0; i < n; ++i) { double acc = 0; for (int k = 0; k < taps; ++k) { const int j = i - k + taps / 2; if (j >= 0 && j < n) acc += h[(size_t) k] * in[j]; } filtered[(size_t) i] = (float) acc; }
            }
            const int outN = (int) std::floor ((n - 1) / ratio);
            std::vector<float> out ((size_t) juce::jmax (0, outN));
            for (int i = 0; i < outN; ++i) { const double p = i * ratio; const int a = (int) p; const double f = p - a; out[(size_t) i] = (float) (filtered[(size_t) a] * (1 - f) + filtered[(size_t) juce::jmin (n - 1, a + 1)] * f); }
            return out;
        }
        inline float percentile (std::vector<float> v, float q)
        {
            if (v.empty()) return 0;
            const size_t k = (size_t) std::min<double> ((double) v.size() - 1, std::floor (juce::jlimit (0.0f, 1.0f, q) * (double) (v.size() - 1)));
            std::nth_element (v.begin(), v.begin() + (long) k, v.end()); return v[k];
        }
        inline double hzToMidi (double hz) { return 69.0 + 12.0 * std::log2 (hz / 440.0); }
    }

    //==========================================================================
    /** Frame features computed once from the STFT (the spectra themselves are not kept). */
    struct Frames
    {
        int count = 0; double frameRate = analysisRate / hop;
        std::vector<float> flux, fluxKick, fluxSnare, fluxHat;          // onset strengths
        std::vector<float> eKick, eSnare, eHat, eSub, eMid, eAll;         // band energies (linear)
        std::vector<std::array<float, 12>> chroma, bassChroma;
        std::vector<float> hatFast; double hatFastRate = 0;   // fine-grained high-band onset curve (2.9 ms) for rolls
        std::vector<float> eK, eB, eS, eH, eC;                 // fine band energies (2.9 ms blocks): kick 35-120, body 150-400, snare 1-5k, hat 6k+, clap 2.7-7.4k
        std::vector<float> eLo;                                // 35-130 Hz by a 23 ms FFT at the fine hop - see computeFrames
        std::vector<float> loBreak;                            // how far 43-129 Hz departed from simply carrying on - see computeFrames
        std::vector<float> eMidF, ePresF;                      // 250-1000 Hz and 2.7-7.4 kHz from the same FFT, for the kick under an 808
        std::vector<float> tonalness;                                     // chroma peakiness (melodic content)
        std::vector<float> flatPres;                                      // spectral flatness of 2.7-7.4 kHz: noise near 0.5, a chord near 0
        std::vector<float> sustainMid;                                    // slowly varying mid energy (pads)
    };

    inline Frames computeFrames (const std::vector<float>& mono)
    {
        Frames f;
        juce::dsp::FFT fft (fftOrder);
        std::vector<float> window ((size_t) fftSize), buf ((size_t) fftSize * 2), prevMag ((size_t) fftSize / 2 + 1, 0.0f);
        for (int i = 0; i < fftSize; ++i) window[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2 * juce::MathConstants<double>::pi * i / (fftSize - 1)));
        const int n = (int) mono.size();
        f.count = juce::jmax (0, (n - fftSize) / hop + 1);
        auto resize = [&] (auto& v) { v.resize ((size_t) f.count); };
        resize (f.flux); resize (f.fluxKick); resize (f.fluxSnare); resize (f.fluxHat);
        resize (f.eKick); resize (f.eSnare); resize (f.eHat); resize (f.eSub); resize (f.eMid); resize (f.eAll);
        resize (f.chroma); resize (f.bassChroma); resize (f.tonalness); resize (f.sustainMid); resize (f.flatPres);
        const double binHz = analysisRate / fftSize;
        auto bin = [&] (double hz) { return juce::jlimit (1, fftSize / 2, (int) std::round (hz / binHz)); };
        const int kLo = bin (35), kHi = bin (130), sLo = bin (180), sHi = bin (4500), hLo = bin (6500), hHi = bin (10500), subHi = bin (100), mLo = bin (300), mHi = bin (3000);
        const int sfLo = bin (1200), sfHi = bin (6000);   // snare onset band (above most melodic fundamentals)
        const int fpLo = bin (2700), fpHi = bin (7400);   // the presence band, for its flatness
        // pitch-class map for chroma bins (80 Hz - 4 kHz melodic, 35-200 Hz bass)
        std::vector<int> pc ((size_t) fftSize / 2 + 1, -1);
        for (int b = 1; b <= fftSize / 2; ++b) { const double hz = b * binHz; if (hz >= 35 && hz <= 4200) pc[(size_t) b] = ((int) std::lround (detail::hzToMidi (hz)) % 12 + 12) % 12; }
        float sustain = 0;
        for (int fr = 0; fr < f.count; ++fr)
        {
            std::fill (buf.begin(), buf.end(), 0.0f);
            for (int i = 0; i < fftSize; ++i) buf[(size_t) i] = mono[(size_t) (fr * hop + i)] * window[(size_t) i];
            fft.performFrequencyOnlyForwardTransform (buf.data(), true);
            float fl = 0, fk = 0, fs = 0, fh = 0, ek = 0, es = 0, eh = 0, esub = 0, emid = 0, eall = 0;
            int sPos = 0, hPos = 0;
            double fpLog = 0, fpSum = 0; int fpN = 0;   // flatness of the presence band: geometric over arithmetic mean
            std::array<float, 12> ch {}, bch {};
            for (int b = 1; b <= fftSize / 2; ++b)
            {
                const float m = buf[(size_t) b], e = m * m;
                const float lm = std::log1p (100.0f * m), lp = std::log1p (100.0f * prevMag[(size_t) b]);
                const float d = juce::jmax (0.0f, lm - lp);
                fl += d; eall += e;
                if (b >= fpLo && b <= fpHi) { fpLog += std::log ((double) e + 1e-14); fpSum += e; ++fpN; }
                if (b >= kLo && b <= kHi) { fk += d; ek += e; }
                if (b >= sLo && b <= sHi) es += e;
                if (b >= sfLo && b <= sfHi) { fs += d; if (d > 0.15f) ++sPos; }
                if (b >= hLo && b <= hHi) { fh += d; eh += e; if (d > 0.15f) ++hPos; }
                if (b <= subHi) esub += e;
                if (b >= mLo && b <= mHi) emid += e;
                if (const int p = pc[(size_t) b]; p >= 0)
                {
                    const double hz = b * binHz;
                    if (hz >= 80) ch[(size_t) p] += m;
                    if (hz >= 70 && hz <= 260) bch[(size_t) p] += m;   // below ~70 Hz the bins are wider than a semitone: the sub tracker covers that
                }
                prevMag[(size_t) b] = m;
            }
            const float sFrac = (float) sPos / (float) (sfHi - sfLo + 1), hFrac = (float) hPos / (float) (hHi - hLo + 1);
            fs *= sFrac * sFrac * 4.0f; fh *= juce::jmin (1.0f, hFrac * 2.0f);   // broadband (percussive) onsets only
            f.flux[(size_t) fr] = fl; f.fluxKick[(size_t) fr] = fk; f.fluxSnare[(size_t) fr] = fs; f.fluxHat[(size_t) fr] = fh;
            f.eKick[(size_t) fr] = ek; f.eSnare[(size_t) fr] = es; f.eHat[(size_t) fr] = eh; f.eSub[(size_t) fr] = esub; f.eMid[(size_t) fr] = emid; f.eAll[(size_t) fr] = eall;
            float cs = 0, cmax = 0; for (auto v : ch) { cs += v; cmax = juce::jmax (cmax, v); }
            f.tonalness[(size_t) fr] = cs > 1e-9f ? cmax / cs * 12.0f / 12.0f : 0.0f;
            f.chroma[(size_t) fr] = ch; f.bassChroma[(size_t) fr] = bch;
            f.flatPres[(size_t) fr] = fpN > 0 && fpSum > 0 ? (float) (std::exp (fpLog / fpN) / (fpSum / fpN)) : 0.0f;
            sustain = 0.97f * sustain + 0.03f * emid; f.sustainMid[(size_t) fr] = sustain;
        }
        return f;
    }

    //==========================================================================
    /** Tempo from the onset envelope's autocorrelation, weighted towards 75-160 BPM (where hip-hop / R&B / pop live), with
        half / double candidates reported. The comb asks whether two beats, the bar and the half-beat agree with a
        candidate, which is what separates a syncopated kick from the metre it is syncopated against: a sparse beat
        whose kick clusters sit three sixteenths apart has no simple period of its own, and uniform sixteenth hats
        support every multiple of a sixteenth, so the beat period alone cannot decide. The bar can. */
    inline void estimateTempo (const std::vector<float>& onset, double frameRate, Result& r)
    {
        const int n = (int) onset.size();
        if (n < 64) return;
        // normalise: subtract local mean
        std::vector<float> o ((size_t) n);
        const float mean = std::accumulate (onset.begin(), onset.end(), 0.0f) / (float) n;
        for (int i = 0; i < n; ++i) o[(size_t) i] = juce::jmax (0.0f, onset[(size_t) i] - mean);
        const int minLag = (int) std::floor (frameRate * 60.0 / 200.0), maxLag = (int) std::ceil (frameRate * 60.0 / 55.0);
        // Out to FOUR times the slowest lag, and down from lag 1, because the comb below asks about two beats, the
        // bar, and the half-lag. Those questions were being answered with silence: ac only ran from minLag to maxLag,
        // so acAt(2*lag), acAt(4*lag) and acAt(lag/2) read zero outside that window and the comb that is supposed to
        // make this estimate metre-aware was scoring the beat period alone.
        const int acMax = juce::jmin (n - 1, 4 * maxLag + 2);
        std::vector<double> ac ((size_t) acMax + 2, 0.0);
        for (int lag = 1; lag <= acMax && lag < n; ++lag) { double s = 0; for (int i = lag; i < n; ++i) s += (double) o[(size_t) i] * o[(size_t) (i - lag)]; ac[(size_t) lag] = s / (n - lag); }
        // comb-enhanced score: a tempo whose 2x and 4x lags also agree scores higher (meter-aware), with a perceptual prior
        auto acAt = [&] (double lag) { const int a = (int) lag; if (a < 1 || a + 1 >= (int) ac.size()) return 0.0; const double fr = lag - a; return ac[(size_t) a] * (1 - fr) + ac[(size_t) a + 1] * fr; };
        double best = 0, bestLag = 0;
        std::vector<std::pair<double, double>> scored;
        for (double lag = minLag; lag <= maxLag; lag += 0.25)
        {
            const double bpm = 60.0 * frameRate / lag;
            // The perceptual prior. It was centred at 110 BPM with a width of 0.9 of an OCTAVE, which is so broad
            // that it barely discriminates: between 73 and 146 BPM it favoured 146 by a factor of 1.12, nowhere
            // near enough to overcome an autocorrelation that likes the slower reading. Two of the five real
            // renders were therefore read at exactly half their tempo (73.0 for 146, 75.5 for 151) - allowed by a
            // tempo check that accepts a half or double reading, but ruinous downstream, because at half the tempo
            // a beat spans two musical beats and the bar line can then only move in two-beat steps: an error of
            // one beat, or one and a half, CANNOT BE EXPRESSED at all, whatever the downbeat vote decides. Centred
            // at 120 with a width of 0.6 of an octave, all five read their own tempo and every reference check
            // still passes, the sparse-151 case of 2.0.1 included.
            const double prior = std::exp (-0.5 * std::pow (std::log2 (bpm / 120.0) / 0.6, 2.0));
            // the bar now weighs as much as the beat: it is what tells a syncopated kick from the metre it sits in
            const double s = (acAt (lag) + 0.5 * acAt (2 * lag) + 1.0 * acAt (4 * lag) + 0.3 * acAt (lag / 2)) * prior;
            scored.push_back ({ s, bpm });
            if (s > best) { best = s; bestLag = lag; }
        }
        if (bestLag <= 0) return;
        r.bpm = 60.0 * frameRate / bestLag;
        double total = 0; for (auto& s : scored) total += s.first;
        r.bpmConfidence = total > 0 ? best / (total / (double) scored.size()) / 10.0 : 0;
        r.bpmCandidates = { r.bpm, r.bpm * 2, r.bpm / 2 };
    }

    /** Beat tracking by dynamic programming (penalising deviation from the tempo period), then refine BPM from the beats. */
    inline void trackBeats (const std::vector<float>& onset, double frameRate, Result& r)
    {
        const int n = (int) onset.size();
        if (r.bpm <= 0 || n < 16) return;
        const double period = 60.0 * frameRate / r.bpm;
        std::vector<double> score ((size_t) n), o ((size_t) n);
        double mx = 1e-9; for (int i = 0; i < n; ++i) { o[(size_t) i] = onset[(size_t) i]; mx = std::max (mx, o[(size_t) i]); }
        for (auto& v : o) v /= mx;
        std::vector<int> back ((size_t) n, -1);
        const double tightness = 100.0;
        for (int i = 0; i < n; ++i)
        {
            double bestPrev = 0; int bp = -1;
            const int lo = i - (int) std::round (2.0 * period), hi = i - (int) std::round (0.5 * period);
            for (int j = juce::jmax (0, lo); j <= hi && j < i; ++j)
            {
                const double dev = std::log ((i - j) / period);
                const double s = score[(size_t) j] - tightness * dev * dev;
                if (bp < 0 || s > bestPrev) { bestPrev = s; bp = j; }
            }
            score[(size_t) i] = o[(size_t) i] + (bp >= 0 ? bestPrev : 0);
            back[(size_t) i] = bp;
        }
        // end at the best score within the last period
        int end = n - 1; double bs = -1e300;
        for (int i = juce::jmax (0, n - (int) period - 1); i < n; ++i) if (score[(size_t) i] > bs) { bs = score[(size_t) i]; end = i; }
        std::vector<int> idx; for (int i = end; i >= 0; i = back[(size_t) i]) { idx.push_back (i); if (back[(size_t) i] < 0) break; }
        std::reverse (idx.begin(), idx.end());
        r.beats.clear();
        for (auto i : idx) r.beats.push_back ((i * hop + fftSize / 2) / analysisRate + onsetLag + 0.007);   // +7 ms: the measured median beat offset on the test songs
        // refined tempo: median inter-beat interval
        if (r.beats.size() > 8)
        {
            std::vector<double> ibi; for (size_t i = 1; i < r.beats.size(); ++i) ibi.push_back (r.beats[i] - r.beats[i - 1]);
            std::nth_element (ibi.begin(), ibi.begin() + (long) ibi.size() / 2, ibi.end());
            const double med = ibi[ibi.size() / 2];
            // least-squares slope over the beats for sub-frame precision
            const double nb = (double) r.beats.size(); double sx = 0, sy = 0, sxx = 0, sxy = 0;
            for (size_t i = 0; i < r.beats.size(); ++i) { sx += (double) i; sy += r.beats[i]; sxx += (double) i * i; sxy += (double) i * r.beats[i]; }
            const double slope = (nb * sxy - sx * sy) / (nb * sxx - sx * sx);
            r.bpm = std::abs (slope - med) < 0.05 * med ? 60.0 / slope : 60.0 / med;
            // the tracker's first few beats settle late (it has no past to lean on): pull any beat that sits off the
            // grid its neighbours agree on back onto it, from the 5th beat backwards
            const double per = 60.0 / r.bpm;
            for (size_t i = juce::jmin ((size_t) 4, r.beats.size() - 3) + 1; i-- > 0;)
                if (std::abs (r.beats[i] - (r.beats[i + 1] - per)) > 0.02 && std::abs (r.beats[i + 1] - (r.beats[i + 2] - per)) < 0.02) r.beats[i] = r.beats[i + 1] - per;
            while (! r.beats.empty() && r.beats.front() < 0) r.beats.erase (r.beats.begin());
        }
    }

    /** Downbeat: the beat phase (mod 4) with the strongest kick + low-end onsets and the most chord changes. */
    inline void findDownbeats (const Frames& f, Result& r)
    {
        if (r.beats.size() < 8) return;
        auto frameOf = [&] (double t) { return juce::jlimit (0, f.count - 1, (int) std::lround ((t - onsetLag) * analysisRate / hop - (double) fftSize / (2 * hop))); };

        // --- is the grid half a beat out? -------------------------------------------------------------------
        // On a mix whose offbeats are busier than its beats - sixteenth hats, an offbeat shaker, offbeat chord
        // stabs - the tracker can lock onto the "and", and then EVERY row the Listener reports is rotated, which
        // reads as a snare in the wrong place rather than as a timing fault. Neither percussion band can settle it:
        // a syncopated kick puts most of its hits on the half beats (measured: the kick band preferred the wrong
        // grid 1022.71 to 817.83), and sixteenth hats saturate the snare band. Two things do know where the beat
        // is, and neither is a drum: the harmony changes on the beat, and the 808 is struck on it.
        if (r.bpm > 0)
        {
            const double per = 60.0 / r.bpm;
            auto evidence = [&] (double t)
            {
                const int fr = frameOf (t), pr = frameOf (t - per);
                double cd = 0; for (int p = 0; p < 12; ++p) cd += std::abs (f.chroma[(size_t) fr][(size_t) p] - f.chroma[(size_t) pr][(size_t) p]);
                // the sub's own attack: its level here against the quietest moment just before it
                double here = 0, floorE = 1e30;
                for (int d = 0; d <= 2; ++d) { const int i = juce::jlimit (0, f.count - 1, fr + d); here = std::max (here, (double) f.eSub[(size_t) i]); }
                for (int d = -4; d <= -1; ++d) { const int i = juce::jlimit (0, f.count - 1, fr + d); floorE = std::min (floorE, (double) f.eSub[(size_t) i]); }
                const double rise = juce::jlimit (0.0, 24.0, 10.0 * std::log10 ((here + 1e-12) / (floorE + 1e-12)));
                return cd + 0.5 * rise;
            };
            // Measured against the true grid on five real renders: the chroma-and-808 evidence above prefers the
            // true beat on only 2 of 5, and on the two records whose grid comes out half a beat wrong it actively
            // prefers the off-beat (0.80 and, with the bass chroma, 0.81). A LEVEL rise in 2.7-7.4 kHz - the same
            // band that finds the backbeat - prefers the true beat on 5 of 5 with a worst margin of 2.17, and by
            // 5.53 and 2.34 on exactly the two that were wrong. The band is right for both questions because the
            // snare and the clap are what land on the beat; the low band is not, because a syncopated kick lives
            // on the half beats (measured: it prefers the off-beat on 4 of 5).
            const double fineRate = f.hatFastRate > 0 ? f.hatFastRate : analysisRate / 64.0;
            auto presRise = [&] (double t) -> double
            {
                if (f.eC.empty()) return 0.0;
                const int n = (int) f.eC.size();
                const int a0 = juce::jlimit (0, n - 1, (int) (t * fineRate)), a1 = juce::jlimit (0, n - 1, (int) ((t + 0.040) * fineRate));
                const int b0 = juce::jlimit (0, n - 1, (int) ((t - 0.030) * fineRate));
                double pk = 0, fl = 1e30;
                for (int i = a0; i <= a1; ++i) pk = std::max (pk, (double) f.eC[(size_t) i]);
                for (int i = b0; i < a0; ++i) fl = std::min (fl, (double) f.eC[(size_t) i]);
                if (fl > 1e29) fl = pk;
                return juce::jlimit (0.0, 30.0, 10.0 * std::log10 ((pk + 1e-20) / (fl + 1e-20)));
            };
            const bool havePres = ! f.eC.empty();
            double onGrid = 0, offGrid = 0;
            for (auto t : r.beats)
            {
                onGrid  += havePres ? presRise (t)           : evidence (t);
                offGrid += havePres ? presRise (t + per / 2) : evidence (t + per / 2);
            }
            if (std::getenv ("SQ_GRID_DEBUG") != nullptr)
                std::printf ("     [grid] bpm %.2f  onGrid %.2f  offGrid %.2f  ratio %.3f  %s\n",
                             r.bpm, onGrid, offGrid, onGrid > 0 ? offGrid / onGrid : 0.0,
                             offGrid > 1.2 * onGrid ? "SHIFTING half a beat" : "keeping the grid");
            if (offGrid > 1.2 * onGrid)                       // a clear preference, not a coin toss
                for (auto& t : r.beats) t += per / 2;
        }
        // --- which of the four beats starts the bar ---------------------------------------------------------
        // This used to ask the kick band's FLUX plus the chroma change, and measured against the true grid that
        // is a near-tie: phonk-drift's winner led by 0.9 per cent, a coin toss, and the records with thin margins
        // were the records whose bar line came out wrong. Scored on its own, chroma change picks the true
        // downbeat on 1 of 5 - the harmony is where the BEAT is, not where the BAR is, and those are different
        // questions (the half-beat check above answers the first one, from a different band again). A LEVEL rise
        // in the low band picks the true downbeat on 5 of 5: the kick or the 808 is struck on the one, and what
        // finds it is how far the band climbs, not how much the spectrum churns. 158 of 180 band-and-window
        // settings pick all five, so this is a plateau: 25-50 Hz up to 110-260 Hz, 20-60 ms after the beat
        // against 30-80 ms before it.
        auto lowRise = [&] (double t)
        {
            const int i0 = frameOf (t), i1 = frameOf (t + 0.040), p0 = frameOf (t - 0.030);
            double here = 0, flo = 1e30;
            for (int i = i0; i <= i1; ++i) here = std::max (here, (double) f.eKick[(size_t) i]);
            for (int i = p0; i < i0; ++i) flo = std::min (flo, (double) f.eKick[(size_t) i]);
            if (flo > 1e29) flo = here;
            return juce::jlimit (0.0, 30.0, 10.0 * std::log10 ((here + 1e-20) / (flo + 1e-20)));
        };
        std::array<double, 4> sc {};
        for (size_t b = 0; b < r.beats.size(); ++b) sc[b % 4] += lowRise (r.beats[b]);
        int best = 0; for (int p = 1; p < 4; ++p) if (sc[(size_t) p] > sc[(size_t) best]) best = p;
        if (std::getenv ("SQ_GRID_DEBUG") != nullptr)
            std::printf ("     [grid] beat-phase scores %.2f %.2f %.2f %.2f -> phase %d\n",
                         sc[0], sc[1], sc[2], sc[3], best);
        r.downbeatPhase = best;
        r.bars.clear();
        for (size_t b = (size_t) best; b < r.beats.size(); b += 4) r.bars.push_back (r.beats[b]);
        // a pickup before the first full bar: extrapolate back
        if (! r.bars.empty() && r.bars.front() > 60.0 / r.bpm * 4 * 0.75) r.bars.insert (r.bars.begin(), r.bars.front() - 240.0 / r.bpm);
        // ...and the last bar. Bar lines are the downbeats that were tracked, and everything that works bar by bar
        // goes from one line to the next - so the final bar, which has a start and no line after it, was never
        // read at all: scored against the notes five renders were built from, the last bar's 13 kicks and its
        // hats, snares and 808 were simply absent. Its end is one bar on, if the audio is there to hold nine
        // tenths of it.
        if (r.bars.size() >= 2 && r.bpm > 0)
        {
            const double barLen = r.bars.back() - r.bars[r.bars.size() - 2];
            if (barLen > 0.2 && r.bars.back() + 0.9 * barLen <= r.seconds) r.bars.push_back (r.bars.back() + barLen);
        }
    }

    //==========================================================================
    /** Key by correlating the whole-song chroma (plus bass chroma) with Krumhansl-Kessler profiles, 24 keys. */
    inline void estimateKey (const Frames& f, Result& r)
    {
        static const double maj[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
        static const double mnr[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
        std::array<double, 12> c {};
        for (int i = 0; i < f.count; ++i)
        {
            double s = 0; for (auto v : f.chroma[(size_t) i]) s += v;
            double bs = 0; for (auto v : f.bassChroma[(size_t) i]) bs += v;
            if (s <= 1e-9) continue;
            for (int p = 0; p < 12; ++p) c[(size_t) p] += f.chroma[(size_t) i][(size_t) p] / s + (bs > 1e-9 ? 0.5 * f.bassChroma[(size_t) i][(size_t) p] / bs : 0.0);
        }
        auto corr = [] (const std::array<double, 12>& x, const double* prof, int root)
        {
            double mx = 0, my = 0; for (int i = 0; i < 12; ++i) { mx += x[(size_t) i]; my += prof[i]; } mx /= 12; my /= 12;
            double sxy = 0, sxx = 0, syy = 0;
            for (int i = 0; i < 12; ++i) { const double a = x[(size_t) ((i + root) % 12)] - mx, b = prof[i] - my; sxy += a * b; sxx += a * a; syy += b * b; }
            return sxy / std::sqrt (sxx * syy + 1e-12);
        };
        double best = -2, second = -2; int bk = 0; bool bm = false;
        for (int k = 0; k < 12; ++k)
            for (int m = 0; m < 2; ++m)
            {
                const double s = corr (c, m ? mnr : maj, k);
                if (s > best) { second = best; best = s; bk = k; bm = m == 1; } else if (s > second) second = s;
            }
        r.keyRoot = bk; r.minor = bm; r.keyConfidence = (float) juce::jlimit (0.0, 1.0, (best - second) * 5.0 + 0.5 * best);
        r.keyName = juce::String (noteNames[bk]) + (bm ? " minor" : " major");
    }

    /** Roman numeral of a chord in the key (minor keys counted from the minor tonic: i, iv, v, VI, VII, III...). */
    inline juce::String romanFor (int root, const juce::String& q, int keyRoot, bool minorKey)
    {
        static const char* inMajor[12] = { "I", "bII", "II", "bIII", "III", "IV", "#IV", "V", "bVI", "VI", "bVII", "VII" };
        static const char* inMinor[12] = { "I", "bII", "II", "III", "#III", "IV", "#IV", "V", "VI", "#VI", "VII", "#VII" };
        const int deg = (root - keyRoot + 12) % 12;
        juce::String rn = (minorKey ? inMinor : inMajor)[deg];
        const bool minorQ = (q.startsWith ("m") && ! q.startsWith ("maj")) || q == "dim";
        if (minorQ) rn = rn.toLowerCase();
        if (q == "dim") return rn + "o";
        if (q == "m7") return rn + "7";
        if (q == "m") return rn;
        return rn + q;
    }

    /** Relative major / minor share the same notes; the chords decide: the tonic chord (right quality) at the start of the
        song and on 4-bar phrase starts, and how often it comes back, outweigh the profile correlation. */
    inline void refineKeyWithChords (Result& r)
    {
        if (r.chords.empty()) return;
        const int relRoot = r.minor ? (r.keyRoot + 3) % 12 : (r.keyRoot + 9) % 12;
        auto tonicScore = [&] (int root, bool minorKey)
        {
            double s = 0;
            const double barLen = 240.0 / juce::jmax (1.0, r.bpm);
            for (size_t i = 0; i < r.chords.size(); ++i)
            {
                const auto& c = r.chords[i];
                const bool isMinorQ = c.quality.startsWith ("m") && ! c.quality.startsWith ("maj");
                if (c.root != root || isMinorQ != minorKey) continue;
                const double barPos = r.bars.empty() ? 0.0 : (c.startSec - r.bars.front()) / barLen;
                const bool phraseStart = std::abs (barPos / 4.0 - std::round (barPos / 4.0)) < 0.05;
                s += 1.0 + (i == 0 ? 2.0 : 0.0) + (phraseStart ? 1.0 : 0.0);
            }
            return s;
        };
        const double cur = tonicScore (r.keyRoot, r.minor), rel = tonicScore (relRoot, ! r.minor);
        if (rel > cur * 1.15)
        {
            r.keyRoot = relRoot; r.minor = ! r.minor;
            r.keyName = juce::String (noteNames[r.keyRoot]) + (r.minor ? " minor" : " major");
        }
        for (auto& c : r.chords) c.roman = romanFor (c.root, c.quality, r.keyRoot, r.minor);
    }

    /** Chords per half bar: templates (maj, min, dim, sus2, sus4, maj7, m7, 7) on chroma, the bass weighted for the root. */
    inline void estimateChords (const Frames& f, Result& r)
    {
        r.chords.clear();
        if (r.bars.size() < 2) return;
        struct T { const char* q; std::vector<int> iv; };
        static const T templ[] = { { "", { 0, 4, 7 } }, { "m", { 0, 3, 7 } }, { "dim", { 0, 3, 6 } }, { "sus2", { 0, 2, 7 } }, { "sus4", { 0, 5, 7 } },
                                   { "maj7", { 0, 4, 7, 11 } }, { "m7", { 0, 3, 7, 10 } }, { "7", { 0, 4, 7, 10 } } };
        auto frameOf = [&] (double t) { return juce::jlimit (0, f.count - 1, (int) std::lround ((t - onsetLag) * analysisRate / hop - (double) fftSize / (2 * hop))); };
        const double barLen = 240.0 / juce::jmax (1.0, r.bpm);
        struct Seg { std::array<double, 12> c {}, bc {}; bool ok = false; };
        auto gather = [&] (double t0, double t1)
        {
            Seg sg;
            for (int i = frameOf (t0); i < frameOf (t1); ++i) for (int p = 0; p < 12; ++p) { sg.c[(size_t) p] += f.chroma[(size_t) i][(size_t) p]; sg.bc[(size_t) p] += f.bassChroma[(size_t) i][(size_t) p]; }
            double cs = 0, bs = 0; for (int p = 0; p < 12; ++p) { cs += sg.c[(size_t) p]; bs += sg.bc[(size_t) p]; }
            if (cs < 1e-6) return sg;
            for (auto& v : sg.c) v /= cs;
            if (bs > 1e-9) for (auto& v : sg.bc) v /= bs;
            // the tracked sub line: notes weighted by overlap, the one sounding on the segment's start counts
            // double (the bass on the downbeat defines the chord), glide targets count half
            std::array<double, 12> sb {}; double sw = 0;
            for (auto& sn : r.sub)
            {
                const double ov = juce::jmin (t1, sn.startSec + sn.lengthSec) - juce::jmax (t0, sn.startSec);
                if (ov <= 0.02) continue;
                double w = ov * (sn.startSec <= t0 + 0.08 ? 2.0 : 1.0) * (sn.glide ? 0.5 : 1.0);
                sb[(size_t) ((((int) std::lround (sn.midi)) % 12 + 12) % 12)] += w; sw += w;
            }
            if (sw > 0.25 * (t1 - t0))
            {
                for (int p = 0; p < 12; ++p) sg.bc[(size_t) p] = 0.3 * sg.bc[(size_t) p] + 0.7 * sb[(size_t) p] / sw;
            }
            sg.ok = true; return sg;
        };
        auto score = [&] (const Seg& sg, int root, const T& t)
        {
            double in = 0; for (int iv : t.iv) in += sg.c[(size_t) ((root + iv) % 12)];
            const double out = 1.0 - in;
            const juce::String qs (t.q);
            return in / (double) t.iv.size() * 3.0 - out / (12.0 - (double) t.iv.size()) * 3.0 + 1.0 * sg.bc[(size_t) root]
                 - (t.iv.size() > 3 ? 0.05 : 0.0) - (qs.startsWith ("sus") ? 0.08 : 0.0) - (qs == "dim" ? 0.05 : 0.0);
        };
        auto bestOf = [&] (const Seg& sg, int& br, int& bt)
        {
            double best = -1e9; br = 0; bt = 0;
            for (int root = 0; root < 12; ++root)
                for (int ti = 0; ti < (int) (sizeof (templ) / sizeof (templ[0])); ++ti)
                {
                    const double sc = score (sg, root, templ[ti]);
                    if (sc > best) { best = sc; br = root; bt = ti; }
                }
            return best;
        };
        auto push = [&] (double t0, int root, int ti, double conf)
        {
            Chord ch; ch.startSec = t0; ch.root = root; ch.quality = templ[ti].q; ch.confidence = (float) conf;
            ch.name = juce::String (noteNames[root]) + templ[ti].q;
            if (! r.chords.empty() && r.chords.back().name == ch.name) return;   // merge repeats
            r.chords.push_back (ch);
        };
        // one chord per bar unless both halves clearly disagree with it (a real two-chord bar),
        // so a melody note over the second half doesn't turn C into Fsus2
        for (size_t b = 0; b < r.bars.size(); ++b)
        {
            const double t0 = r.bars[b];
            if (t0 + barLen > r.seconds + 0.01) break;
            const Seg whole = gather (t0, t0 + barLen);
            if (! whole.ok) continue;
            int wr, wt; const double ws = bestOf (whole, wr, wt);
            const Seg h1 = gather (t0, t0 + barLen / 2), h2 = gather (t0 + barLen / 2, t0 + barLen);
            bool split = false; int r1 = wr, t1 = wt, r2 = wr, t2 = wt; double s1 = ws, s2 = ws;
            if (h1.ok && h2.ok)
            {
                s1 = bestOf (h1, r1, t1); s2 = bestOf (h2, r2, t2);
                const double m1 = s1 - score (h1, wr, templ[wt]), m2 = s2 - score (h2, wr, templ[wt]);
                const bool rootsDiffer = r1 != r2 && h1.bc[(size_t) r1] > 0.2 && h2.bc[(size_t) r2] > 0.2;   // the bass moves too
                split = rootsDiffer && m1 > 0.35 && m2 > 0.35 && juce::jmax (m1, m2) > 0.5;
            }
            if (split) { push (t0, r1, t1, s1); push (t0 + barLen / 2, r2, t2, s2); }
            else push (t0, wr, wt, ws);
        }
    }

    //==========================================================================
    /** Swing and the drum grid: each bar's 16 steps sampled from the three band onset curves. */
    inline void transcribeDrums (const Frames& f, Result& r)
    {
        r.drums.clear();
        if (r.bars.size() < 2) return;
        auto frameOf = [&] (double t) { return juce::jlimit (0, f.count - 1, (int) std::lround ((t - onsetLag) * analysisRate / hop - (double) fftSize / (2 * hop))); };
        auto peak = [&] (const std::vector<float>& v, double t, double win) { float m = 0; for (int i = frameOf (t - win); i <= frameOf (t + win); ++i) m = juce::jmax (m, v[(size_t) i]); return m; };
        // thresholds from the bands' own distributions (each band's strong onsets)
        std::vector<float> k, s, h;
        for (size_t b = 0; b + 1 < r.bars.size(); ++b)
        {
            const double step = (r.bars[b + 1] - r.bars[b]) / 16.0;
            for (int i = 0; i < 16; ++i) { const double t = r.bars[b] + i * step; k.push_back (peak (f.fluxKick, t, 0.025)); s.push_back (peak (f.fluxSnare, t, 0.025)); h.push_back (peak (f.fluxHat, t, 0.02)); }
        }
        const float kMax = detail::percentile (k, 0.98f) + 1e-6f, sMax = detail::percentile (s, 0.98f) + 1e-6f, hMax = detail::percentile (h, 0.98f) + 1e-6f;
        const float kT = 0.35f * kMax, sT = 0.35f * sMax, hT = 0.25f * hMax;
        float hatFastT = 1e9f;
        if (! f.hatFast.empty()) { std::vector<float> tmp (f.hatFast); hatFastT = 0.3f * detail::percentile (tmp, 0.995f) + 1e-6f; }
        // ---- attacks from the fine band energies: peak in [t - 15 ms, t + 30 ms] (later for swung off-steps) over the
        //      floor in [t - 70 ms, t - 15 ms]. A held 808 under a kick, or a pad under a snare, only raises the floor.
        struct Att { float peak = 0, riseDb = 0, sharpDb = 0, shoulderDb = -99.0f; };
        const double fr = f.hatFastRate > 0 ? f.hatFastRate : analysisRate / 64.0;
        auto attack = [&] (const std::vector<float>& e, double t, double after, double sharpSec) -> Att
        {
            Att a; if (e.empty()) return a;
            const int n = (int) e.size();
            const int p0 = juce::jlimit (0, n - 1, (int) ((t - 0.015) * fr)), p1 = juce::jlimit (0, n - 1, (int) ((t + after) * fr));
            const int b0 = juce::jlimit (0, n - 1, (int) ((t - 0.070) * fr));
            float pk = 0, fl = 1e30f; int ip = p0;
            for (int i = p0; i <= p1; ++i) if (e[(size_t) i] > pk) { pk = e[(size_t) i]; ip = i; }
            for (int i = b0; i < p0; ++i) fl = juce::jmin (fl, e[(size_t) i]);
            if (fl > 1e29f) fl = pk;
            a.peak = pk; a.riseDb = (float) (10.0 * std::log10 ((pk + 1e-12) / (fl + 1e-12)));
            // how fast it got there: a hit jumps, a swell or two notes beating creep up
            const int back = juce::jmax (1, (int) (sharpSec * fr));
            a.sharpDb = (float) (10.0 * std::log10 ((pk + 1e-12) / (e[(size_t) juce::jmax (0, ip - back)] + 1e-12)));
            // shoulder: how much is still there 8-20 ms after the peak. A clap is three bursts over ~20 ms, so it is
            // still near its peak; a hat or a stick click has already fallen away.
            {
                const int s0 = juce::jlimit (0, n - 1, ip + (int) (0.008 * fr)), s1 = juce::jlimit (0, n - 1, ip + (int) (0.020 * fr));
                double sum = 0; int cnt = 0; for (int i = s0; i <= s1; ++i) { sum += e[(size_t) i]; ++cnt; }
                a.shoulderDb = (float) (10.0 * std::log10 (((cnt ? sum / cnt : 0.0) + 1e-15) / (pk + 1e-15)));
            }
            return a;
        };
        // ---- the backbeat measure. Thresholds on the snare band were exhausted on real mixes: measured on the
        //      failing passage, the two real claps were the QUIETEST steps in the 1-5 kHz band (24 dB under the
        //      band's own reference) while an 808 blooming into the band sat 28 dB above them, and no threshold on
        //      rise, sharpness, level or shoulder could tell them apart. So this asks a different question, in a
        //      band chosen by measurement rather than by ear: how much does mean log energy in 2.7-7.4 kHz rise in
        //      the 15 ms after the step over the 8-30 ms before it, less whatever the kick band rose by at the same
        //      moment. The subtraction is what removes the 808 and kick bleed, and it is only meaningful because
        //      both terms are dB of the same quantity.
        auto riseDbOf = [&] (const std::vector<float>& e, double t) -> float
        {
            if (e.empty()) return 0.0f;
            const int n = (int) e.size();
            const int a0 = juce::jlimit (0, n - 1, (int) (t * fr)), a1 = juce::jlimit (0, n - 1, (int) ((t + 0.015) * fr));
            const int b0 = juce::jlimit (0, n - 1, (int) ((t - 0.030) * fr)), b1 = juce::jlimit (0, n - 1, (int) ((t - 0.008) * fr));
            float pk = 0; for (int i = a0; i <= a1; ++i) pk = juce::jmax (pk, e[(size_t) i]);
            double sum = 0; int cnt = 0; for (int i = b0; i <= b1; ++i) { sum += 10.0 * std::log10 ((double) e[(size_t) i] + 1e-20); ++cnt; }
            const double before = cnt ? sum / cnt : -200.0;
            return (float) (10.0 * std::log10 ((double) pk + 1e-20) - before);
        };
        // how hard the low band was STRUCK at t: loBreak's peak around t over its own median for the tenth of a
        // second before, in dB (see computeFrames). -99 when there is not enough before t to say.
        auto struckDb = [&] (double t, float* peakOut = nullptr) -> float
        {
            if (f.loBreak.empty() || t <= 0.15) return -99.0f;
            const int n = (int) f.loBreak.size(), c = (int) std::lround (t * fr);
            float pk = 0; for (int q = juce::jmax (0, c - 2); q <= juce::jmin (n - 1, c + 7); ++q) pk = juce::jmax (pk, f.loBreak[(size_t) q]);
            std::vector<float> was; for (int q = juce::jmax (0, c - 40); q <= juce::jmin (n - 1, c - 5); ++q) was.push_back (f.loBreak[(size_t) q]);
            if (was.size() < 8) return -99.0f;
            std::nth_element (was.begin(), was.begin() + (long) was.size() / 2, was.end());
            if (peakOut != nullptr) *peakOut = pk;
            return 20.0f * std::log10 ((pk + 1e-12f) / (was[was.size() / 2] + 1e-12f));
        };
        // The kick is VETOED, not subtracted. Subtracting its rise scales one quantity by another and leaves the
        // two overlapping: on five real renders the lowest written step ended up 0.4 dB BELOW the highest step
        // that was not written. Asked as a yes-or-no question the same numbers separate cleanly - the low band
        // rises 8.8 dB under the kick click that was being written as a clap, and at most 2.7 dB under any step
        // where a clap really is written.
        // 8 dB sits in the middle of the plateau: 6 through 10 read all five renders exactly with the transcript
        // hit count still exact, 5 lets the veto take two real snares that sit over a kick, and by 12 the kick
        // click comes back as a clap.
        constexpr float kickVetoDb = 8.0f;
        float refC = 1e-12f; { std::vector<float> t2 (f.eC); if (! t2.empty()) refC = juce::jmax (1e-12f, detail::percentile (t2, 0.995f)); }
        auto backbeatDb = [&] (double t)
        {
            const float lo = riseDbOf (f.eLo.empty() ? f.eK : f.eLo, t);
            if (f.eLo.empty()) return riseDbOf (f.eC, t) - juce::jmax (0.0f, lo);
            if (lo < kickVetoDb) return riseDbOf (f.eC, t);
            // ...and a clap that lands ON a kick is still a clap. The veto took every one of them: house, afro-house
            // and speed garage put the clap on the kick's beat, and a third set of unseen renders heard 11 of 34 and
            // 14 of 34. A kick's click and a clap differ where the clap's shape test already looks: 8 to 20 ms
            // after its peak the clap band is still within 3 dB of it, and what is there at 35 ms is noise. Then the
            // rise is the clap's and stands. Across thirty-seven renders: 65 snares for 11 false (at the looser
            // -4.6 dB the shape test uses elsewhere: 73 for 24).
            {
                const Att ac = attack (f.eC, t, 0.030, 0.010);
                if (ac.shoulderDb > -3.0f && ! f.flatPres.empty() && f.flatPres[(size_t) frameOf (t + 0.035)] >= 0.4f) return riseDbOf (f.eC, t);
            }
            // ...but the low band rises under a FAT snare too, with no kick anywhere near: its own body reaches
            // down here. On twelve renders the Listener had not seen, the soft styles lost most of their snares to
            // this veto (cloud-rap 7 of 28 heard, trap-soul 24 of 51). What tells a kick's low end from a snare's
            // is the measure the kick-under-a-snare rule already uses: the strike per low bin over the presence
            // band's level per bin - 37 to 49 dB at a kick, 1 to 18 for a snare's own bottom. Under 28 dB the rise
            // is the snare's, and there is nothing to veto.
            float pk = 0;
            if (struckDb (t, &pk) > -98.0f && ! f.ePresF.empty())
            {
                const int n = (int) f.ePresF.size(), c = (int) std::lround (t * fr);
                const float over = 10.0f * std::log10 ((pk * pk / 3.0f + 1e-20f) / (f.ePresF[(size_t) juce::jlimit (0, n - 1, c + 3)] + 1e-20f));
                // (and only where the clap band was sounding at all beforehand - above 60 dB under its loud moments.
                // Out of digital silence every band "rises" 140 dB, and four bars of that at the head of a file
                // dragged the backbeat's local median past the first real clap.)
                double bef = 0; int nb = 0;
                for (int q = juce::jlimit (0, (int) f.eC.size() - 1, (int) ((t - 0.030) * fr)); q <= juce::jlimit (0, (int) f.eC.size() - 1, (int) ((t - 0.008) * fr)); ++q) { bef += f.eC[(size_t) q]; ++nb; }
                if (over < 28.0f && nb > 0 && bef / nb >= refC * 1e-6f) return riseDbOf (f.eC, t);
            }
            return -99.0f;
        };
        auto refOf = [&] (const std::vector<float>& e) { if (e.empty()) return 1e-9f; std::vector<float> t2 (e); return juce::jmax (1e-12f, detail::percentile (t2, 0.995f)); };
        const float refK = refOf (f.eK), refS = refOf (f.eS), refH = refOf (f.eH);
        auto dbRel = [] (float pk, float ref) { return (float) (10.0 * std::log10 ((pk + 1e-15) / ref)); };
        struct StepFeat { Att k, b, s, h, c; float backDb = -99.0f; };
        std::vector<std::array<StepFeat, 16>> feats;
        std::vector<float> candX; std::vector<char> candHat;
        for (size_t b = 0; b + 1 < r.bars.size(); ++b)
        {
            std::array<StepFeat, 16> row;
            const double step = (r.bars[b + 1] - r.bars[b]) / 16.0;
            for (int i = 0; i < 16; ++i)
            {
                const double t = r.bars[b] + i * step, after = i % 2 == 1 ? juce::jmax (0.03, step * 0.55) : 0.03;
                row[(size_t) i] = { attack (f.eK, t, after, 0.035), attack (f.eB, t, after, 0.015), attack (f.eS, t, after, 0.010), attack (f.eH, t, after, 0.008), attack (f.eC, t, after, 0.010), 0.0f };
                row[(size_t) i].backDb = backbeatDb (t);
                const auto& sf = row[(size_t) i];
                if (sf.s.riseDb >= 6.0f && sf.s.sharpDb >= 4.0f && dbRel (sf.s.peak, refS) > -18.0f) { candX.push_back (std::log (sf.s.peak + 1e-15f)); candHat.push_back (sf.h.riseDb >= 6.0f ? 1 : 0); }
            }
            feats.push_back (row);
        }
        // snare-band hits split by loudness (2-means on log energy). When the quiet group is mostly hats landing on the
        // same step (white-noise hats spill into 1-5 kHz), a quiet hit counts as a snare only with a body (150-400 Hz) attack.
        float splitX = -1e30f; bool quietNeedsBody = false;
        if (candX.size() >= 8)
        {
            float lo = *std::min_element (candX.begin(), candX.end()), hi = *std::max_element (candX.begin(), candX.end());
            for (int it = 0; it < 20; ++it)
            {
                double sl = 0, sh = 0; int nl = 0, nh = 0; const float mid = 0.5f * (lo + hi);
                for (auto x : candX) { if (x < mid) { sl += x; ++nl; } else { sh += x; ++nh; } }
                if (nl == 0 || nh == 0) break;
                lo = (float) (sl / nl); hi = (float) (sh / nh);
            }
            splitX = 0.5f * (lo + hi);
            int nq = 0, nqHat = 0; for (size_t i = 0; i < candX.size(); ++i) if (candX[i] < splitX) { ++nq; nqHat += candHat[i]; }
            quietNeedsBody = hi - lo > 1.6f && nq > 0 && nqHat > 0.7f * nq;
        }
        // the median ACROSS bars of the continuous measure, step by step - not a vote of per-bar decisions, which was
        // measured and refuted (a false hit that survives a majority vote is the mix's own repeating content). The
        // median of the measure is robust to the bars where the backbeat is absent or buried, and 5.5 dB sits on a plateau:
        // every threshold from below 3.5 up to 6.5 reads all five real renders exactly, with the hit count on a
        // transcribed render still exact; 7.0 loses the quietest of them. The threshold was 8 dB when the beat grid
        // itself was still half a beat out on two of the five - correcting the grid moved what the measure reads, so
        // it had to be chosen again afterwards, not carried over.
        constexpr float backT = 5.5f;
        std::array<float, 16> backMed {};
        for (int i = 0; i < 16; ++i)
        {
            std::vector<float> col; col.reserve (feats.size());
            for (auto& rowF : feats) col.push_back (rowF[(size_t) i].backDb);
            backMed[(size_t) i] = col.empty() ? -99.0f : detail::percentile (col, 0.5f);
        }
        // a backbeat occupies two to four of the sixteen steps, so it has to stand out from the row's upper quartile
        // level as well as clear the absolute threshold. Without this, broadband hats on every 8th raise every even
        // step over the threshold and the row stops meaning anything.
        float backFloor = -99.0f;
        { std::vector<float> col (backMed.begin(), backMed.end()); backFloor = detail::percentile (col, 0.75f) + 2.0f; }
        // ...and the same two numbers again, LOCALLY: for each bar, over the four bars either side of it. A song
        // has sections, and one median across every bar asks an intro with no clap and a verse with one to agree.
        // Measured on a 57-second garage render: over the whole file the two written steps read 4.1 and 4.3 dB,
        // under the threshold, while the downbeat's kick - present in every section - read 7.7 and took the row;
        // over the 20 seconds of verse alone the same two steps read 12.7 and 11.3. Nine bars is the window
        // because sections come in eights and sixteens: at a section's first bar, five of the nine are already
        // inside it, so the median changes over exactly at the boundary.
        constexpr int backSpan = 4;
        const int nBarsF = (int) feats.size();
        std::vector<std::array<float, 16>> backMedB ((size_t) nBarsF);
        std::vector<float> backFloorB ((size_t) nBarsF, -99.0f);
        for (int b = 0; b < nBarsF; ++b)
        {
            const int lo = juce::jmax (0, b - backSpan), hi = juce::jmin (nBarsF - 1, b + backSpan);
            for (int i = 0; i < 16; ++i)
            {
                std::vector<float> col; col.reserve ((size_t) (hi - lo + 1));
                for (int k = lo; k <= hi; ++k) col.push_back (feats[(size_t) k][(size_t) i].backDb);
                backMedB[(size_t) b][(size_t) i] = col.empty() ? -99.0f : detail::percentile (col, 0.5f);
            }
            std::vector<float> rowv (backMedB[(size_t) b].begin(), backMedB[(size_t) b].end());
            backFloorB[(size_t) b] = detail::percentile (rowv, 0.75f) + 2.0f;
        }
        if (std::getenv ("SQ_GRID_DEBUG") != nullptr)
        {
            std::printf ("     [back] median per step:");
            for (int i = 0; i < 16; ++i) std::printf (" %.1f", backMed[(size_t) i]);
            std::printf ("   threshold %.1f  floor %.1f\n", backT, backFloor);
        }
        auto vel = [&] (float pk, float ref) { return juce::jlimit (0.1f, 1.0f, 1.0f + dbRel (pk, ref) / 24.0f); };
        struct HatCand { float level, vel; bool could, soft; float tail; float rise = 0, sharp = 0, flat = 1; };
        std::vector<HatCand> hatCand;                           // per step, bar after bar: for "a hat between two hats" below
        std::set<size_t> struckKick;                           // steps the strike alone makes a kick: not for the knock pass to undo
        std::vector<float> rollVel;                             // per step, bar after bar: the velocity a roll hit would get, or 0
        struct KnockOnly { size_t bar; int step; float knock; };
        std::vector<float> knocks; std::vector<KnockOnly> knockOnly;
        std::vector<float> lateOdd, lateEven, onLine;            // 2.43: where late kicks and kicks on the line peak, in steps after the line
        // where the low band's strike peaks around t, in seconds after t
        auto strikePeakAt = [&] (double t) -> double
        {
            if (f.loBreak.empty()) return 0.0;
            const int n = (int) f.loBreak.size(), c = (int) std::lround (t * fr); int at = c; float pk = -1.0f;
            for (int q = juce::jmax (0, c - 2); q <= juce::jmin (n - 1, c + 7); ++q) if (f.loBreak[(size_t) q] > pk) { pk = f.loBreak[(size_t) q]; at = q; }
            return at / fr - t;
        };
        std::vector<std::array<float, 16>> kickKnock;   // how hard each kick's knock was, for the echo pass below
        // swing: where does the off-16th land inside each 8th? (search 0.5..0.75 of the 8th)
        double swingSum = 0, swingW = 0; int offEvents = 0, offSlots = 0;
        int hatHits = 0, beatsCounted = 0;
        for (size_t b = 0; b + 1 < r.bars.size(); ++b)
        {
            DrumBar db;
            const double step = (r.bars[b + 1] - r.bars[b]) / 16.0;
            for (int i = 0; i < 16; ++i)
            {
                const auto& sf = feats[b][(size_t) i];
                bool kickHit = sf.k.riseDb >= 6.0f && sf.k.sharpDb >= 4.0f && dbRel (sf.k.peak, refK) > -22.0f;
                // ---- the kick under an 808 ---------------------------------------------------------------------
                // The test above asks the low band to rise, and under a sustained 808 it cannot: the band is already
                // full when the kick lands. Measured on a phonk render whose kick is written four on the floor, 35-70 Hz
                // rises 0.6 dB at a kick and the transcript came back EMPTY bar after bar. What an 808 does not cover
                // is the knock: 250-1000 Hz rises about 7 dB under a kick, against 1.5 under a hat or a cowbell. A
                // boomy snare rises there too, so the second half of the test is what the event is made of - a kick's
                // knock exceeds its presence-band rise (+2.6 to +6.7 dB across five real renders) and a snare's does the
                // reverse (-6.5 to -9). Scored against the rows those renders actually play: 170 of 180 kicks found, no
                // snare taken for a kick, 3.8 per cent false elsewhere.
                if (! f.eMidF.empty())
                {
                    // the grid is good to about a hundredth of a bar, which at these tempos is up to 30 ms - twice the
                    // window the rise is read in - so the knock is looked for a little either side of the step
                    float lo = 0, mid = -99.0f, pres = 0;
                    for (double dt : { -0.012, 0.0 })
                    {
                        const double tk = r.bars[b] + i * step + dt;
                        // a rise needs a "before". At the first instant of a file there is none - the window is clamped
                        // onto the event itself - and anything that starts the file read as a knock out of silence: one
                        // false kick at 0.000 s, which made the count come out right for the wrong reason.
                        if (tk < 0.035) continue;
                        const float m2 = riseDbOf (f.eMidF, tk), p2 = riseDbOf (f.ePresF, tk);
                        if (m2 >= 4.0f && m2 - p2 >= -2.0f && m2 > mid) { mid = m2; pres = p2; }
                    }
                    // Only the knock is asked. A plain rise in the low band was tried alongside it and wrote a kick on
                    // every bass note - 98 kicks where 48 were played - which is the very confusion the older test above
                    // was built to avoid, so the low band is left to that test.
                    juce::ignoreUnused (lo);
                    if (std::getenv ("SQ_KICK_DEBUG") != nullptr && (kickHit || (mid >= 4.0f && mid - pres >= -2.0f)))
                        std::printf ("[kk]\t%.4f\t%d\t%.2f\t%.2f\t%.2f\t%.2f\n", r.bars[b] + i * step, (int) kickHit, mid, pres,
                                     riseDbOf (f.eMidF, r.bars[b] + i * step), riseDbOf (f.eLo, r.bars[b] + i * step));
                    if (mid >= 4.0f && mid - pres >= -2.0f)
                    {
                        knocks.push_back (mid);
                        if (! kickHit) knockOnly.push_back ({ b, i, mid });        // judged again below, against the song's own kicks
                        kickHit = true;
                    }
                    if (kickKnock.size() <= b) kickKnock.resize (b + 1, std::array<float, 16> {});
                    kickKnock[b][(size_t) i] = mid > -50.0f ? mid : riseDbOf (f.eMidF, r.bars[b] + i * step);
                }
                // The hat test used to demand a SHARP attack as well: 4 dB inside 8 ms. Scored against the notes
                // actually played, that is what lost the hats - at trap-detroit's written sixteenths the band rises a
                // median 11.2 dB (2.0 at empty steps) but sharpens only 2.9, so one hat in three was heard; pluggnb,
                // one in two. In a dense mix a hat arrives on top of the last one's tail and the chords, and does not
                // jump. Without that clause 90 per cent of hat steps are heard instead of 64, at about the precision
                // it had (82.5 against 84 per cent). The flatness floor keeps the purest chord attacks out and costs
                // no hat: 0.03 is below every record's weakest tenth of true hats.
                const bool hatNoise = f.flatPres.empty() || f.flatPres[(size_t) frameOf (r.bars[b] + i * step + 0.035)] >= 0.03f;
                // Two more things a hat is not, both found by scoring against the notes actually played.
                // A chord: bright enough to rise 6 dB in the hat band, but 14 dB below the song's hats where a real
                // hat is 7 below at its quietest. The old floor of -32 dB let 47 of them through on one render; -19
                // costs no true hat on any of five, and -18 to -20 is flat.
                // A tail: the rise is measured over the band's lowest moment in the 55 ms before, and a ringing open
                // hat or a clap's tail is noise - it dips and recovers 6 dB all by itself, one step after the hit, 93
                // times on one render. What a tail cannot do is get louder: the 30 ms after the step against the
                // 35 ms before reads -1.4 dB (falling) there and +11 at a true hat. The line is -2 dB, because a soft
                // hat landing on the last one's tail - which is what dense sixteenths are - reads barely level: at
                // -1 the tails go from 93 to 40 but 25 real hats go with them on a trap render; at -2 it is 93 to 61
                // for 7; at -3 nothing is gained.
                bool hatFalling = false;
                if (! f.eH.empty())
                {
                    const int n = (int) f.eH.size(); float best = -99.0f;
                    for (double dt : { -0.012, -0.006, 0.0, 0.006, 0.012 })     // the grid's slack either side
                    {
                        const double t0 = r.bars[b] + i * step + dt;
                        const int a0 = (int) (t0 * fr), a1 = (int) ((t0 + 0.030) * fr), b0 = (int) ((t0 - 0.041) * fr), b1 = (int) ((t0 - 0.006) * fr);
                        if (b0 < 0 || a1 >= n) continue;
                        double sa = 0, sb = 0; for (int q = a0; q <= a1; ++q) sa += f.eH[(size_t) q]; for (int q = b0; q <= b1; ++q) sb += f.eH[(size_t) q];
                        best = juce::jmax (best, (float) (10.0 * std::log10 ((sa / (a1 - a0 + 1) + 1e-20) / (sb / (b1 - b0 + 1) + 1e-20))));
                    }
                    hatFalling = best > -98.0f && best < -2.0f;
                }
                // (-19 was right for five renders and cost 62 quiet hats on a sixth; on fifteen, -22 adds 61 true for 18 false and
                // anything lower adds only false ones.)
                const bool hatHit = sf.h.riseDb >= 6.0f && dbRel (sf.h.peak, refH) > -22.0f && hatNoise && ! hatFalling;
                hatCand.push_back ({ dbRel (sf.h.peak, refH), vel (sf.h.peak, refH), sf.h.riseDb >= 2.0f && dbRel (sf.h.peak, refH) > -22.0f && hatNoise && ! hatFalling,
                                     dbRel (sf.h.peak, refH) > -22.0f && hatNoise && ! hatFalling, dbRel (sf.h.peak, refH) + sf.h.shoulderDb,
                                     sf.h.riseDb, sf.h.sharpDb, f.flatPres.empty() ? 1.0f : f.flatPres[(size_t) frameOf (r.bars[b] + i * step + 0.035)] });
                if (std::getenv ("SQ_HAT_DEBUG") != nullptr)       // t, hit, rise over floor, level, sharp, shoulder, flatness, falling, kick
                    std::printf ("[hh]\t%.4f\t%d\t%.2f\t%.2f\t%.2f\t%.2f\t%.3f\t%d\t%d\t%d\n", r.bars[b] + i * step, (int) hatHit, sf.h.riseDb, dbRel (sf.h.peak, refH), sf.h.sharpDb, sf.h.shoulderDb,
                                 f.flatPres.empty() ? 0.0f : f.flatPres[(size_t) frameOf (r.bars[b] + i * step + 0.035)], (int) hatFalling, (int) kickHit, i);
                // A snare JUMPS, and the sharpness test finds it. A CLAP does not: it is three bursts spread over
                // about 20 ms, so inside the 10 ms sharpness window it climbs rather than jumps, and a muffled one
                // was being thrown out even when it was the loudest thing in the band - measured, the two claps in
                // a busy mix scored +0.94 and +0.41 dB against the band's own reference and were rejected for
                // sharpness of 1.99 and 2.96 against a threshold of 4, leaving that mix with no backbeat at all.
                // So there is a second way in, and it is the clap's own shape: loud in the band, a big rise, and
                // still near its peak 8-20 ms later. A hat or a stick click has fallen away by then (a hat decaying
                // at 120/s is 7 dB down), which is why widening the sharpness window instead let hats in.
                const bool jumps = sf.s.sharpDb >= 4.0f;
                const bool claps = dbRel (sf.s.peak, refS) > -6.0f && sf.s.riseDb >= 20.0f && sf.s.shoulderDb > -4.0f;
                bool snareHit = sf.s.riseDb >= 6.0f && (jumps || claps) && dbRel (sf.s.peak, refS) > -18.0f;
                // when the quiet group is mostly hats spilling into 1-5 kHz, the quiet hits are not snares (bar by bar this
                // matters: a hat whose own attack was missed, or a pad's beating, would otherwise be written as a snare)
                if (snareHit && quietNeedsBody && std::log (sf.s.peak + 1e-15f) < splitX) snareHit = false;
                // where the backbeat lands is decided by the measure above; the snare-band tests still decide how
                // loud it was and still admit a one-off fill hit on a step the backbeat does not occupy.
                if (! f.eC.empty())
                {
                    // WHAT it is: the clap's shape in its own band - still near its peak 8-20 ms later. A hat has
                    // fallen away by then, which is why the band on its own let broadband hats into the row.
                    // ...and the snare band must have moved at all in THIS bar. Without that last clause the clap
                    // route fired through the bars where the snare is not playing - an intro or a break - writing
                    // 36 hits where 32 were played, all of them on the right steps. The row was right and the
                    // transcript was wrong, which only the hit count catches.
                    // ...and the bar has to have a snare-band event at all. The level test the snare route uses is
                    // -18 dB against the band's own reference, which is exactly what hid the phonk clap at -23.8;
                    // -30 dB still admits it and still excludes a bar where the snare is simply not playing. Without
                    // this the clap route fired through the intro and the break of a render, writing 36 hits where
                    // 32 were played, every one on the right step - the row was right and the transcript was wrong,
                    // which only a hit count catches, never a row.
                    // ...and the bar has to be one of the bars that carry this step: within 8 dB of what the step
                    // reads across the whole passage. Measured: on a render whose first eight bars have no snare,
                    // one of them still gave a clap-shaped transient at the backbeat step, and the clap route wrote
                    // a 33rd hit where 32 were played - the row was right and the transcript was wrong, which only a
                    // hit count catches. 4 dB was too tight (it dropped the clap in 6 of 20 bars of a busy mix).
                    const bool carried = sf.backDb >= juce::jmax (backT, backMedB[b][(size_t) i] - 8.0f);
                    const bool clapShape = carried && sf.c.shoulderDb > -4.6f
                                        && sf.s.riseDb >= 6.0f && dbRel (sf.s.peak, refS) > -30.0f;
                    // WHERE the backbeat is: the per-step median of the measure across the whole passage.
                    const bool onBack = backMedB[b][(size_t) i] >= backT && backMedB[b][(size_t) i] >= backFloorB[b];
                    // On a backbeat step, a bar where the snare band agrees counts even if the clap measure is up
                    // to 6 dB softer than the threshold, and the clap shape on its own is enough. Off a backbeat step a
                    // fill hit has to satisfy BOTH, or every bar collects strays. Letting the 6 dB allowance apply to
                    // the clap route as well wrote 36 snares where 32 were played.
                    snareHit = onBack ? ((snareHit && sf.backDb >= backT - 6.0f) || clapShape)
                                      : (snareHit && clapShape);
                }
                // A snare or a clap is NOISE, and a chord is not. In an intro only the hats play, yet the bar line
                // was being written as a snare in bar after bar, because that is where a sustained chord changes:
                // a bright attack that is still there 20 ms later, which is all the clap's shape test asks. What it
                // is made of settles it. Spectral flatness of 2.7-7.4 kHz, taken 35 ms after the step, reads 0.01 to
                // 0.04 for those chord attacks and 0.31 to 0.53 for every written snare and clap across five real
                // renders - no overlap even event by event, and it costs nothing, because it falls out of the
                // analysis frames that are already there.
                // 0.15 was chosen on five renders. On ten the Listener had never seen, built from other records, 37 per
                // cent of the snares it wrote were false - a kick's click with a hat, or a hat alone - and those read
                // 0.2 where every true snare and clap on all fifteen reads 0.3 to 0.6. At 0.25 no true snare of 486
                // is lost and 94 of 207 false ones go.
                if (snareHit && ! f.flatPres.empty() && f.flatPres[(size_t) frameOf (r.bars[b] + i * step + 0.035)] < 0.25f) snareHit = false;
                // ...and a snare is as loud as the song's snares. True hits sit within a decibel or two of the band's
                // reference on every one of the fifteen; the false ones left are 3 to 10 dB under it. Below -4 dB a
                // hit is not written here (a roll's quieter hits have their own way in, below): 9 true snares of
                // 486 for 90 more false ones.
                if (snareHit && dbRel (sf.s.peak, refS) < -4.0f) snareHit = false;
                // ...and what is left of the false ones is a kick with a hard click: the low band struck (9 dB), the
                // clap band barely answering (under 12 dB) and nothing left of it 8 to 20 ms on (shoulder under -7 dB;
                // a clap over a kick holds -6 or better). No true snare on fifteen renders has all three; 12 false do.
                if (snareHit && sf.c.shoulderDb < -7.0f && sf.backDb < 12.0f && struckDb (r.bars[b] + i * step) >= 9.0f) snareHit = false;
                // ...and a kick with a hat on it, on a step where this stretch of the song has no backbeat. Scored on
                // thirty-seven renders, 120 of the 147 false snares sat on a played kick. They jump in the snare band
                // exactly as a snare over a kick does (sharp 17 dB against 17.5) - what differs is the step: the clap
                // measure's local median there reads 9.4 where a true snare over a kick reads 15.5 and 10 at its
                // weakest twentieth. So: low band struck 9 dB, snare band sharp 12 dB, and the step's local median
                // under 9 dB - 1 true snare of 1698 written, 37 false. Sharp 12 to 14 and struck 7 to 12 are the same;
                // the median is the live number (10: 8 true for 51).
                if (snareHit && ! f.eC.empty() && sf.s.sharpDb > 12.0f && backMedB[b][(size_t) i] < 9.0f && struckDb (r.bars[b] + i * step) >= 9.0f) snareHit = false;
                // 2.47: a kick's click written as a snare. Of 193 false snares on sixty-five renders, 127 sat on a kick's
                // step and 86 on the downbeat, where no backbeat is. A snare is noise (flatness 0.37 to 0.55 for nine in
                // ten true ones on a kick's step); a kick's click in the snare band is mostly tone, or it is noise that
                // arrives all at once. On a step where a kick was heard: flatness under 0.28, or under 0.40 with a jump
                // of 10 dB inside 10 ms, is the kick. 66 false snares gone for no true one of 500; at a jump of 8 dB,
                // 67 for 3, and with the second flatness line at 0.45, 71 for 20 (one phonk record's snares).
                if (snareHit && kickHit && ! f.flatPres.empty())
                {
                    const float fl = f.flatPres[(size_t) frameOf (r.bars[b] + i * step + 0.035)];
                    if (fl < 0.28f || (fl < 0.40f && sf.s.sharpDb >= 10.0f)) snareHit = false;
                }
                if (std::getenv ("SQ_SNARE_DEBUG") != nullptr)      // every step: t, snare, rise, sharp, level, shoulder, clap measure, its local median and floor, clap shoulder, flatness, struck, kick, step
                    std::printf ("[sn]\t%.4f\t%d\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.3f\t%.2f\t%d\t%d\n", r.bars[b] + i * step, (int) snareHit, sf.s.riseDb, sf.s.sharpDb, dbRel (sf.s.peak, refS), sf.s.shoulderDb,
                                 sf.backDb, f.eC.empty() ? 0.0f : backMedB[b][(size_t) i], f.eC.empty() ? 0.0f : backFloorB[b], sf.c.shoulderDb,
                                 f.flatPres.empty() ? 0.0f : f.flatPres[(size_t) frameOf (r.bars[b] + i * step + 0.035)], struckDb (r.bars[b] + i * step), (int) kickHit, i);
                // what a hit in a ROLL looks like, for the pass after the bars: see "a snare roll" below
                rollVel.push_back (! f.eC.empty() && ! f.flatPres.empty() && sf.s.riseDb >= 6.0f && dbRel (sf.s.peak, refS) >= -9.0f && sf.backDb >= 4.0f
                                   && f.flatPres[(size_t) frameOf (r.bars[b] + i * step + 0.035)] >= 0.25f ? juce::jmax (0.05f, vel (sf.s.peak, refS)) : 0.0f);
                // ---- the kick under a snare ----------------------------------------------------------------------
                // Both kick tests fail here: the low band is full of 808 and the knock is buried in the snare, which
                // is why a record with kick and clap together on 2 and 4 kept barely half its kicks. What is left is
                // whether the low band was STRUCK - loBreak, read as its peak around the step over its own median for
                // the tenth of a second before. Against the notes five renders were built from: 90 per cent of the
                // kicks under a snare at 8 dB, and 2 of 217 snares that have no kick under them. In this engine, on its
                // own grid, the weakest such kick reads 10.7 dB and the strongest lone snare 7.0: the line is at 9. A level rise in the same band managed 66 to 88 per cent at 10 to 14 per cent false. Only
                // asked where a snare was heard - anywhere else the tests above already see the kick, and an 808
                // note that starts on its own would be written as one.
                // ---- a kick strikes something ------------------------------------------------------------------
                // Half the false kicks left had neither of the two things a kick does. Scored against the notes five
                // renders were built from, a true kick strikes the low band 10 to 26 dB (loBreak) and a false one 1.4
                // to 3.5; the true kicks that read as unstruck (a second kick a sixteenth after another, inside the
                // first one's window) all knock 6 dB or more. So a hit with under 2.5 dB of strike AND under 5.5 dB
                // of knock goes: 27 false kicks, no true one, and none either at 3 and 6. And the low band has to
                // be there at all: a "kick" 36 to 47 dB under the song's kicks is an intro's chord - no true kick
                // is below -9, so the floor the first test always had (-22) now holds for every route at -18.
                {
                    const double tk = r.bars[b] + i * step;
                    const float st = struckDb (tk), lvl = dbRel (sf.k.peak, refK);
                    const float kn = f.eMidF.empty() ? 99.0f : juce::jmax (riseDbOf (f.eMidF, tk), riseDbOf (f.eMidF, tk - 0.012));
                    // 2.41: the strike line moved from 2.5 to 5 dB. On twenty-seven renders the false kicks left were mostly a
                    // sustained 808 with a hat on it, or the step after a kick: loud down there (so the level test passes),
                    // struck 1 to 9 dB, knocking 0 to 6. At 4 dB: 26 false gone for 3 true kicks of 1974; at 5: 39 for 4;
                    // at 6 (and a knock under 6): 49 for 12. A trade, taken at 5.
                    if (kickHit && ((st > -98.0f && st < 5.0f && kn < 5.5f) || lvl < -18.0f)) kickHit = false;
                    // Then ten renders the Listener had never been tuned on, from ten other records. Kick recall
                    // fell to 88 per cent and precision to 88, and the strike was the measurement that held: the
                    // kicks MISSED there are struck 16 to 21 dB (the low band does not "rise" over a bass that is
                    // already playing, and a house or afrobeats kick has little knock of its own), and the false
                    // ones - a hat or a shaker, whose knock reads 17 to 23 dB in those mixes - are struck 3 to 9
                    // with the low band 6 to 10 dB under the song's kicks. So, both ways: a hit that is barely
                    // struck (under 6 dB) and quiet down there (5 dB under) is not a kick, and a step that is
                    // struck 9 dB with the low band within 8 dB of the song's kicks is one, whatever the other
                    // tests said. Step by step on all fifteen: the five 455 found +33 false to 456 +29; the ten
                    // 703 +94 to 772 +54. Under a snare the question is asked below instead, with its guard.
                    if (kickHit && st > -98.0f && st < 6.0f && lvl < -5.0f) kickHit = false;
                    // 2.41: a fat snare written as a kick as well. On a slow r&b render 19 of its 20 false kicks sat on a
                    // snare: its body knocks 6 to 12 dB and strikes the low band 6 to 11, which is enough for the tests
                    // above, but the low band there is 9.5 to 18 dB under the song's kicks. A real kick under a snare is
                    // struck 12 dB or more and is within 8 dB of the song's kicks. So on a snare's step: struck under
                    // 12 and more than 8.5 dB down is the snare. Anywhere from (11.5, -9) to (13, -8) is the same: 25
                    // false kicks gone on twenty-seven renders for 1 true.
                    if (kickHit && snareHit && st > -98.0f && st < 12.0f && lvl < -8.5f) kickHit = false;
                    // 2.42: a chord landing with a hat. Two records carried 63 of the 100 false kicks on twelve unseen renders, and
                    // listed against the notes none had a kick near: a chord stab (knock 15 to 28 dB, so every knock test passes)
                    // or a low chord note (struck 12 dB or more, so the strike test passes). What neither does is move the kick
                    // band: its rise there reads 0 to 0.5 dB, where a kick's reads 1.3 dB at the least and 4 to 23 as a rule.
                    //   - barely struck (under 6 dB) and no rise at all (under 0.5 dB): not a kick, whatever the knock;
                    //   - the low band more than 9 dB under the song's kicks and risen under 2 dB: not a kick, whatever the strike.
                    // On thirty-nine renders together: 202 false kicks to 118 for 2 true kicks of 2942. The second rule alone
                    // loses none; the first, at a rise under 1 dB instead of 0.5, takes 5 more false and 3 more true.
                    if (kickHit && st > -98.0f && st < 6.0f && sf.k.riseDb < 0.5f) kickHit = false;
                    if (kickHit && lvl < -9.0f && sf.k.riseDb < 2.0f) kickHit = false;
                    // 2.44: a snare over a held bass note. Fourteen renders the Listener had never seen: 31 of their 69 false
                    // kicks were one record's backbeat. The bass is sounding, so the kick band is LOUD there (3 to 7 dB under
                    // the song's kicks - the rule above wants 8.5) and the snare's body strikes it 6 to 8 dB; but the band
                    // does not rise: 0.2 to 0.5 dB. On a snare's step, risen under 1 dB and struck under 10 is the snare.
                    // Fourteen unseen: 36 false gone, no true kick; fifty-one seen: 11 for 1. (At 12 dB of strike the seen
                    // ones lose 7 true kicks to one phonk record; under 0.5 dB of rise, 31 and 7 false for none.)
                    if (kickHit && snareHit && st > -98.0f && st < 10.0f && sf.k.riseDb < 1.0f) kickHit = false;
                    const bool strike = ! snareHit && st >= 9.0f && lvl >= -8.0f;
                    if (strike) { kickHit = true; struckKick.insert (b * 16 + (size_t) i); }
                }
                bool underSnare = false;
                if (snareHit && ! kickHit)
                {
                    float pk = 0; const float brk = struckDb (r.bars[b] + i * step, &pk);
                    if (brk > -98.0f)
                    {
                        // ...and the strike has to be a kick's, not the snare's own bottom end. A snare is noise, and noise
                        // reaches down here too: on a beat with a clean bass under it (nothing to predict but a sine, so any
                        // noise at all is a "break" of 7 to 24 dB) every backbeat was written as a kick as well. A kick
                        // puts far more into the bottom than a snare has anywhere: the strike, per bin, over the presence
                        // band's level per bin reads 37 to 49 dB at a kick under a snare and 1 to 18 for that noise.
                        const int n = (int) f.loBreak.size(), c = (int) std::lround ((r.bars[b] + i * step) * fr);
                        const float over = 10.0f * std::log10 ((pk * pk / 3.0f + 1e-20f) / (f.ePresF[(size_t) juce::jlimit (0, n - 1, c + 3)] + 1e-20f));
                        if (std::getenv ("SQ_KICK_DEBUG") != nullptr) std::printf ("[ks]\t%.4f\t%.2f\t%.2f\n", r.bars[b] + i * step, brk, over);
                        if (brk >= 9.0f && over >= 28.0f) kickHit = underSnare = true;
                        // 2.47: ...or the strike is simply too hard to be a snare's. One afrobeats render lost the same
                        // kick in eleven bars: under its snare the low band is struck 18 to 24 dB and sits 4 to 6 dB under
                        // the song's kicks, but the snare is bright, so the ratio above reads 22 to 27. No snare without a
                        // kick strikes the low band 14 dB with the band that loud: 16 kicks on sixty-five renders for
                        // none false, anywhere from 14 to 18 dB (at 12: 20 for 2). And the kick band has to RISE 3 dB as
                        // well: a snare with a 200 Hz body of its own strikes that hard too, and a test beat built with
                        // one got a kick under every backbeat until this was asked (its band rises 0 to 2.9 dB there, a
                        // kick's 3.7 at the middle). With it: 12 kicks for none false, eleven of them that one record.
                        else if (brk >= 14.0f && dbRel (sf.k.peak, refK) >= -8.0f && sf.k.riseDb >= 3.0f) kickHit = underSnare = true;
                    }
                }
                // ---- a kick played late (2.43) ------------------------------------------------------------------
                // Every test above looks AT the step's line, give or take 20 ms. A swung sixteenth is played 30 to 60 ms
                // after it, and where the hats are eighths nothing had said the song swings: on three slow soul renders
                // the kick written on the "a" of the beat was missed every time (35 kicks), reading 1 to 4 dB of strike
                // at the line and 17 to 25 dB a fifth to a third of a step later. So where nothing was heard at the
                // line, the strike is looked for between an eighth and 0.36 of a step after it: 12 dB there, with the
                // low band within 8 dB of the song's kicks, is a kick, and how late it peaked is kept with it. Against
                // the notes of fifty-one renders: 33 kicks for 4 false on the off-sixteenths, anywhere from 12 to 18 dB;
                // on the other steps 3 for none at 6 dB under. And a slow song read at twice its tempo has its swung
                // sixteenth half a step after this grid's eighth, so there the search runs to 0.62 of a step and the
                // level is read where the strike was: one such render went from 59 of its 70 kicks to 68, none false.
                bool lateKick = false;
                if (! kickHit && ! snareHit && step >= 0.05)
                {
                    const double t0 = r.bars[b] + i * step; float lst = -99.0f; double ld = 0;
                    const double reach = i % 4 == 2 ? 0.62 : 0.36;      // (the "and" of a beat reaches further: see below)
                    for (double d = juce::jmax (0.015, 0.12 * step); d <= reach * step; d += 0.005)
                    { const float s2 = struckDb (t0 + d); if (s2 > lst) { lst = s2; ld = d; } }
                    const float lvlLate = dbRel (juce::jmax (sf.k.peak, attack (f.eK, t0 + ld, 0.03, 0.035).peak), refK);
                    if (lst >= 12.0f && lvlLate >= (i % 2 == 1 ? -8.0f : -6.0f))
                    {
                        kickHit = lateKick = true; struckKick.insert (b * 16 + (size_t) i);
                        db.kickLate[(size_t) i] = (float) ((ld + strikePeakAt (t0 + ld)) / step);      // against the line for now; against the song's on-line kicks below
                        (i % 2 == 1 ? lateOdd : lateEven).push_back (db.kickLate[(size_t) i]);
                    }
                }
                else if (kickHit && ! snareHit && step >= 0.05 && struckDb (r.bars[b] + i * step) >= 9.0f)
                    onLine.push_back ((float) (strikePeakAt (r.bars[b] + i * step) / step));
                if (std::getenv ("SQ_KICK_DEBUG") != nullptr)       // every step: t, kick, snare, low rise, sharp, level, knock, struck
                {
                    float lst = -99.0f, lkn = 0, lpres = 0; double ld = 0; const double t0 = r.bars[b] + i * step;
                    for (double d = juce::jmax (0.015, 0.12 * step); d <= 0.36 * step; d += 0.005)
                    { const float s2 = struckDb (t0 + d); if (s2 > lst) { lst = s2; ld = d; } }
                    if (! f.eMidF.empty()) { lkn = juce::jmax (riseDbOf (f.eMidF, t0 + ld), riseDbOf (f.eMidF, t0 + ld - 0.012)); lpres = juce::jmax (riseDbOf (f.ePresF, t0 + ld), riseDbOf (f.ePresF, t0 + ld - 0.012)); }
                    std::printf ("[ka]\t%.4f\t%d\t%d\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%d\t%.2f\t%.4f\t%.2f\t%.2f\t%.2f\n", r.bars[b] + i * step, (int) kickHit, (int) snareHit, sf.k.riseDb, sf.k.sharpDb, dbRel (sf.k.peak, refK),
                                 f.eMidF.empty() ? 0.0f : juce::jmax (riseDbOf (f.eMidF, r.bars[b] + i * step), riseDbOf (f.eMidF, r.bars[b] + i * step - 0.012)), struckDb (r.bars[b] + i * step), i,
                                 lst, ld / step, lkn, lpres, riseDbOf (f.eLo.empty() ? f.eK : f.eLo, t0 + ld));
                }
                if ((underSnare || lateKick) && kickKnock.size() > b) kickKnock[b][(size_t) i] = -1000.0f;   // not for the echo pass: its knock is the snare's (or was read at the line, where a late kick is not)
                db.kick[(size_t) i] = kickHit ? vel (sf.k.peak, refK) : 0.0f;
                db.snare[(size_t) i] = snareHit ? vel (sf.s.peak, refS) : 0.0f;
                db.hat[(size_t) i] = hatHit ? vel (sf.h.peak, refH) : 0.0f;
                if (i % 2 == 1)
                {
                    ++offSlots;
                    const double e0 = r.bars[b] + (i - 1) * step;
                    double bestT = 0.5; float bv = 0;
                    for (double fr = 0.45; fr <= 0.78; fr += 0.01) { const float v = peak (f.fluxHat, e0 + fr * 2 * step, 0.006); if (v > bv) { bv = v; bestT = fr; } }
                    if (bv > hT) { swingSum += bestT * bv; swingW += bv; ++offEvents; }
                }
            }
            // hat rolls: hat onsets faster than 16ths inside a beat, counted on the fine curve (the 93 ms
            // frames smear 1/32 hits together)
            for (int beat = 0; beat < 4; ++beat)
            {
                int onsets = 0;
                const double bt0 = r.bars[b] + beat * 4 * step - onsetLag * 0.5, bt1 = bt0 + 4 * step;
                if (! f.hatFast.empty())
                {
                    const int i0 = juce::jmax (1, (int) (bt0 * f.hatFastRate)), i1 = juce::jmin ((int) f.hatFast.size() - 1, (int) (bt1 * f.hatFastRate));
                    const int gap = juce::jmax (1, (int) (0.022 * f.hatFastRate));   // 22 ms: faster than any played roll
                    int lastHit = -100000;
                    for (int i = i0; i < i1; ++i)
                    {
                        const float v = f.hatFast[(size_t) i];
                        if (v < hatFastT || i - lastHit < gap) continue;
                        bool isMax = true;
                        for (int j = juce::jmax (0, i - gap / 2); j <= juce::jmin ((int) f.hatFast.size() - 1, i + gap / 2); ++j) if (f.hatFast[(size_t) j] > v) { isMax = false; break; }
                        if (isMax) { ++onsets; lastHit = i; }
                    }
                }
                if (onsets >= 6) { ++db.hatRolls; db.rollBeats |= 1 << beat; }
                hatHits += onsets; ++beatsCounted;
            }
            if (std::getenv ("SQ_GRID_DEBUG") != nullptr)
            {
                char rowS[17] = {}; for (int i = 0; i < 16; ++i) rowS[i] = db.snare[(size_t) i] > 0 ? 'x' : '.';
                char rowK[17] = {}; for (int i = 0; i < 16; ++i) rowK[i] = db.kick[(size_t) i] > 0 ? 'x' : '.';
                std::printf ("     [kick %2d] %s   lowRise:", (int) b, rowK);
                for (int i = 0; i < 16; ++i) std::printf (" %.0f", riseDbOf (f.eLo.empty() ? f.eK : f.eLo, r.bars[b] + i * step));
                std::printf ("\n");
                std::printf ("     [bar %2d] snare %s   step0: back %.1f lowRise %.1f median %.1f floor %.1f\n", (int) b, rowS,
                             feats[b][0].backDb, riseDbOf (f.eLo.empty() ? f.eK : f.eLo, r.bars[b]), backMedB[b][0], backFloorB[b]);
            }
            r.drums.push_back (db);
        }
        // ---- a hat between two hats ----------------------------------------------------------------------------
        // In a run of sixteenths a hat lands on the last one's tail and the band cannot rise 6 dB: it is already
        // full. Of the hats missed on five renders, 114 of 169 that sat on a step were this, nearly all on the two
        // records that play hats on every sixteenth - and on those two, EVERY step that rose 2 to 6 dB was a hat,
        // where on the three sparser records four in five were not. So the neighbours decide: a step between two
        // heard hats, at least as loud as the quieter of them (within 2 dB), is a hat if it rose at all. 48 hats
        // gained for 8 false; the margin trades one for the other all the way (6 dB: 72 for 31).
        {
            std::vector<char> was (hatCand.size(), 0);
            for (size_t k = 0; k < hatCand.size(); ++k) was[k] = k / 16 < r.drums.size() && r.drums[k / 16].hat[k % 16] > 0;
            for (size_t k = 1; k + 1 < hatCand.size(); ++k)
                if (! was[k] && was[k - 1] && was[k + 1] && hatCand[k].could && k / 16 < r.drums.size()
                    && hatCand[k].level >= juce::jmin (hatCand[k - 1].level, hatCand[k + 1].level) - 2.0f)
                    r.drums[k / 16].hat[k % 16] = juce::jmax (0.05f, hatCand[k].vel);
        }
        // ---- a bar of sixteenths -------------------------------------------------------------------------------
        // Whether a step that barely rose is a hat depends on the song: on fifteen renders, where hats are written
        // on the off-eighth steps EVERY quiet step that did not rise 6 dB was a hat, and where they are not, none
        // was. The hats already heard say which it is, bar by bar: when five in eight of the off-eighth steps of a
        // bar and its two neighbours carry a hat, the rest of that bar's steps are hats too if the band is loud
        // enough, made of noise and not falling - whatever the rise. The line was first set at half, on those
        // fifteen: 208 hats for 18 false. Twelve more renders it had not seen said otherwise - 48 hats for 106
        // false, on songs whose eighth-note hats had false hits between them. At five in eight, across all
        // twenty-seven: 211 hats for 46 false; at three in four, 151 for 26.
        {
            const size_t nBars = juce::jmin (r.drums.size(), hatCand.size() / 16);
            std::vector<float> odd (nBars, 0.0f);
            for (size_t b = 0; b < nBars; ++b) { int n = 0; for (int i = 1; i < 16; i += 2) if (r.drums[b].hat[(size_t) i] > 0) ++n; odd[b] = n / 8.0f; }
            for (size_t b = 0; b < nBars; ++b)
            {
                float sum = 0; int cnt = 0;
                for (size_t q = b > 0 ? b - 1 : 0; q <= b + 1 && q < nBars; ++q) { sum += odd[q]; ++cnt; }
                if (cnt == 0 || sum / cnt < 0.625f) continue;
                for (int i = 0; i < 16; ++i)
                    if (r.drums[b].hat[(size_t) i] <= 0 && hatCand[b * 16 + (size_t) i].soft)
                        r.drums[b].hat[(size_t) i] = juce::jmax (0.05f, hatCand[b * 16 + (size_t) i].vel);
            }
        }
        // ---- a snare roll --------------------------------------------------------------------------------------
        // The fills were what was missed: four sixteenths of snare at the end of a phrase, on steps the backbeat
        // does not use. Off the backbeat a hit has to jump (4 dB inside 10 ms) and carry the clap's shape, and a
        // roll does neither - each hit lands on the last one's tail. But a roll is not one hit. Three or more
        // steps in a row that are each loud in the snare band (within 9 dB of the song's snares), rising, made
        // of noise, and rising in the clap band with no kick under them: against the notes five renders were
        // built from that finds 14 of the 24 missed snares that have a step, and writes none that was not played,
        // at any level floor from -5 to -9 dB. Without the clap-band clause it wrote 6 to 128.
        for (size_t q = 0; q < rollVel.size();)
        {
            if (rollVel[q] <= 0) { ++q; continue; }
            size_t z = q; while (z + 1 < rollVel.size() && rollVel[z + 1] > 0) ++z;
            if (z - q + 1 >= 3)
                for (size_t k = q; k <= z; ++k)
                    if (k / 16 < r.drums.size() && r.drums[k / 16].snare[k % 16] <= 0) r.drums[k / 16].snare[k % 16] = rollVel[k];
            q = z + 1;
        }
        // ---- a knock is a kick only next to the song's own kicks -----------------------------------------------
        // 4 dB of knock is what a kick manages under an 808, and it has to stay that low for those songs. But where
        // nothing covers the kick its knock is 15 to 29 dB, and 4 to 9 dB is then a chord landing with a hat: a
        // garage render had 30 false kicks for 43 real ones, 22 of them this. So a hit that rests on the knock
        // alone must come within 11 dB of the song's upper-quartile knock. Against the notes five renders were
        // built from: 25 false knocks gone, no true kick lost, anywhere from 10 to 13 dB; under an 808 the line
        // works out below 4 and changes nothing.
        if (knocks.size() >= 8)
        {
            std::vector<float> k2 (knocks);
            std::nth_element (k2.begin(), k2.begin() + (long) (k2.size() * 3 / 4), k2.end());
            const float need = k2[k2.size() * 3 / 4] - 11.0f;
            for (const auto& ko : knockOnly)
                if (ko.knock < need && ko.bar < r.drums.size() && struckKick.count (ko.bar * 16 + (size_t) ko.step) == 0 && ! (kickKnock.size() > ko.bar && kickKnock[ko.bar][(size_t) ko.step] < -900.0f))
                    r.drums[ko.bar].kick[(size_t) ko.step] = 0.0f;
        }
        // ---- one kick, written once ---------------------------------------------------------------------------
        // Scored against the notes actually played, 78 of 143 false kicks sat one step from a real kick, and in 68
        // of those the real kick had been written on its own step too: an echo, the same kick heard again on the
        // step before or after. Real kicks on adjacent sixteenths exist - trap plays them - so the pair cannot
        // simply be thinned. What tells them apart is the knock: an echo's is far below its neighbour's (median
        // -7.6 dB after a kick, -5.3 before) and two real kicks are level (median 0.4 dB either way). Of two kick
        // hits on adjacent steps the one more than 3 dB weaker goes; 2 to 4 dB is a plateau. False kicks 143 to
        // 83, precision 74 to 83 per cent, for ten true kicks of 408.
        if (! kickKnock.empty())
        {
            const size_t nB = juce::jmin (r.drums.size(), kickKnock.size());
            std::vector<char> hit (nB * 16, 0); std::vector<float> str (nB * 16, -99.0f);
            for (size_t b = 0; b < nB; ++b) for (int i = 0; i < 16; ++i) { hit[b * 16 + (size_t) i] = r.drums[b].kick[(size_t) i] > 0; str[b * 16 + (size_t) i] = kickKnock[b][(size_t) i]; }
            std::vector<char> drop (hit.size(), 0);
            for (size_t q = 0; q + 1 < hit.size(); ++q)
                if (hit[q] && hit[q + 1] && str[q] > -900.0f && str[q + 1] > -900.0f)
                {
                    const int weak = str[q] - str[q + 1] > 3.0f ? (int) q + 1 : str[q + 1] - str[q] > 3.0f ? (int) q : -1;
                    if (weak < 0) continue;
                    auto timeOf = [&] (size_t k) { const size_t bb = k / 16; return r.bars[bb] + (double) (k % 16) * (r.bars[bb + 1] - r.bars[bb]) / 16.0; };
                    const size_t strong = (size_t) weak == q ? q + 1 : q;
                    if (std::getenv ("SQ_KICK_DEBUG") != nullptr)
                        std::printf ("[ec]\t%.4f\t%d\t%.2f\t%.2f\t%.2f\t%.2f\n", timeOf ((size_t) weak), (size_t) weak > strong ? 1 : 0, str[(size_t) weak], str[strong], struckDb (timeOf ((size_t) weak)), struckDb (timeOf (strong)));
                    // ...unless the low band was struck there too. The weaker knock of two REAL kicks was going with the
                    // echoes (11 of the 70 dropped on five renders), and what an echo has not got is a strike of its own
                    // underneath: 1.4 dB at an echo (4.6 at the top tenth) against 10.3 at a real second kick. At 7 dB
                    // nine of the eleven stay and one echo of 59 comes back; 6 to 8 is the same.
                    if (struckDb (timeOf ((size_t) weak)) >= 7.0f) continue;
                    drop[(size_t) weak] = 1;
                }
            for (size_t q = 0; q < hit.size(); ++q) if (drop[q]) r.drums[q / 16].kick[q % 16] = 0.0f;
        }
        // ---- hats where there are no drums (2.46) --------------------------------------------------------------
        // The largest class of false hat left, on sixty-five renders: an intro with no drums in it, written as a hat on
        // every sixteenth - 260 of one record's 281 false hats, in its first eight bars. What plays there is a keyboard
        // with a tremolo: bright enough to rise 6 dB in the hat band sixteen times a bar. A real hat-only intro exists,
        // so the passage alone decides nothing. But with no drums to mask it a real hat is noise and it jumps: where no
        // kick and no snare is written within a bar either side, a "hat" that is mostly tone (flatness under 0.08;
        // hats alone read 0.2 to 0.6) and either creeps up (under 10 dB inside 8 ms) or barely rises (under 10 dB) is
        // not one. Sixty-five renders: 463 false hats gone for 49 true (two garage intros whose hats sit under a
        // chord). Without the second half: 511 for 86. With drums near, the same test would cost 906 true hats.
        {
            const size_t nSteps = juce::jmin (hatCand.size(), r.drums.size() * 16);
            std::vector<char> drum (nSteps, 0);
            for (size_t k = 0; k < nSteps; ++k) drum[k] = r.drums[k / 16].kick[k % 16] > 0 || r.drums[k / 16].snare[k % 16] > 0;
            std::vector<int> pre (nSteps + 1, 0); for (size_t k = 0; k < nSteps; ++k) pre[k + 1] = pre[k] + drum[k];
            for (size_t k = 0; k < nSteps; ++k)
            {
                if (r.drums[k / 16].hat[k % 16] <= 0) continue;
                const size_t lo = k >= 16 ? k - 16 : 0, hi = juce::jmin (nSteps, k + 17);
                if (pre[hi] - pre[lo] > 0) continue;
                const auto& c = hatCand[k];
                if (c.flat < 0.08f && (c.sharp < 10.0f || c.rise < 10.0f)) r.drums[k / 16].hat[k % 16] = 0.0f;
            }
        }
        // ---- a kick's click is not a hat -----------------------------------------------------------------------
        // The largest class of false hat on twenty-seven renders: a kick whose click reaches the hat band, with no
        // hat written there. It could not be told by how fast it dies - a real hat that lands on a kick is short
        // too, because the click sets the peak. What differs is what is LEFT: 8 to 20 ms after the peak a hat is
        // still sounding at the level this song's hats leave, and a click has gone. Against the song's own hats
        // off the kick (median level plus shoulder), a hat on a kick whose tail is more than 7 dB lower is the
        // click: 85 false hats for 4 true (6 dB: 95 for 7; 8 dB: 71 for 3).
        {
            std::vector<float> own;
            const size_t nSteps = juce::jmin (hatCand.size(), r.drums.size() * 16);
            for (size_t k = 0; k < nSteps; ++k) if (r.drums[k / 16].hat[k % 16] > 0 && r.drums[k / 16].kick[k % 16] <= 0) own.push_back (hatCand[k].tail);
            if (own.size() >= 8)
            {
                std::nth_element (own.begin(), own.begin() + (long) own.size() / 2, own.end());
                const float ref = own[own.size() / 2];
                for (size_t k = 0; k < nSteps; ++k)
                    if (r.drums[k / 16].hat[k % 16] > 0 && r.drums[k / 16].kick[k % 16] > 0 && hatCand[k].tail - ref < -7.0f) r.drums[k / 16].hat[k % 16] = 0.0f;
            }
        }
        r.swing = swingW > 0 && offEvents > offSlots / 4 ? swingSum / swingW : 0.5;   // needs real off-16th hits to measure
        r.hatDensity = beatsCounted > 0 ? (float) hatHits / (float) beatsCounted : 0.0f;
        // how many of the gaps between the sixteenths hold a hit of their own. A roll fills a few; a song read at
        // half its tempo fills most of them, because its sixteenths are this grid's thirty-seconds.
        {
            int filled = 0, gaps = 0;
            for (size_t b = 0; b + 1 < r.bars.size(); ++b)
            {
                const double step = (r.bars[b + 1] - r.bars[b]) / 16.0;
                for (int i = 0; i < 16; ++i)
                {
                    const double t = r.bars[b] + (i + 0.5) * step;
                    const Att a = attack (f.eH, t, 0.030, 0.008);
                    const bool noise = f.flatPres.empty() || f.flatPres[(size_t) frameOf (t + 0.035)] >= 0.03f;
                    if (a.riseDb >= 6.0f && dbRel (a.peak, refH) > -22.0f && noise) ++filled;
                    ++gaps;
                }
            }
            r.hatsBetween = gaps > 0 ? (float) filled / (float) gaps : 0.0f;
        }
        // ---- swing, measured from the hats themselves (2.40) ------------------------------------------------------------
        // The measure above looks for the off-beat's place on the 93 ms flux curve. Scored against ten renders written
        // with swing it read 50-51 % for 55-58 % written, and 46-48 % for straight ones: no use on a mix. What does
        // work is the hats' own timing on the fine curve: where an on-beat step and the off-beat step after it both
        // hold a hat, how far through the pair the second hat's peak sits. Both peaks are found the same way, so
        // whatever delay the curve has cancels. The middle value over the song, when there are enough pairs.
        {
            const int n = (int) f.eH.size(); std::vector<float> ratios, ratios8, leads;
            if (n > 0)
                for (size_t b = 0; b + 1 < r.bars.size() && b < r.drums.size(); ++b)
                {
                    const double step = (r.bars[b + 1] - r.bars[b]) / 16.0; if (step < 0.05) continue;
                    auto peakAt = [&] (double t0, double t1) { const int i0 = juce::jlimit (0, n - 1, (int) (t0 * fr)), i1 = juce::jlimit (i0, n - 1, (int) (t1 * fr)); int at = i0; float m = 0; for (int q = i0; q <= i1; ++q) if (f.eH[(size_t) q] > m) { m = f.eH[(size_t) q]; at = q; } return at / fr; };
                    for (int i = 0; i + 1 < 16; i += 2)
                    {
                        if (r.drums[b].hat[(size_t) i] <= 0 || r.drums[b].hat[(size_t) i + 1] <= 0) continue;
                        const double t0 = r.bars[b] + i * step, p0 = peakAt (t0 - 0.25 * step, t0 + 0.25 * step), p1 = peakAt (t0 + 0.75 * step, t0 + 1.6 * step);
                        ratios.push_back ((float) ((p1 - p0) / (2.0 * step)));
                    }
                    // the same question one level up: a song read at twice its tempo (a slow one, usually) has its swung
                    // sixteenths on this grid's eighths, so it is the eighth after each beat that sits late
                    for (int i = 0; i + 2 < 16; i += 4)
                    {
                        if (r.drums[b].hat[(size_t) i] <= 0 || r.drums[b].hat[(size_t) i + 2] <= 0) continue;
                        const double t0 = r.bars[b] + i * step, p0 = peakAt (t0 - 0.25 * step, t0 + 0.25 * step), p1 = peakAt (t0 + 1.6 * step, t0 + 3.2 * step);
                        ratios8.push_back ((float) ((p1 - p0) / (4.0 * step)));
                    }
                    // ...and where the hits are against the grid lines (2.40). Scored against the notes, every transcript sat
                    // 9 to 19 ms late, the same amount on every step of a record: the grid follows where the energy peaks
                    // and a note starts before its peak. Where a hat starts is measured - the moment its band passes a
                    // quarter of the peak on the way up - against the line of the step it was heard on.
                    for (int i = 0; i < 16; i += 2)
                    {
                        if (r.drums[b].hat[(size_t) i] <= 0) continue;
                        const double t0 = r.bars[b] + i * step; const int ip = juce::jlimit (0, n - 1, (int) (peakAt (t0 - 0.25 * step, t0 + 0.25 * step) * fr));
                        const float pk = f.eH[(size_t) ip]; int q = ip; const int lo = juce::jmax (0, ip - (int) (0.040 * fr));
                        while (q > lo && f.eH[(size_t) q] > 0.25f * pk) --q;
                        if (q > lo) leads.push_back ((float) ((q + 1) / fr - t0));
                    }
                }
            r.swingPairs = (int) ratios.size();
            if (leads.size() >= 24) { std::nth_element (leads.begin(), leads.begin() + (long) leads.size() / 2, leads.end()); r.hitLead = juce::jlimit (-0.03, 0.01, (double) leads[leads.size() / 2]); }
            r.swingEighth = 0.5;
            if (ratios8.size() >= 24) { std::nth_element (ratios8.begin(), ratios8.begin() + (long) ratios8.size() / 2, ratios8.end()); r.swingEighth = juce::jlimit (0.4, 0.8, (double) ratios8[ratios8.size() / 2]); }
            if (ratios.size() >= 24) { std::nth_element (ratios.begin(), ratios.begin() + (long) ratios.size() / 2, ratios.end()); r.swing = juce::jlimit (0.4, 0.8, (double) ratios[ratios.size() / 2]); }
            else r.swing = 0.5;      // too few pairs to say: straight. (The older reading is not kept as a fall-back: it was the one that read mixes wrong.)
            // 2.43: ...unless the kicks say. A late kick's place is kept against where this song's kicks on the line
            // peak, and where the hats could not be asked (eighths: no pair to measure) six late kicks on the
            // off-sixteenths are the song's swing, for every part written on those steps.
            float on = 0; if (onLine.size() >= 4) { std::nth_element (onLine.begin(), onLine.begin() + (long) onLine.size() / 2, onLine.end()); on = onLine[onLine.size() / 2]; }
            for (auto& d : r.drums) for (auto& l : d.kickLate) if (l > 0) l = juce::jlimit (0.05f, 0.45f, l - on);
            auto med = [&] (std::vector<float>& v) { std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end()); return juce::jlimit (0.05f, 0.45f, v[v.size() / 2] - on); };
            if (ratios.size() < 24 && lateOdd.size() >= 6) r.swing = juce::jlimit (0.4, 0.8, 0.5 + 0.5 * (double) med (lateOdd));
            if (ratios8.size() < 24 && r.swing < 0.535 && lateEven.size() >= 6) r.swingEighth = juce::jlimit (0.4, 0.8, 0.5 + 0.25 * (double) med (lateEven));
        }
        // ---- hats between the steps (2.39) -----------------------------------------------------------------------
        // The transcript was written on sixteenths, so a roll's in-between hits were never in it. A hit between two
        // steps - half-way (a thirty-second) or at a third and two thirds (a triplet) - is written when it is a new
        // hit, as loud as the song's quiet hats, made of noise, and sits in a roll: a hat was heard on the step before
        // it and on the step after it, and it is not alone (see the end of this block). Without that context a hat's
        // own tail and an effect's echo are written as notes.
        {
            // Chosen on seventeen renders, then scored once on ten never seen: a rise of 4.5 dB wrote 37 in-between hats, 1 of
            // them false, and found 33 of the 83 written; at 4 dB 46 and 4 false, at 3.5 dB 72 and 23 false - an edge, not
            // a plateau. Unseen: 11 written, none false, 11 of 28 found. The level and neighbour limits changed nothing.
            const float riseMin = 4.5f, lvlMin = -22.0f, relNb = -12.0f;
            // The step's own hat is still ringing in the gap, so "it rose from the quietest moment before" is true of every
            // tail. What a new hit does that a tail cannot: it is louder than the few milliseconds just before it.
            std::vector<std::vector<std::array<float, 2>>> kept;
            auto span = [&] (double t0, double t1, bool peak) { const int n = (int) f.eH.size(); if (n == 0) return 0.0f; const int i0 = juce::jlimit (0, n - 1, (int) (t0 * fr)), i1 = juce::jlimit (i0, n - 1, (int) (t1 * fr)); float m = 0, sum = 0; for (int q = i0; q <= i1; ++q) { m = juce::jmax (m, f.eH[(size_t) q]); sum += f.eH[(size_t) q]; } return peak ? m : sum / (float) (i1 - i0 + 1); };
            for (size_t b = 0; b + 1 < r.bars.size() && b < r.drums.size(); ++b)
                {
                    const double step = (r.bars[b + 1] - r.bars[b]) / 16.0; if (step < 0.06) continue;      // under 60 ms a step the gap is too short to tell a hit in it
                    const int n = (int) f.eH.size(); if (n == 0) break;
                    const double preLen = juce::jmin (0.022, step * 0.22);
                    for (int i = 0; i < 16; ++i)
                    {
                        const bool before = r.drums[b].hat[(size_t) i] > 0, after = i < 15 ? r.drums[b].hat[(size_t) i + 1] > 0 : (b + 1 < r.drums.size() && r.drums[b + 1].hat[0] > 0);
                        if (! (before && after)) continue;      // (asking only that the beat had been counted as a roll found nothing more and wrote 3 false)
                        // where the step's own hat really is: the grid sits a few milliseconds off the hits (17 ms on one
                        // render), and a third of a step is only 33, so places in the gap are measured from the hit, not the line
                        const double ti = r.bars[b] + i * step; double s0 = ti; float pk0 = 0;
                        if (before) { const int q0 = juce::jlimit (0, n - 1, (int) ((ti - 0.022) * fr)), q1 = juce::jlimit (q0, n - 1, (int) ((ti + 0.022) * fr)); int at = q0; for (int q = q0; q <= q1; ++q) if (f.eH[(size_t) q] > pk0) { pk0 = f.eH[(size_t) q]; at = q; } s0 = at / fr; }
                        // every new hit in the gap: a local peak that is louder than the few milliseconds before it
                        struct Hit { double t; float pk; }; Hit found[2] = { { 0, 0 }, { 0, 0 } };
                        const int g0 = juce::jlimit (0, n - 1, (int) ((s0 + 0.24 * step) * fr)), g1 = juce::jlimit (g0, n - 1, (int) ((s0 + 0.78 * step) * fr)), half = juce::jmax (1, (int) (0.10 * step * fr));
                        for (int q = g0; q <= g1; ++q)
                        {
                            const float v = f.eH[(size_t) q]; bool top = true;
                            for (int j = juce::jmax (0, q - half); j <= juce::jmin (n - 1, q + half); ++j) if (f.eH[(size_t) j] > v) { top = false; break; }
                            if (! top) continue;
                            const double t = q / fr; const float pre = span (t - preLen, t - 0.006, false);
                            if (dbRel (v, pre + 1e-15f) < riseMin || dbRel (v, refH) <= lvlMin) continue;
                            if (! f.flatPres.empty() && f.flatPres[(size_t) frameOf (t + juce::jmin (0.035, step * 0.45))] < 0.03f) continue;
                            if (before && dbRel (v, pk0 + 1e-15f) < relNb) continue;      // a roll's hits are of a kind: within reach of the step's own
                            if (v > found[0].pk) { found[1] = found[0]; found[0] = { t, v }; } else if (v > found[1].pk) found[1] = { t, v };
                        }
                        for (auto& h : found)
                        {
                            if (h.pk <= 0) continue;
                            // written on the nearest of the three places a roll uses: a third, a half, two thirds
                            const double fr0 = (h.t - s0) / step; double place = 0.5; if (fr0 < 0.417) place = 1.0 / 3.0; else if (fr0 > 0.583) place = 2.0 / 3.0;
                            bool dup = false; for (auto& x : r.drums[b].hatExtra) if (std::abs (x[0] - (float) (i + place)) < 0.01f) dup = true;
                            if (! dup) r.drums[b].hatExtra.push_back ({ (float) (i + place), juce::jlimit (0.05f, 1.0f, 0.5f + dbRel (h.pk, refH) / 40.0f) });
                        }
                    }
                }
            // A roll is more than one hit. An in-between hit with none in the gap before or the gap after (or a second in
            // its own gap) is far more often a stray than a note: on seventeen renders the lone ones were mostly false.
            for (size_t b = 0; b < r.drums.size(); ++b)
                {
                    auto& ex = r.drums[b].hatExtra; std::vector<std::array<float, 2>> keep;
                    auto gapHas = [&] (size_t bar, int gap, const std::array<float, 2>* notThis) { if (bar >= r.drums.size()) return false; for (auto& x : r.drums[bar].hatExtra) if (&x != notThis && (int) std::floor (x[0]) == gap) return true; return false; };
                    for (auto& x : ex)
                    {
                        const int g = (int) std::floor (x[0]);
                        const bool prev = g > 0 ? gapHas (b, g - 1, nullptr) : (b > 0 && gapHas (b - 1, 15, nullptr)), next = g < 15 ? gapHas (b, g + 1, nullptr) : gapHas (b + 1, 0, nullptr);
                        if (prev || next || gapHas (b, g, &x)) keep.push_back (x);
                    }
                    kept.push_back (keep);
                }
            for (size_t b = 0; b < kept.size(); ++b) r.drums[b].hatExtra = kept[b];
        }
    }

    //==========================================================================
    /** The sub / 808 line: autocorrelation pitch on a 25-110 Hz band, every 23 ms; notes, glides, octave jumps. */
    /** How much later than its grid line an off-beat sixteenth (steps 1, 3, 5 ...) is written, in seconds (2.40). Nothing
        under 53.5 %: straight songs measure 48-52 %, and a transcript should not wobble for that. */
    inline double swingShift (const Result& r, int stepInBar, double stepSeconds)
    {
        double late = 0;
        if (r.swing >= 0.535) { if (stepInBar % 2 == 1) late = (r.swing - 0.5) * 2.0 * stepSeconds; }
        else if (r.swingEighth >= 0.535 && stepInBar % 4 == 2) late = (r.swingEighth - 0.5) * 4.0 * stepSeconds;      // only where the sixteenths are straight
        return r.hitLead + late;
    }
    // 2.43: where a kick is written. A kick heard late keeps its own place when the song's swing does not already move its step.
    inline double kickShift (const Result& r, size_t bar, int stepInBar, double stepSeconds)
    {
        const double s = swingShift (r, stepInBar, stepSeconds);
        const float late = bar < r.drums.size() ? r.drums[bar].kickLate[(size_t) stepInBar] : 0.0f;
        return late > 0 && s - r.hitLead < 1.0e-9 ? r.hitLead + (double) late * stepSeconds : s;
    }

    inline void trackSub (const std::vector<float>& mono, Result& r)
    {
        r.sub.clear(); r.subGlides = r.subOctaveJumps = 0;
        // 2nd-order low-pass at 120 Hz, twice
        juce::IIRFilter lp1, lp2;
        auto c = juce::IIRCoefficients::makeLowPass (analysisRate, 120.0);
        lp1.setCoefficients (c); lp2.setCoefficients (c);
        std::vector<float> s (mono);
        lp1.processSamples (s.data(), (int) s.size()); lp2.processSamples (s.data(), (int) s.size());
        const int win = 2048, step = 512;
        const int minLag = (int) (analysisRate / 110.0), maxLag = (int) (analysisRate / 25.0), lowestLag = (int) (analysisRate / 27.5);   // A0 is the lowest real 808
        double subE = 0, allE = 0; for (size_t i = 0; i < mono.size(); ++i) { subE += (double) s[i] * s[i]; allE += (double) mono[i] * mono[i]; }
        r.subPresence = allE > 0 ? (float) (subE / allE) : 0.0f;
        std::vector<std::pair<double, float>> track;   // time, midi (0 = none)
        float rmsMax = 0;
        std::vector<float> rmsv;
        for (int p = 0; p + win + maxLag < (int) s.size(); p += step) { double e = 0; for (int i = 0; i < win; ++i) e += (double) s[(size_t) (p + i)] * s[(size_t) (p + i)]; rmsv.push_back ((float) std::sqrt (e / win)); rmsMax = juce::jmax (rmsMax, rmsv.back()); }
        int k = 0;
        for (int p = 0; p + win + maxLag < (int) s.size(); p += step, ++k)
        {
            if (rmsv[(size_t) k] < 0.12f * rmsMax) { track.push_back ({ p / analysisRate, 0.0f }); continue; }
            double best = 0; int bl = 0;
            std::vector<double> acv ((size_t) (maxLag + 2), 0.0);
            for (int lag = minLag; lag <= maxLag; ++lag)
            {
                double acc = 0, n1 = 0, n2 = 0;
                for (int i = 0; i < win; i += 2) { const double a = s[(size_t) (p + i)], b = s[(size_t) (p + i + lag)]; acc += a * b; n1 += a * a; n2 += b * b; }
                const double v = acc / std::sqrt (n1 * n2 + 1e-12);
                acv[(size_t) lag] = v;
                if (v > best) { best = v; bl = lag; }
            }
            // the period is the SHORTEST lag that correlates about as well as the best one (every multiple of the period
            // correlates too, and a square-ish saturated 808 makes them nearly equal: that is the octave-down error)
            for (int lag = minLag + 1; lag < maxLag; ++lag)
                if (acv[(size_t) lag] >= 0.9 * best && acv[(size_t) lag] >= acv[(size_t) lag - 1] && acv[(size_t) lag] >= acv[(size_t) lag + 1]) { bl = lag; break; }
            track.push_back ({ p / analysisRate, best > 0.6 && bl > 0 && bl <= lowestLag ? (float) detail::hzToMidi (analysisRate / bl) : 0.0f });
        }
        // median-of-3 smoothing, then notes = stable runs (within 0.6 st of the run's start, >= 4 frames ~ 90 ms). A kick's
        // fast sweep never forms a stable run. Between two consecutive notes: a monotonic move through the frames in between
        // (or adjacent notes with no unvoiced gap and a smooth slope) is a glide; 12 +- 0.8 st is an octave jump.
        std::vector<float> m ((size_t) track.size());
        for (size_t i = 0; i < track.size(); ++i)
        {
            float a0 = track[i > 0 ? i - 1 : i].second, a1 = track[i].second, a2 = track[i + 1 < track.size() ? i + 1 : i].second;
            if (a0 <= 0 || a1 <= 0 || a2 <= 0) { m[i] = a1; continue; }
            m[i] = std::max (std::min (a0, a1), std::min (std::max (a0, a1), a2));
        }
        struct Run { size_t a, z; float pitch; };
        std::vector<Run> runs;
        for (size_t i = 0; i < m.size();)
        {
            if (m[i] <= 0) { ++i; continue; }
            size_t j = i; const float p0 = m[i];
            while (j + 1 < m.size() && m[j + 1] > 0 && std::abs (m[j + 1] - p0) < 0.6f) ++j;
            if (j - i + 1 >= 4)
            {
                std::vector<float> v (m.begin() + (long) i, m.begin() + (long) j + 1);
                std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end());
                runs.push_back ({ i, j, v[v.size() / 2] });
            }
            i = j + 1;
        }
        if (std::getenv ("SQ_SUB_DEBUG") != nullptr)
        {
            std::printf ("     [sub] %d raw runs (frame = %.1f ms):", (int) runs.size(), 1000.0 * step / analysisRate);
            for (size_t q = 0; q < runs.size(); ++q)
                std::printf (" [%.2fs len %d p %.1f%s]", runs[q].a * step / analysisRate, (int) (runs[q].z - runs[q].a + 1), runs[q].pitch,
                             q + 1 < runs.size() ? (" gap " + std::to_string ((int) (runs[q + 1].a - runs[q].z - 1))).c_str() : "");
            std::printf ("\n");
        }
        // a kick landing on a held 808 splits the run: rejoin neighbours within a semitone and a couple of frames apart
        {
            std::vector<Run> merged;
            for (auto& rn : runs)
            {
                if (! merged.empty() && rn.a - merged.back().z <= 3 && std::abs (rn.pitch - merged.back().pitch) < 1.0f)
                {
                    auto& mb = merged.back();
                    const float la = (float) (mb.z - mb.a + 1), lb = (float) (rn.z - rn.a + 1);
                    mb.pitch = la >= lb ? mb.pitch : rn.pitch; mb.z = rn.z;
                }
                else merged.push_back (rn);
            }
            runs.swap (merged);
        }
        const double fdt = (double) step / analysisRate;
        for (size_t k = 0; k < runs.size(); ++k)
        {
            SubNote nt; nt.startSec = track[runs[k].a].first; nt.lengthSec = (runs[k].z - runs[k].a + 1) * fdt; nt.midi = runs[k].pitch;
            if (k > 0)
            {
                const auto& pr = runs[k - 1];
                const size_t gap = runs[k].a - pr.z - 1;
                const float d = runs[k].pitch - pr.pitch;
                bool voicedBetween = true, monotonic = true;
                for (size_t i = pr.z + 1; i < runs[k].a; ++i)
                {
                    if (m[i] <= 0) voicedBetween = false;
                    if (i > pr.z + 1 && m[i] > 0 && m[i - 1] > 0 && (m[i] - m[i - 1]) * d < -0.2f) monotonic = false;
                }
                // a re-triggered note has an energy rise into it (a new hit); a glide keeps the level gliding
                float lowest = 1e9f; for (size_t i = pr.z; i <= runs[k].a && i < rmsv.size(); ++i) lowest = juce::jmin (lowest, rmsv[i]);
                const float into = runs[k].a + 1 < rmsv.size() ? juce::jmax (rmsv[runs[k].a], rmsv[runs[k].a + 1]) : lowest;
                const bool retrigger = into > 1.25f * lowest;
                const bool octave = std::abs (std::abs (d) - 12.0f) < 0.8f;
                if (octave && gap <= 2) ++r.subOctaveJumps;
                else if (std::abs (d) >= 1.5f && std::abs (d) < 12.5f && gap <= 16)
                {
                    // the pitch travelling between the two notes: frames strictly between them, in order, in the
                    // glide's direction (a kick on top can break the run or add energy, but it can't fake that)
                    // ... and it leaves FROM the old note (the frame before the first in-between one sounds the old pitch;
                    // a re-struck note's attack smear starts from silence)
                    int between = 0; float last = pr.pitch; bool inOrder = true, departs = false;
                    float before = pr.pitch;
                    for (size_t i = pr.z + 1; i < runs[k].a; ++i)
                    {
                        const float v = m[i];
                        const bool inside = v > 0 && (d > 0 ? (v > pr.pitch + 0.7f && v < runs[k].pitch - 0.7f) : (v < pr.pitch - 0.7f && v > runs[k].pitch + 0.7f));
                        if (! inside) { if (between == 0) before = v; continue; }
                        if (between == 0) departs = before > 0 && std::abs (before - pr.pitch) < 1.0f;
                        if ((v - last) * d < -0.3f) inOrder = false;
                        last = v; ++between;
                    }
                    const bool travelled = between >= 2 && inOrder && departs;
                    const bool held = pr.z - pr.a + 1 >= 6;   // a glide leaves a held note, not a kick's few frames on top of the 808
                    if (travelled || (held && voicedBetween && monotonic && ! retrigger && gap <= 12)) { nt.glide = true; ++r.subGlides; }
                }
            }
            r.sub.push_back (nt);
        }
    }

    //==========================================================================
    /** The 808 line again, once the kicks are known. The run tracker above reads a held note well and a played line
        badly: scored against the notes five renders were built from it put 9 per cent of note starts within 60 ms and
        2 per cent at the right pitch as well. Three things were wrong and each is answered here.
        WHERE a note starts: an 808 is struck with the kick, and the tracker's runs start whenever the pitch settles.
        So a heard kick starts a note.
        WHICH tone is the note: a kick has a tone of its own (43 to 51 Hz on those renders) that rings under the 808,
        and in a 93 ms window the two are one blurred peak 8 Hz wide. Over the WHOLE note they are two peaks, and the
        kick's is the one that turns up in note after note at the same place - it was among the two strongest peaks
        in 70 to 91 per cent of notes on every render. The note is the strongest peak that is not that one.
        WHAT pitch: an 808 drops into its note. Read over a whole short note it is 0.8 of a semitone sharp (0.04 for
        a note over 0.7 s), so the pitch is fitted on the settled tail, as two tones at once so the kick's does not
        pull it, and a short note is then laid on the pitches the song's long notes establish.
        Measured the same way: starts 9 to 89 per cent, start and pitch 2 to about 75. */
    inline void restrikeSub (const std::vector<float>& m22, Result& r)
    {
        std::vector<double> kicks;
        for (size_t b = 0; b + 1 < r.bars.size() && b < r.drums.size(); ++b)
        {
            const double step = (r.bars[b + 1] - r.bars[b]) / 16.0;
            for (int i = 0; i < 16; ++i) if (r.drums[b].kick[(size_t) i] > 0) kicks.push_back (r.bars[b] + i * step);
        }
        if (kicks.size() < 4 || m22.size() < 4096) return;
        if (std::getenv ("SQ_NO_RESTRIKE") != nullptr) return;            // the run tracker alone, for comparison
        // 27-260 Hz and a note's first few harmonics are all that is asked, so: low-pass at 650 Hz (4 poles) and
        // keep every 8th sample - 2756 Hz
        constexpr int dec = 8; const double sr = analysisRate / dec;
        std::vector<float> y;
        {
            std::vector<float> lp (m22);
            juce::IIRFilter a, b; const auto c = juce::IIRCoefficients::makeLowPass (analysisRate, 650.0);
            a.setCoefficients (c); b.setCoefficients (c);
            a.processSamples (lp.data(), (int) lp.size()); b.processSamples (lp.data(), (int) lp.size());
            y.reserve (lp.size() / dec + 1); for (size_t i = 0; i < lp.size(); i += dec) y.push_back (lp[i]);
        }
        const double total = (double) y.size() / sr, pi2 = 2.0 * juce::MathConstants<double>::pi;
        auto m2f = [] (double m) { return 440.0 * std::pow (2.0, (m - 69.0) / 12.0); };
        struct Peak { double hz, db, mag; };
        struct Seg { double t0, t1; std::vector<Peak> pk; double rms; };
        // the spectrum of one stretch, Hann-windowed, on a half-hertz grid; its five strongest peaks, strongest first
        constexpr double fLo = 27.0, fStep = 0.5; constexpr int nF = 467;      // 27 to 260 Hz
        auto spectrum = [&] (double t0, double t1, double& rmsOut) -> std::vector<Peak>
        {
            const int a = juce::jmax (0, (int) (t0 * sr)), z = juce::jmin ((int) y.size(), (int) (t1 * sr)), n = z - a;
            std::vector<Peak> out; rmsOut = 0; if (n < 40) return out;
            std::vector<double> w ((size_t) n), mag ((size_t) nF);
            double e = 0;
            for (int i = 0; i < n; ++i) { w[(size_t) i] = (0.5 - 0.5 * std::cos (pi2 * i / (n - 1))) * y[(size_t) (a + i)]; e += (double) y[(size_t) (a + i)] * y[(size_t) (a + i)]; }
            rmsOut = std::sqrt (e / n);
            for (int k = 0; k < nF; ++k)
            {
                // one bin of a DFT at an arbitrary frequency, by rotating a phasor
                const double om = pi2 * (fLo + k * fStep) / sr, cr = std::cos (om), ci = std::sin (om);
                double pr = 1, pim = 0, re = 0, im = 0;
                for (int i = 0; i < n; ++i) { re += w[(size_t) i] * pr; im += w[(size_t) i] * pim; const double t = pr * cr - pim * ci; pim = pr * ci + pim * cr; pr = t; }
                mag[(size_t) k] = std::sqrt (re * re + im * im);
            }
            std::vector<int> ix;
            for (int k = 1; k + 1 < nF; ++k) if (mag[(size_t) k] > mag[(size_t) k - 1] && mag[(size_t) k] >= mag[(size_t) k + 1]) ix.push_back (k);
            std::sort (ix.begin(), ix.end(), [&] (int p, int q) { return mag[(size_t) p] > mag[(size_t) q]; });
            if (ix.size() > 8) ix.resize (8);
            for (int k : ix)
            {
                const double l = mag[(size_t) k - 1], c = mag[(size_t) k], rr = mag[(size_t) k + 1], den = l - 2 * c + rr;
                const double off = std::abs (den) > 1e-20 ? 0.5 * (l - rr) / den : 0.0;
                out.push_back ({ fLo + (k + juce::jlimit (-0.5, 0.5, off)) * fStep, 20.0 * std::log10 ((c + 1e-20) / (mag[(size_t) ix[0]] + 1e-20)), c });
            }
            return out;
        };
        std::vector<Seg> segs;
        for (size_t i = 0; i < kicks.size(); ++i)
        {
            const double t0 = kicks[i], t1 = juce::jmin (i + 1 < kicks.size() ? kicks[i + 1] : total, t0 + 0.8, total);
            if (t1 - t0 < 0.07) continue;
            Seg sg { t0, t1, {}, 0 };
            sg.pk = spectrum (t0 + juce::jmin (0.03, (t1 - t0) / 3), t1, sg.rms);       // past the kick's click
            if (! sg.pk.empty()) segs.push_back (std::move (sg));
        }
        if (segs.size() < 4) return;
        // ---- the kick's own tone: the commonest place for one of a note's two strongest peaks, in half semitones ----
        double kickTone = 0;
        {
            std::map<int, int> h; std::vector<std::pair<int, double>> all;
            for (auto& sg : segs) { int taken = 0; for (size_t q = 0; q < sg.pk.size() && taken < 2; ++q) { if (sg.pk[q].hz > 170.0) continue; ++taken; const double m = detail::hzToMidi (sg.pk[q].hz); const int bin = (int) std::lround (m * 2); ++h[bin]; all.push_back ({ bin, m }); } }
            int best = 0, bestN = 0;
            for (auto& kv : h) { const int n3 = kv.second + (h.count (kv.first - 1) ? h[kv.first - 1] : 0) + (h.count (kv.first + 1) ? h[kv.first + 1] : 0); if (n3 > bestN) { bestN = n3; best = kv.first; } }
            if (bestN * 2 >= (int) segs.size())
            {
                std::vector<double> v; for (auto& a : all) if (std::abs (a.first - best) <= 1) v.push_back (a.second);
                std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end()); kickTone = v[v.size() / 2];
            }
        }
        // how loud a note has to be to be one: an eighth of what the loud notes are
        float rmsRef = 0;
        { std::vector<float> v; for (auto& sg : segs) v.push_back ((float) sg.rms); std::nth_element (v.begin(), v.begin() + (long) (v.size() * 9 / 10), v.end()); rmsRef = v[v.size() * 9 / 10]; }
        const std::vector<SubNote> old (r.sub);
        auto oldCovers = [&] (double t0, double t1) { double c = 0; for (auto& o : old) c += juce::jmax (0.0, juce::jmin (t1, o.startSec + o.lengthSec) - juce::jmax (t0, o.startSec)); return c; };
        // ---- two tones at once on the settled tail: the note near f0 and the kick's tone, least squares ----
        auto refine = [&] (double t0, double t1, double f0) -> double
        {
            const int a = juce::jmax (0, (int) (t0 * sr)), z = juce::jmin ((int) y.size(), (int) (t1 * sr)), n = z - a;
            if (n < 60) return f0;
            std::vector<double> w ((size_t) n), x ((size_t) n);
            for (int i = 0; i < n; ++i) { w[(size_t) i] = 0.5 - 0.5 * std::cos (pi2 * i / (n - 1)); x[(size_t) i] = w[(size_t) i] * y[(size_t) (a + i)]; }
            double bestE = 1e300, bestF = f0;
            for (double ds = -1.3; ds <= 0.3001; ds += 0.1)
            {
                const double f = f0 * std::pow (2.0, ds / 12.0);
                for (double dk : { -0.3, 0.0, 0.3 })
                {
                    const double fk = kickTone > 0 ? m2f (kickTone + dk) : 0.0;
                    const bool two = fk > 0 && std::abs (detail::hzToMidi (fk) - detail::hzToMidi (f)) > 0.5;
                    const int nc = two ? 4 : 2;
                    double G[4][4] = {}, bv[4] = {}, xx = 0;
                    const double o1 = pi2 * f / sr, o2 = pi2 * fk / sr;
                    for (int i = 0; i < n; ++i)
                    {
                        const double wi = w[(size_t) i];
                        const double col[4] = { wi * std::cos (o1 * i), wi * std::sin (o1 * i), two ? wi * std::cos (o2 * i) : 0.0, two ? wi * std::sin (o2 * i) : 0.0 };
                        for (int p = 0; p < nc; ++p) { bv[p] += col[p] * x[(size_t) i]; for (int q = p; q < nc; ++q) G[p][q] += col[p] * col[q]; }
                        xx += x[(size_t) i] * x[(size_t) i];
                    }
                    for (int p = 0; p < nc; ++p) for (int q = 0; q < p; ++q) G[p][q] = G[q][p];
                    // solve G c = b (Gaussian elimination with pivoting); the residual is x.x - c.b
                    double A[4][5]; for (int p = 0; p < nc; ++p) { for (int q = 0; q < nc; ++q) A[p][q] = G[p][q]; A[p][nc] = bv[p]; }
                    bool ok = true;
                    for (int c = 0; c < nc && ok; ++c)
                    {
                        int pv = c; for (int p = c + 1; p < nc; ++p) if (std::abs (A[p][c]) > std::abs (A[pv][c])) pv = p;
                        if (std::abs (A[pv][c]) < 1e-12) { ok = false; break; }
                        if (pv != c) for (int q = 0; q <= nc; ++q) std::swap (A[pv][q], A[c][q]);
                        for (int p = 0; p < nc; ++p) if (p != c) { const double m = A[p][c] / A[c][c]; for (int q = c; q <= nc; ++q) A[p][q] -= m * A[c][q]; }
                    }
                    if (! ok) continue;
                    double cb = 0; for (int p = 0; p < nc; ++p) cb += (A[p][nc] / A[p][p]) * bv[p];
                    const double e = xx - cb;
                    if (e < bestE) { bestE = e; bestF = f; }
                    if (! (kickTone > 0)) break;
                }
            }
            return bestF;
        };
        auto isKick = [&] (double f) { return kickTone > 0 && std::abs (detail::hzToMidi (f) - kickTone) <= 0.9; };
        // An 808 is the loudest thing down here after the kick: the strongest peak up to 170 Hz that is not the
        // kick's, if it is within 12 dB of the strongest.
        auto dominant = [&] (const Seg& sg) -> double
        {
            double top = 0; for (auto& pk : sg.pk) if (pk.hz <= 170.0) { top = pk.mag; break; }
            for (auto& pk : sg.pk)
                if (pk.hz <= 170.0 && ! isKick (pk.hz)) return 20.0 * std::log10 ((pk.mag + 1e-20) / (top + 1e-20)) >= -12.0 ? pk.hz : 0.0;
            return 0.0;
        };
        int loud = 0, nDom = 0;
        for (auto& sg : segs) if (sg.rms >= 0.125f * rmsRef) { ++loud; if (dominant (sg) > 0) ++nDom; }
        const double domShare = loud > 0 ? (double) nDom / loud : 1.0;
        std::vector<SubNote> out;
        for (auto& sg : segs)
        {
            if (sg.rms < 0.125f * rmsRef) continue;
            double hz = dominant (sg);
            double top = 0; for (auto& pk : sg.pk) if (pk.hz <= 170.0) { top = pk.mag; break; }
            // A BASS is not. On ten renders the thresholds here had never seen, five play a bass guitar or synth and
            // not an 808, and it sits 17 to 33 dB under the kick's tone - below the chords' lowest notes as often as
            // not - so "the strongest other peak" read 4 to 18 per cent of those notes right. What a bass has that
            // a chord tone does not is a harmonic series under it and being the LOWEST thing sounding: each peak
            // up to 260 Hz is scored as itself plus its second, third and fourth harmonics, weighted towards the
            // bottom (100/f), and the best one is the note. Those five records: 9 per cent to 56. Which kind of
            // song it is is not a fine judgement: a dominant low note is found in 67 to 100 per cent of the notes
            // of every 808 song and 4 to 26 per cent of every bass song, across fifteen renders. Where there is
            // an 808 this is not asked at all - a note with no dominant peak there is one sitting on the kick's
            // own pitch, and scoring peaks would only find a chord.
            if (hz <= 0 && domShare < 0.45)
            {
                const double tA = sg.t0 + juce::jmin (0.03, (sg.t1 - sg.t0) / 3), tB = sg.t1;
                const int a0 = juce::jmax (0, (int) (tA * sr)), z0 = juce::jmin ((int) y.size(), (int) (tB * sr)), n0 = z0 - a0;
                auto toneMag = [&] (double f) -> double
                {
                    double best = 0;
                    if (f >= 0.45 * sr || n0 < 40) return best;
                    for (double k : { 0.985, 1.0, 1.015 })
                    {
                        const double om = pi2 * f * k / sr, cr = std::cos (om), ci = std::sin (om);
                        double pr = 1, pim = 0, re = 0, im = 0;
                        for (int i = 0; i < n0; ++i)
                        {
                            const double w = (0.5 - 0.5 * std::cos (pi2 * i / (n0 - 1))) * y[(size_t) (a0 + i)];
                            re += w * pr; im += w * pim; const double t = pr * cr - pim * ci; pim = pr * ci + pim * cr; pr = t;
                        }
                        best = juce::jmax (best, std::sqrt (re * re + im * im));
                    }
                    return best;
                };
                double bestS = 0;
                for (auto& pk : sg.pk)
                {
                    if (isKick (pk.hz) || 20.0 * std::log10 ((pk.mag + 1e-20) / (top + 1e-20)) < -45.0) continue;
                    const double sal = (pk.mag + toneMag (2 * pk.hz) + toneMag (3 * pk.hz) + toneMag (4 * pk.hz)) * (100.0 / pk.hz);
                    if (sal > bestS) { bestS = sal; hz = pk.hz; }
                }
            }
            if (hz <= 0)
            {
                // nothing here but the kick's tone: either a kick on its own, or a note that sits on that very pitch.
                // The run tracker is what knows a sustained pitch from a kick's tail, so it decides.
                if (oldCovers (sg.t0, sg.t1) < 0.3 * (sg.t1 - sg.t0)) continue;
                for (auto& pk : sg.pk) if (pk.hz <= 170.0) { hz = pk.hz; break; }
                if (hz <= 0) continue;
            }
            const double len = sg.t1 - sg.t0;
            hz = refine (sg.t0 + juce::jmax (0.03, juce::jmin (0.15, len - 0.1)), sg.t1, hz);
            SubNote nt; nt.startSec = sg.t0; nt.lengthSec = len; nt.midi = (float) detail::hzToMidi (hz);
            out.push_back (nt);
        }
        if (out.size() < 4) return;
        // ---- a short note lands on a pitch the long notes use ----
        {
            std::map<int, int> c; for (auto& n : out) if (n.lengthSec >= 0.35) ++c[(int) std::lround (n.midi)];
            std::vector<int> P; for (auto& kv : c) if (kv.second >= 2) P.push_back (kv.first);
            for (auto& n : out)
            {
                if (n.lengthSec >= 0.35 || P.empty()) continue;
                const double off = n.lengthSec < 0.28 ? 0.5 : 0.25; double bestD = 1e9; int bq = -1;
                for (int q : P) { const double d = n.midi - q; if (d >= -0.45 && d <= 1.5 && std::abs (d - off) < bestD) { bestD = std::abs (d - off); bq = q; } }
                if (bq >= 0) n.midi = (float) bq;
            }
        }
        // ---- a sixteenth is the note before it, struck again ----
        // A note under 0.12 s is four to seven cycles long with the kick's tone on top of it and its own pitch
        // still falling: of the notes found with the wrong pitch on five renders, 41 of 58 were these, read up to
        // five semitones out. What they are is not in doubt: every one of the 54 written is the pitch of the note
        // before it, in that octave or another. So it takes that pitch, in the octave nearest its own reading.
        for (size_t i = 1; i < out.size(); ++i)
            if (out[i].lengthSec < 0.12 && out[i].startSec - out[i - 1].startSec < 1.0)
                out[i].midi = out[i - 1].midi + 12.0f * (float) std::lround ((out[i].midi - out[i - 1].midi) / 12.0f);
        // a note lasts until the low end has died away, or the next one starts
        for (size_t i = 0; i < out.size(); ++i)
        {
            const double lim = i + 1 < out.size() ? out[i + 1].startSec : total;
            const int blk = juce::jmax (1, (int) (0.05 * sr));
            auto rmsAt = [&] (int a) { double e = 0; int c = 0; for (int q = a; q < a + blk && q < (int) y.size(); ++q) { e += (double) y[(size_t) q] * y[(size_t) q]; ++c; } return c ? std::sqrt (e / c) : 0.0; };
            double pk = 0, end = out[i].startSec + out[i].lengthSec;
            for (int a = (int) (out[i].startSec * sr); a < (int) (lim * sr); a += blk)
            {
                const double v = rmsAt (a); pk = juce::jmax (pk, v);
                end = juce::jmin (lim, (double) (a + blk) / sr);
                if (v < 0.25 * pk) break;
            }
            out[i].lengthSec = juce::jmax (out[i].lengthSec, end - out[i].startSec);
        }
        // what the run tracker found where no kick started a note stays: a line played without kicks, a glide
        for (auto& o : old)
        {
            double c = 0; for (auto& n : out) c += juce::jmax (0.0, juce::jmin (o.startSec + o.lengthSec, n.startSec + n.lengthSec) - juce::jmax (o.startSec, n.startSec));
            if (c < 0.5 * o.lengthSec) out.push_back (o);
            else if (o.glide) for (auto& n : out) if (o.startSec >= n.startSec && o.startSec < n.startSec + n.lengthSec) { n.glide = true; break; }
        }
        std::sort (out.begin(), out.end(), [] (const SubNote& a, const SubNote& b) { return a.startSec < b.startSec; });
        if (std::getenv ("SQ_SUB_DEBUG") != nullptr) std::printf ("     [sub] dominant low note in %.0f %% of notes; kick tone %.1f, %d notes from %d kicks (%d from the run tracker kept)\n", 100.0 * domShare, kickTone, (int) out.size(), (int) kicks.size(), (int) out.size() - (int) segs.size());
        r.sub.swap (out);
    }

    //==========================================================================
    /** Sections from a bar-level self-similarity matrix: novelty peaks on 4-bar boundaries, repeated parts share a letter. */
    inline void findSections (const Frames& f, Result& r)
    {
        r.sections.clear();
        const int nb = (int) r.bars.size() - 1;
        if (nb < 4) { if (nb > 0) r.sections.push_back ({ 0, nb, 'A', "Loop" }); return; }
        auto frameOf = [&] (double t) { return juce::jlimit (0, f.count - 1, (int) std::lround ((t - onsetLag) * analysisRate / hop - (double) fftSize / (2 * hop))); };
        // per-bar feature: chroma (12) + band energies (5, log) + densities (kick / snare / hat onsets)
        std::vector<std::vector<double>> feat ((size_t) nb);
        std::vector<double> barEnergy ((size_t) nb);
        for (int b = 0; b < nb; ++b)
        {
            std::vector<double> v (20, 0.0);
            const int a = frameOf (r.bars[(size_t) b]), z = juce::jmax (a + 1, frameOf (r.bars[(size_t) b + 1]));
            double e = 0;
            for (int i = a; i < z; ++i)
            {
                double cs = 0; for (auto x : f.chroma[(size_t) i]) cs += x;
                if (cs > 1e-9) for (int p = 0; p < 12; ++p) v[(size_t) p] += f.chroma[(size_t) i][(size_t) p] / cs;
                v[12] += f.eKick[(size_t) i]; v[13] += f.eSnare[(size_t) i]; v[14] += f.eHat[(size_t) i]; v[15] += f.eSub[(size_t) i]; v[16] += f.eMid[(size_t) i];
                v[17] += f.fluxKick[(size_t) i]; v[18] += f.fluxSnare[(size_t) i]; v[19] += f.fluxHat[(size_t) i];
                e += f.eAll[(size_t) i];
            }
            const double len = (double) (z - a);
            for (int p = 0; p < 12; ++p) v[(size_t) p] /= len;
            for (int q = 12; q < 20; ++q) v[(size_t) q] = std::log10 (1e-9 + v[(size_t) q] / len) * 0.25;
            feat[(size_t) b] = v; barEnergy[(size_t) b] = 10 * std::log10 (1e-12 + e / len);
        }
        // standardise each dimension
        for (int d = 0; d < 20; ++d)
        {
            double m = 0, s = 0; for (int b = 0; b < nb; ++b) m += feat[(size_t) b][(size_t) d]; m /= nb;
            for (int b = 0; b < nb; ++b) s += std::pow (feat[(size_t) b][(size_t) d] - m, 2); s = std::sqrt (s / nb) + 1e-9;
            for (int b = 0; b < nb; ++b) feat[(size_t) b][(size_t) d] = (feat[(size_t) b][(size_t) d] - m) / s;
        }
        auto sim = [&] (int a, int b) { double dot = 0, na = 0, nbb = 0; for (int d = 0; d < 20; ++d) { dot += feat[(size_t) a][(size_t) d] * feat[(size_t) b][(size_t) d]; na += std::pow (feat[(size_t) a][(size_t) d], 2); nbb += std::pow (feat[(size_t) b][(size_t) d], 2); } return dot / std::sqrt (na * nbb + 1e-12); };
        // novelty with a 4-bar checkerboard kernel
        const int K = 4;
        std::vector<double> nov ((size_t) nb + 1, 0.0);
        for (int c = K; c <= nb - K; ++c)
        {
            double s = 0;
            for (int i = -K; i < K; ++i) for (int j = -K; j < K; ++j) { const double sign = ((i < 0) == (j < 0)) ? 1.0 : -1.0; s += sign * sim (c + i, c + j); }
            nov[(size_t) c] = s;
        }
        std::vector<int> bounds { 0 };
        double nmax = *std::max_element (nov.begin(), nov.end());
        for (int c = K; c <= nb - K; ++c)
        {
            const bool peakHere = nov[(size_t) c] > 0.35 * nmax && nov[(size_t) c] >= nov[(size_t) c - 1] && nov[(size_t) c] >= nov[(size_t) c + 1];
            if (! peakHere) continue;
            // snap to the nearest 4-bar line when within 1 bar (arrangements move in 4s and 8s)
            int snapped = (int) std::lround (c / 4.0) * 4; if (std::abs (snapped - c) > 1) snapped = c;
            if (snapped - bounds.back() >= 4 && nb - snapped >= 2) bounds.push_back (snapped);
        }
        bounds.push_back (nb);
        // letters: a segment similar (mean sim > 0.55) to an earlier one reuses its letter
        std::vector<char> letters;
        auto segSim = [&] (int a0, int a1, int b0, int b1) { double s = 0; int n = 0; const int la = a1 - a0, lb = b1 - b0, l = juce::jmin (la, lb); for (int i = 0; i < l; ++i) { s += sim (a0 + i, b0 + i); ++n; } return n > 0 ? s / n : 0.0; };
        char next = 'A';
        for (size_t i = 0; i + 1 < bounds.size(); ++i)
        {
            char L = 0;
            for (size_t j = 0; j < i; ++j) if (segSim (bounds[j], bounds[j + 1], bounds[i], bounds[i + 1]) > 0.55) { L = letters[j]; break; }
            if (L == 0) L = next++;
            letters.push_back (L);
            Section sec; sec.startBar = bounds[i]; sec.bars = bounds[i + 1] - bounds[i]; sec.letter = L;
            double e = 0; for (int b = bounds[i]; b < bounds[i + 1]; ++b) e += barEnergy[(size_t) b]; sec.energyDb = (float) (e / juce::jmax (1, sec.bars));
            r.sections.push_back (sec);
        }
        // names: the loudest repeated letter is the Hook; first quiet part Intro; last quiet part Outro; other repeated Verse
        std::map<char, int> count; std::map<char, double> energy;
        for (auto& s : r.sections) { count[s.letter]++; energy[s.letter] = juce::jmax (energy.count (s.letter) ? energy[s.letter] : -1e9, (double) s.energyDb); }
        char hook = 0; double he = -1e9;
        for (auto& kv : count) if (energy[kv.first] > he && (kv.second > 1 || count.size() <= 2)) { he = energy[kv.first]; hook = kv.first; }
        double maxE = -1e9; for (auto& s : r.sections) maxE = juce::jmax (maxE, (double) s.energyDb);
        for (size_t i = 0; i < r.sections.size(); ++i)
        {
            auto& s = r.sections[i];
            if (s.letter == hook) s.name = "Hook";
            else if (i == 0 && s.energyDb < maxE - 3) s.name = "Intro";
            else if (i + 1 == r.sections.size() && s.energyDb < maxE - 3) s.name = "Outro";
            else if (count[s.letter] > 1) s.name = "Verse";
            else s.name = "Bridge";
        }
    }

    /** Elements per section from band activity: kick, snare/clap, hats, 808/sub, chords/keys, pad, lead/melody. */
    inline void countElements (const Frames& f, Result& r)
    {
        auto frameOf = [&] (double t) { return juce::jlimit (0, f.count - 1, (int) std::lround ((t - onsetLag) * analysisRate / hop - (double) fftSize / (2 * hop))); };
        float allMax = 0; for (auto v : f.eAll) allMax = juce::jmax (allMax, v);
        for (auto& s : r.sections)
        {
            s.elementList.clear();
            int kick = 0, snare = 0, hat = 0;
            for (int b = s.startBar; b < s.startBar + s.bars && b < (int) r.drums.size(); ++b)
                for (int i = 0; i < 16; ++i) { kick += r.drums[(size_t) b].kick[(size_t) i] > 0; snare += r.drums[(size_t) b].snare[(size_t) i] > 0; hat += r.drums[(size_t) b].hat[(size_t) i] > 0; }
            const double perBar = 1.0 / juce::jmax (1, s.bars);
            if (kick * perBar >= 1.0) s.elementList.add ("kick");
            if (snare * perBar >= 0.8) s.elementList.add ("snare/clap");
            if (hat * perBar >= 3.0) s.elementList.add ("hats");
            const int a = frameOf (r.bars[(size_t) s.startBar]), z = frameOf (r.bars[(size_t) juce::jmin ((int) r.bars.size() - 1, s.startBar + s.bars)]);
            double sub = 0, all = 0, ton = 0, sus = 0, mid = 0;
            for (int i = a; i < z; ++i) { sub += f.eSub[(size_t) i]; all += f.eAll[(size_t) i]; ton += f.tonalness[(size_t) i]; sus += f.sustainMid[(size_t) i]; mid += f.eMid[(size_t) i]; }
            const double n = juce::jmax (1, z - a);
            if (all > 0 && sub / all > 0.25) s.elementList.add ("808/sub");
            if (ton / n > 0.18) s.elementList.add ("chords/keys");
            if (mid > 0 && sus / mid > 0.85) s.elementList.add ("pad");
            if (ton / n > 0.28) s.elementList.add ("lead/melody");
            s.elements = s.elementList.size();
        }
    }

    //==========================================================================
    /** Mix profile from the original-rate stereo: band balance, per-band width, pump depth at the beat period. */
    inline void mixProfile (const float* L, const float* R, int n, double sr, Result& r)
    {
        const int order = 12, N = 1 << order; juce::dsp::FFT fft (order);
        std::vector<float> wm ((size_t) N * 2), ws ((size_t) N * 2), win ((size_t) N);
        for (int i = 0; i < N; ++i) win[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2 * juce::MathConstants<double>::pi * i / (N - 1)));
        const double edges[6] = { 20, 60, 250, 2000, 6000, 11000 };
        std::array<double, 5> band {}; std::array<double, 3> mid3 {}, side3 {};
        double total = 0;
        for (int p = 0; p + N <= n; p += N)
        {
            std::fill (wm.begin(), wm.end(), 0.0f); std::fill (ws.begin(), ws.end(), 0.0f);
            for (int i = 0; i < N; ++i) { const float l = L[p + i], rr = R != nullptr ? R[p + i] : l; wm[(size_t) i] = 0.5f * (l + rr) * win[(size_t) i]; ws[(size_t) i] = 0.5f * (l - rr) * win[(size_t) i]; }
            fft.performFrequencyOnlyForwardTransform (wm.data(), true); fft.performFrequencyOnlyForwardTransform (ws.data(), true);
            for (int b = 1; b <= N / 2; ++b)
            {
                const double hz = b * sr / N, m2 = (double) wm[(size_t) b] * wm[(size_t) b], s2 = (double) ws[(size_t) b] * ws[(size_t) b];
                total += m2 + s2;
                for (int k = 0; k < 5; ++k) if (hz >= edges[k] && hz < edges[k + 1]) band[(size_t) k] += m2 + s2;
                const int w = hz < 150 ? 0 : hz < 2000 ? 1 : 2;
                mid3[(size_t) w] += m2; side3[(size_t) w] += s2;
            }
        }
        for (int k = 0; k < 5; ++k) r.bandDb[(size_t) k] = (float) (10 * std::log10 ((band[(size_t) k] + 1e-12) / (total + 1e-12)));
        r.bandDb[5] = (float) (10 * std::log10 (total + 1e-12));
        for (int w = 0; w < 3; ++w) r.widthBands[(size_t) w] = (float) (side3[(size_t) w] / (mid3[(size_t) w] + 1e-12));
        // pump: 300 Hz - 3 kHz envelope (10 ms), folded on the beat period; depth = max - min of the average shape (dB)
        if (r.bpm > 0)
        {
            juce::IIRFilter hp, lp; hp.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, 300.0)); lp.setCoefficients (juce::IIRCoefficients::makeLowPass (sr, 3000.0));
            std::vector<float> x ((size_t) n); for (int i = 0; i < n; ++i) x[(size_t) i] = 0.5f * (L[i] + (R != nullptr ? R[i] : L[i]));
            hp.processSamples (x.data(), n); lp.processSamples (x.data(), n);
            const int blk = (int) (sr * 0.01); const double period = sr * 60.0 / r.bpm; const int bins = 24;
            // per phase bin, the 30th percentile of the level (dB): drum hits are sparse in each bin and drop out, the
            // sustained parts' ducking stays. Pump = recovered level late in the beat minus the dip just after it.
            std::vector<std::vector<float>> foldDb ((size_t) bins);
            const double t0 = r.beats.empty() ? 0.0 : r.beats.front() * sr;
            for (int p = 0; p + blk < n; p += blk)
            {
                double e = 0; for (int i = 0; i < blk; ++i) e += (double) x[(size_t) (p + i)] * x[(size_t) (p + i)];
                const double ph = std::fmod ((p - t0) / period + 1000.0, 1.0);
                const int bi = juce::jlimit (0, bins - 1, (int) (ph * bins));
                foldDb[(size_t) bi].push_back ((float) (10 * std::log10 (e / blk + 1e-15)));
            }
            std::vector<float> curve ((size_t) bins, -150.0f);
            for (int i = 0; i < bins; ++i) if (! foldDb[(size_t) i].empty()) curve[(size_t) i] = detail::percentile (foldDb[(size_t) i], 0.3f);
            // ducking pulls the level BELOW its usual line once a beat; hits on the grid (hats on every 8th, a kick on
            // every beat) push it ABOVE. So pump = the curve's median minus its lowest bin (phase-free).
            std::vector<float> sorted (curve); std::sort (sorted.begin(), sorted.end());
            const double mx = sorted[sorted.size() / 2], mn = sorted.front();
            r.pumpDb = mx > mn ? (float) (mx - mn) : 0.0f;
        }
    }

    //==========================================================================
    /** The whole analysis. L / R at any rate; R may be null (mono). */
    inline Result analyse (const float* L, const float* R, int n, double sampleRate)
    {
        Result r; r.sampleRate = sampleRate; r.seconds = n / sampleRate;
        if (n < (int) (sampleRate * 4)) { r.error = "Too short to analyse (needs at least 4 seconds)."; return r; }
        std::vector<float> mono ((size_t) n);
        for (int i = 0; i < n; ++i) mono[(size_t) i] = R != nullptr ? 0.5f * (L[i] + R[i]) : L[i];
        auto m22 = detail::resample (mono.data(), n, sampleRate, analysisRate);
        auto f = computeFrames (m22);
        {
            // fine band energies in 64-sample blocks (2.9 ms): the drum grid reads attacks from these (the 93 ms analysis
            // frames smear a kick under a held 808 and a hat into the snare band); the hat band's positive log
            // difference counts rolls
            using C = juce::dsp::IIR::Coefficients<float>;
            auto mk = [] (C::Ptr a, C::Ptr b) { std::array<juce::dsp::IIR::Filter<float>, 2> f; f[0].coefficients = a; f[1].coefficients = b; return f; };
            auto fk = mk (C::makeLowPass (analysisRate, 120.0), C::makeHighPass (analysisRate, 35.0));
            auto fb = mk (C::makeHighPass (analysisRate, 150.0), C::makeLowPass (analysisRate, 400.0));
            auto fs = mk (C::makeHighPass (analysisRate, 1000.0), C::makeLowPass (analysisRate, 5000.0));
            auto fh = mk (C::makeHighPass (analysisRate, 6000.0), C::makeHighPass (analysisRate, 6000.0));
            // the band where a clap or snare actually stands clear of a tuned 808, chords and leads. Found by
            // measuring, on five real renders, which frequencies separate the steps where the backbeat was
            // written from the steps where it was not: 2.7-7.4 kHz separates them at d' = 3.4, the 1-5 kHz
            // snare band does not separate them at all.
            auto fc = mk (C::makeHighPass (analysisRate, 2700.0), C::makeLowPass (analysisRate, 7400.0));
            juce::dsp::IIR::Filter<float> fk2; fk2.coefficients = C::makeLowPass (analysisRate, 120.0);
            const int blk = 64; const int nb = (int) m22.size() / blk;
            f.hatFast.assign ((size_t) juce::jmax (0, nb), 0.0f); f.hatFastRate = analysisRate / blk;
            for (auto* v : { &f.eK, &f.eB, &f.eS, &f.eH, &f.eC }) v->assign ((size_t) juce::jmax (0, nb), 0.0f);
            float prev = 0;
            for (int bI = 0; bI < nb; ++bI)
            {
                double ek = 0, eb = 0, es = 0, eh = 0, ec = 0;
                for (int i = 0; i < blk; ++i)
                {
                    const float x = m22[(size_t) (bI * blk + i)];
                    const float k = fk2.processSample (fk[1].processSample (fk[0].processSample (x)));
                    const float bo = fb[1].processSample (fb[0].processSample (x));
                    const float sn = fs[1].processSample (fs[0].processSample (x));
                    const float hh = fh[1].processSample (fh[0].processSample (x));
                    const float cl = fc[1].processSample (fc[0].processSample (x));
                    ek += k * k; eb += bo * bo; es += sn * sn; eh += hh * hh; ec += cl * cl;
                }
                f.eK[(size_t) bI] = (float) (ek / blk); f.eB[(size_t) bI] = (float) (eb / blk); f.eS[(size_t) bI] = (float) (es / blk); f.eH[(size_t) bI] = (float) (eh / blk); f.eC[(size_t) bI] = (float) (ec / blk);
                const float lv = std::log1p (1.0e4f * (float) (eh / blk));
                f.hatFast[(size_t) bI] = juce::jmax (0.0f, lv - prev); prev = lv;
            }
            // ---- a low band that can actually be asked about an ATTACK ------------------------------------
            // Neither band already here can. The fine kick band is a 3-pole 35-120 Hz filter sampled every
            // 2.9 ms, and at those frequencies its own waveform rides inside a 15 ms window, so a rise measured
            // on it is mostly ripple: it reads about 7.5 dB at a step where a snare is written where this band
            // reads 1.3. Smoothing it to 40 ms removes the ripple and the attack together. The main FFT band is a
            // 93 ms window at 86 frames a second, so a 15 ms window is a fraction of one frame. This is a 23 ms
            // FFT taken every 2.9 ms: short enough in time to see the attack, long enough to be blind to the
            // waveform underneath it. Measured on a garage render, it separates the downbeat's kick click from
            // the clap on 2 and 4 by 3.8 dB, where the smoothed band separates them by 0.5.
            {
                constexpr int loOrder = 9, loN = 1 << loOrder;      // 512 samples at 22.05 kHz = 23 ms, 43 Hz bins
                juce::dsp::FFT lf (loOrder);
                std::vector<float> lw ((size_t) loN), lbuf ((size_t) loN * 2);
                for (int i = 0; i < loN; ++i) lw[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2 * juce::MathConstants<double>::pi * i / (loN - 1)));
                f.eLo.assign ((size_t) juce::jmax (0, nb), 0.0f); f.loBreak.assign ((size_t) juce::jmax (0, nb), 0.0f);
                std::array<std::complex<double>, 6> loPrev {};       // bins 1-3 one block back, then two blocks back
                f.eMidF.assign ((size_t) juce::jmax (0, nb), 0.0f); f.ePresF.assign ((size_t) juce::jmax (0, nb), 0.0f);
                const int m = (int) m22.size();
                for (int bI = 0; bI < nb; ++bI)
                {
                    std::fill (lbuf.begin(), lbuf.end(), 0.0f);
                    const int start = bI * blk - loN / 2;           // centred on the block, so it reads as energy AT t
                    for (int i = 0; i < loN; ++i) { const int j = start + i; if (j >= 0 && j < m) lbuf[(size_t) i] = m22[(size_t) j] * lw[(size_t) i]; }
                    lf.performRealOnlyForwardTransform (lbuf.data(), true);          // re, im interleaved: the phase is wanted too
                    auto pw = [&] (int k) { return (double) lbuf[(size_t) (2 * k)] * lbuf[(size_t) (2 * k)] + (double) lbuf[(size_t) (2 * k + 1)] * lbuf[(size_t) (2 * k + 1)]; };
                    double e = 0; for (int k = 1; k <= 3; ++k) e += pw (k);         // 43, 86, 129 Hz
                    f.eLo[(size_t) bI] = (float) (e / 3.0);
                    double em = 0; for (int k = 6; k <= 23; ++k) em += pw (k);      // 258-990 Hz
                    double ep = 0; for (int k = 63; k <= 171; ++k) ep += pw (k);    // 2.7-7.4 kHz
                    // ---- did the low band simply carry on? ----------------------------------------------------
                    // A level cannot say whether a kick landed under a held 808: the band is already full and
                    // rises 2.8 dB at such a kick, 0.3 at the weakest tenth. But a sustained note is PREDICTABLE -
                    // each bin keeps its size and its phase turns by the same angle every 2.9 ms - and a new strike
                    // is not, however loud what it lands on. This is how far the three bins are from that
                    // prediction (the complex-domain onset measure). Under a snare, where the knock is buried, it
                    // reads a median 13 dB over its own recent level at a kick and 1 to 3 dB where the snare is alone.
                    double dev = 0;
                    for (int k = 1; k <= 3; ++k)
                    {
                        const std::complex<double> x ((double) lbuf[(size_t) (2 * k)], (double) lbuf[(size_t) (2 * k + 1)]);
                        const auto& x1 = loPrev[(size_t) (k - 1)]; const auto& x2 = loPrev[(size_t) (k + 2)];
                        dev += std::abs (x - std::polar (std::abs (x1), 2.0 * std::arg (x1) - std::arg (x2)));
                        loPrev[(size_t) (k + 2)] = x1; loPrev[(size_t) (k - 1)] = x;
                    }
                    f.loBreak[(size_t) bI] = bI >= 2 ? (float) dev : 0.0f;
                    f.eMidF[(size_t) bI] = (float) (em / 18.0); f.ePresF[(size_t) bI] = (float) (ep / 109.0);
                }
            }
            // a 2.9 ms block's energy follows a low note's waveform: average over about one period of the band's lowest
            // frequency (kick 40 ms, body 9 ms), centred, so the envelope is the note's level
            auto smooth = [] (std::vector<float>& v, int w)
            {
                if (w <= 1 || v.empty()) return;
                std::vector<float> o (v.size()); double acc = 0; const int h = w / 2;
                std::vector<double> cs (v.size() + 1, 0.0); for (size_t i = 0; i < v.size(); ++i) cs[i + 1] = cs[i] + v[i];
                for (size_t i = 0; i < v.size(); ++i) { const size_t a = i >= (size_t) h ? i - (size_t) h : 0, b = juce::jmin (v.size(), i + (size_t) (w - h)); o[i] = (float) ((cs[b] - cs[a]) / (double) (b - a)); }
                juce::ignoreUnused (acc); v.swap (o);
            };
            smooth (f.eK, 14); smooth (f.eB, 3);   // kick: 40 ms, longer than a kick-against-808 beating period
        }
        // the onset envelope: broadband flux plus the drum bands (they carry the beat)
        std::vector<float> onset ((size_t) f.count);
        auto norm = [] (const std::vector<float>& v) { float m = 1e-9f; for (auto x : v) m = juce::jmax (m, x); return m; };
        const float a = norm (f.flux), k = norm (f.fluxKick), s = norm (f.fluxSnare), h = norm (f.fluxHat);
        for (int i = 0; i < f.count; ++i) onset[(size_t) i] = f.flux[(size_t) i] / a + f.fluxKick[(size_t) i] / k + f.fluxSnare[(size_t) i] / s + 0.5f * f.fluxHat[(size_t) i] / h;
        estimateTempo (onset, f.frameRate, r);
        trackBeats (onset, f.frameRate, r);
        findDownbeats (f, r);
        estimateKey (f, r);
        trackSub (m22, r);       // before the chords: the 808/sub line is the most reliable bass evidence
        estimateChords (f, r);
        refineKeyWithChords (r);
        transcribeDrums (f, r);
        // ---- a song read at half its tempo ----------------------------------------------------------------------
        // Nothing in the tempo estimate is wrong about 90 for a 180 BPM drum-and-bass beat - the pulse is there at
        // both, and the prior leans to the slower. But the transcript is written on sixteenths, and that song's
        // sixteenths are this grid's thirty-seconds: 197 of its 360 hats fell between the steps and were never
        // written. The evidence is exactly that. Across fifteen renders a hat-like hit sits in 48 per cent of the
        // gaps between sixteenths there and in 0 to 6 per cent on every other song under 100 BPM (faster songs
        // reach 44 per cent from rolls and tails, which is why this is only asked of slow ones). Then the beat is
        // twice as fast: every beat gains one halfway to the next, and everything that works by the bar is done
        // again.
        if (r.bpm > 0 && r.bpm <= 100.0 && r.hatsBetween >= 0.3f && r.beats.size() >= 8)
        {
            std::vector<double> b2;
            for (size_t i = 0; i < r.beats.size(); ++i)
            {
                b2.push_back (r.beats[i]);
                const double half = i + 1 < r.beats.size() ? 0.5 * (r.beats[i + 1] - r.beats[i]) : 0.5 * (r.beats[i] - r.beats[i - 1]);
                if (r.beats[i] + half < r.seconds) b2.push_back (r.beats[i] + half);
            }
            r.beats.swap (b2); r.bpm *= 2.0;
            findDownbeats (f, r);
            estimateChords (f, r);
            refineKeyWithChords (r);
            transcribeDrums (f, r);
        }
        restrikeSub (m22, r);    // after the drums: an 808 starts where its kick does
        findSections (f, r);
        countElements (f, r);
        mixProfile (L, R, n, sampleRate, r);
        r.ok = r.bpm > 0 && ! r.bars.empty();
        if (! r.ok) r.error = "No steady beat found.";
        return r;
    }

    /** Step string for a drum row ("x...x...x...x..."): X strong, x hit, '.' none. */
    inline juce::String stepString (const std::array<float, 16>& row)
    {
        juce::String s; for (auto v : row) s << (v >= 0.7f ? "X" : v > 0.0f ? "x" : "."); return s;
    }

    /** The most common pattern of a row across a range of bars (for the summary). */
    inline juce::String typicalRow (const std::vector<DrumBar>& d, int from, int to, int which)
    {
        std::map<juce::String, int> c;
        for (int b = from; b < to && b < (int) d.size(); ++b) { auto& row = which == 0 ? d[(size_t) b].kick : which == 1 ? d[(size_t) b].snare : d[(size_t) b].hat; c[stepString (row).replace ("X", "x")]++; }
        juce::String best; int bc = 0; for (auto& kv : c) if (kv.second > bc) { bc = kv.second; best = kv.first; }
        return best;
    }
}
