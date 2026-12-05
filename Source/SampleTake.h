#pragma once
// Squelchmoth 1.90 - taking a sample.
//
// One call turns "two bars from 1:14 of that record, just the keys, fitted to my session" into a finished WAV:
//
//   1. the region is chosen - by seconds, or by BAR of the SOURCE when the Reference Library has measured its bar lines
//   2. one part only, if asked (vocals / drums / bass / other / instrumental / acapella) - Prism Split on that region alone
//   3. fitted to the session - time stretched from the source's tempo to the session's, pitched to the session's key
//   4. tidied - short fades at both ends, optional normalise, written at the session's own sample rate
//   5. optionally chopped into slices, on the grid or at its own hits
//
// Stretching is MoltDsp (Signalsmith Stretch), already tested in Molt. The arithmetic here is ours and known-answer
// tested: a 2-bar loop measured at 90 BPM, fitted to 140, comes out exactly 2 bars long at 140.
//
// THE SAMPLES ARE HIS. Squelchmoth reads what is already on his computer; nothing is fetched, shipped or kept by the
// product. Clearing a sample for release is the user's business and the tool says so once, in the answer.

#include <JuceHeader.h>
#include "RefLibrary.h"
#include "MoltDsp.h"
#include "PrismSplit.h"
#include "Tasks.h"

namespace SampleTake
{
    struct Request
    {
        juce::File source;
        double startSec = 0;            // where in the source
        int startBar = -1;              // ... or which bar of the source (needs its measurement)
        double lengthSec = 0;           // how much
        double bars = 0;                // ... or how many bars of the source
        juce::String stem;              // "", vocals, drums, bass, other, guitar, piano, instrumental, acapella
        bool studioStem = true;         // use the neural separator when it is installed
        bool fitTempo = true; double toBpm = 0;        // 0 = leave the tempo alone
        bool fitKey = false;  int toKeyRoot = -1; bool toMinor = false;
        double extraSemitones = 0;
        bool normalise = true; double peakDb = -1.0;
        double fadeMs = 5.0;
        double destRate = 0;            // 0 = keep the source's rate
        juce::File destFolder; juce::String name;
        int chop = 0;                   // 0 = one file; N = also cut it into N equal slices; -1 = at its own hits
    };

    struct Result
    {
        bool ok = false; juce::String error, what;
        juce::File file; std::vector<juce::File> slices;
        double sourceBpm = 0, outBpm = 0, seconds = 0, timeRatio = 1.0, semitones = 0;
        juce::String sourceKey, outKey;
        int outBars = 0;
    };

    /** The shortest way from one key root to another, in semitones (-6..+5): never transpose a sample by 11. */
    inline int shortestShift (int from, int to)
    {
        int d = (((to - from) % 12) + 12) % 12;
        return d > 6 ? d - 12 : d;
    }

    inline juce::File samplesFolder (const juce::File& sessionFile)
    {
        juce::File base = sessionFile.existsAsFile() ? sessionFile.getParentDirectory()
                                                     : juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Squelchmoth");
        auto f = base.getChildFile ("Samples"); f.createDirectory(); return f;
    }

    inline bool writeWav (const juce::File& f, const juce::AudioBuffer<float>& b, double rate, juce::String& err)
    {
        f.getParentDirectory().createDirectory(); f.deleteFile();
        juce::WavAudioFormat wav;
        auto os = f.createOutputStream();
        if (os == nullptr) { err = "Couldn't write " + f.getFullPathName(); return false; }
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), rate, (unsigned int) juce::jmax (1, b.getNumChannels()), 24, {}, 0));
        if (w == nullptr) { err = "Couldn't write a WAV to " + f.getFullPathName(); return false; }
        os.release();
        return w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }

    /** Reads a region of a file into a buffer at its own rate. */
    inline bool readRegion (const juce::File& f, double startSec, double lengthSec, juce::AudioBuffer<float>& out, double& rate, juce::String& err)
    {
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (f));
        if (rd == nullptr || rd->lengthInSamples <= 0) { err = "Couldn't read " + f.getFileName() + " (WAV, AIFF, FLAC, MP3 or OGG)."; return false; }
        rate = rd->sampleRate;
        const juce::int64 s0 = juce::jlimit ((juce::int64) 0, rd->lengthInSamples, (juce::int64) std::llround (startSec * rate));
        juce::int64 n = rd->lengthInSamples - s0;
        if (lengthSec > 0) n = juce::jmin (n, (juce::int64) std::llround (lengthSec * rate));
        if (n <= 0) { err = "That moment is past the end of " + f.getFileName() + " (it is " + juce::String (rd->lengthInSamples / juce::jmax (1.0, rate), 1) + " s long)."; return false; }
        const int nch = juce::jlimit (1, 2, (int) rd->numChannels);
        out.setSize (nch, (int) n, false, false, true); out.clear();
        rd->read (&out, 0, (int) n, s0, true, nch > 1);
        return true;
    }

    /** Linear-phase-free resample of one channel (the Reference DSP's own windowed-sinc). */
    inline juce::AudioBuffer<float> resample (const juce::AudioBuffer<float>& in, double from, double to)
    {
        if (std::abs (from - to) < 1.0 || from <= 0 || to <= 0) return in;
        const int nch = in.getNumChannels();
        std::vector<std::vector<float>> ch ((size_t) nch);
        int n = 0;
        for (int c = 0; c < nch; ++c) { ch[(size_t) c] = SqRef::detail::resample (in.getReadPointer (c), in.getNumSamples(), from, to); n = juce::jmax (n, (int) ch[(size_t) c].size()); }
        juce::AudioBuffer<float> out (nch, juce::jmax (1, n)); out.clear();
        for (int c = 0; c < nch; ++c) out.copyFrom (c, 0, ch[(size_t) c].data(), (int) ch[(size_t) c].size());
        return out;
    }

    /** The fades go on FIRST and the level is set after them, so the finished sample really does peak where it was
        asked to: a chop whose loudest moment is its own first transient would otherwise come out quieter than asked. */
    inline void fadeAndNormalise (juce::AudioBuffer<float>& b, double rate, double fadeMs, bool normalise, double peakDb)
    {
        const int n = b.getNumSamples(); if (n <= 0) return;
        const int f = juce::jlimit (0, n / 2, (int) std::llround (fadeMs * 0.001 * rate));
        if (f > 1) { b.applyGainRamp (0, f, 0.0f, 1.0f); b.applyGainRamp (n - f, f, 1.0f, 0.0f); }
        if (normalise)
        {
            float peak = 0; for (int c = 0; c < b.getNumChannels(); ++c) peak = juce::jmax (peak, b.getMagnitude (c, 0, n));
            if (peak > 1.0e-6f) b.applyGain ((float) (juce::Decibels::decibelsToGain (peakDb) / peak));
        }
    }

    /** Separates one part out of a region. Returns the file holding that part alone. */
    inline bool isolate (const juce::File& source, double startSec, double lengthSec, const juce::String& stem, bool studio,
                         const juce::File& workFolder, juce::File& out, juce::String& err)
    {
        const auto want = stem.trim().toLowerCase();
        PrismSplit::Job j;
        j.source = source; j.folder = workFolder; j.startSec = startSec; j.lengthSec = lengthSec;
        j.label = "take"; j.studio = studio && PrismSplit::StudioPack::installed();
        j.wantMinus = want == "instrumental" || want == "acapella" || want == "vocals";
        j.numStems = (want == "guitar" || want == "piano") && PrismSplit::StudioPack::installed6() ? 6 : 4;
        if ((want == "guitar" || want == "piano") && j.numStems != 6) { err = "The " + want + " part needs the 6-stem Studio model (separate action install_studio stems 6)."; return false; }
        PrismSplit::run (j);
        if (j.error.isNotEmpty()) { err = j.error; return false; }
        if (want == "instrumental") { out = j.instrumental; }
        else if (want == "acapella") { out = j.acapella; }
        else
        {
            int idx = -1;
            for (int s = 0; s < j.numStems; ++s) if (want.equalsIgnoreCase (PrismSplit::stemNames6[s])) idx = s;
            if (idx < 0) { err = "No part called '" + stem + "'. The parts are vocals, drums, bass, other" + juce::String (j.numStems == 6 ? ", guitar, piano" : "") + ", instrumental and acapella."; return false; }
            out = j.stems[(size_t) idx];
        }
        if (! out.existsAsFile()) { err = "The separator did not write " + want + "."; return false; }
        return true;
    }

    /** Where a bar of the source begins, and how long a stretch of its bars lasts. */
    inline bool regionFromBars (const RefLib::Entry& e, int startBar, double bars, double& startSec, double& lengthSec, juce::String& err)
    {
        if (e.bars.size() < 2) { err = "Squelchmoth has not found the bar lines of " + e.name + " (so ask for a moment in seconds instead)."; return false; }
        const int n = (int) e.bars.size();
        if (startBar < 1 || startBar > n) { err = "That file has " + juce::String (n) + " bars; bar " + juce::String (startBar) + " is outside it."; return false; }
        startSec = e.bars[(size_t) (startBar - 1)];
        if (bars <= 0) { lengthSec = 0; return true; }
        const int endBar = startBar - 1 + (int) std::ceil (bars);
        const double barLen = e.barSeconds() > 0 ? e.barSeconds() : (e.bars[1] - e.bars[0]);
        lengthSec = endBar < n ? (e.bars[(size_t) endBar] - startSec) * (bars / juce::jmax (1.0, std::ceil (bars))) : bars * barLen;
        return true;
    }

    //==========================================================================
    inline Result take (Request r)
    {
        Result res;
        if (! r.source.existsAsFile()) { res.error = "No file at " + r.source.getFullPathName(); return res; }
        const auto known = RefLib::Index::get().find (r.source);

        // 1. the region
        if (r.startBar > 0 || r.bars > 0)
        {
            if (! known) { res.error = "To ask for bars of " + r.source.getFileName() + ", Squelchmoth must measure it first (library action measure, or add its folder and scan)."; return res; }
            double s = r.startSec, l = r.lengthSec;
            if (! regionFromBars (*known, r.startBar > 0 ? r.startBar : 1, r.bars, s, l, res.error)) return res;
            r.startSec = s; if (l > 0) r.lengthSec = l;
        }
        if (r.lengthSec <= 0) r.lengthSec = 8.0;
        res.sourceBpm = known ? known->bpm : 0.0;
        if (known) res.sourceKey = known->keyName;

        // 2. one part only
        juce::File readFrom = r.source; double readStart = r.startSec, readLen = r.lengthSec;
        juce::File workFolder;
        if (r.stem.isNotEmpty())
        {
            workFolder = RefLib::folder().getChildFile ("take-" + juce::String (juce::Random::getSystemRandom().nextInt (1000000)));
            juce::String err;
            juce::File part;
            if (! isolate (r.source, r.startSec, r.lengthSec, r.stem, r.studioStem, workFolder, part, err)) { workFolder.deleteRecursively(); res.error = err; return res; }
            readFrom = part; readStart = 0; readLen = 0;      // the separated file IS the region
        }

        // 3. read it
        juce::AudioBuffer<float> buf; double rate = 44100; juce::String err;
        if (! readRegion (readFrom, readStart, readLen, buf, rate, err)) { if (workFolder != juce::File()) workFolder.deleteRecursively(); res.error = err; return res; }

        // 4. fit it
        double ratio = 1.0;
        if (r.fitTempo && r.toBpm > 0 && res.sourceBpm > 0)
        {
            // OURS: fit the measured tempo straight to the session's, so the bars line up as asked. Only read the
            // source as half or double time when the plain stretch would be extreme (past 1.6x either way) - that is
            // the case a 70 BPM loop in a 140 BPM session really is, where doubling makes the stretch disappear.
            const double plain = res.sourceBpm / r.toBpm;
            double best = plain;
            if (plain > 1.6 || plain < 1.0 / 1.6)
                for (double m : { 0.5, 2.0 })
                {
                    const double c = res.sourceBpm * m / r.toBpm;
                    if (std::abs (std::log (c)) < std::abs (std::log (best))) best = c;
                }
            ratio = best;
            res.outBpm = r.toBpm;
        }
        double semis = r.extraSemitones;
        if (r.fitKey && r.toKeyRoot >= 0 && known && known->keyConfidence > 0.0f)
        {
            semis += shortestShift (known->keyRoot, r.toKeyRoot);
            res.outKey = RefLib::noteNames (r.toKeyRoot, r.toMinor);
        }
        res.timeRatio = ratio; res.semitones = semis;
        if (std::abs (ratio - 1.0) > 1.0e-6 || std::abs (semis) > 1.0e-6)
        {
            MoltDsp::Params p; p.timeRatio = ratio; p.semitones = semis; p.type = 0; p.sensitivity = 50.0;
            juce::AudioBuffer<float> out;
            const int outLen = juce::jmax (1, (int) std::llround (buf.getNumSamples() * ratio));
            MoltDsp::stretchExact (buf, 0, buf.getNumSamples(), rate, p, false, out, outLen);
            buf = std::move (out);
        }
        const double destRate = r.destRate > 0 ? r.destRate : rate;
        if (std::abs (destRate - rate) > 1.0) { buf = resample (buf, rate, destRate); rate = destRate; }
        fadeAndNormalise (buf, rate, r.fadeMs, r.normalise, r.peakDb);
        res.seconds = buf.getNumSamples() / juce::jmax (1.0, rate);
        if (res.outBpm > 0) res.outBars = juce::roundToInt (res.seconds / (240.0 / res.outBpm));

        // 5. write
        auto name = r.name.isNotEmpty() ? r.name : r.source.getFileNameWithoutExtension().substring (0, 40)
                                                   + (r.stem.isNotEmpty() ? " " + r.stem : juce::String())
                                                   + " " + juce::String (juce::roundToInt (r.startSec)) + "s";
        name = juce::File::createLegalFileName (name);
        auto dest = (r.destFolder != juce::File() ? r.destFolder : RefLib::folder().getChildFile ("Samples"));
        dest.createDirectory();
        res.file = dest.getNonexistentChildFile (name, ".wav", false);
        if (! writeWav (res.file, buf, rate, err)) { if (workFolder != juce::File()) workFolder.deleteRecursively(); res.error = err; return res; }

        // 6. chop
        if (r.chop != 0 && buf.getNumSamples() > 1000)
        {
            std::vector<int> cuts;
            if (r.chop > 0) { for (int i = 0; i < r.chop; ++i) cuts.push_back ((int) ((juce::int64) i * buf.getNumSamples() / r.chop)); }
            else { cuts = MoltDsp::findOnsets (buf, rate, 60.0, (int) (rate * 0.05)); if (cuts.empty() || cuts[0] > 0) cuts.insert (cuts.begin(), 0); }
            for (size_t i = 0; i < cuts.size() && i < 128; ++i)
            {
                const int a = cuts[i], b = (i + 1 < cuts.size() ? cuts[i + 1] : buf.getNumSamples());
                if (b - a < 64) continue;
                juce::AudioBuffer<float> s (buf.getNumChannels(), b - a);
                for (int c = 0; c < buf.getNumChannels(); ++c) s.copyFrom (c, 0, buf, c, a, b - a);
                fadeAndNormalise (s, rate, juce::jmin (r.fadeMs, 3.0), false, 0.0);
                auto sf = dest.getNonexistentChildFile (name + " " + juce::String ((int) i + 1).paddedLeft ('0', 2), ".wav", false);
                if (writeWav (sf, s, rate, err)) res.slices.push_back (sf);
            }
        }

        if (workFolder != juce::File()) workFolder.deleteRecursively();
        res.ok = true;

        juce::String w;
        w << "Took " << juce::String (res.seconds, 2) << " s";
        if (res.outBars > 0) w << " (" << res.outBars << " bar" << (res.outBars == 1 ? "" : "s") << ")";
        w << " from " << r.source.getFileName() << " at " << juce::String (r.startSec, 2) << " s";
        if (r.stem.isNotEmpty()) w << ", " << r.stem.toLowerCase() << " only";
        if (std::abs (ratio - 1.0) > 1.0e-6) w << "; fitted " << juce::String (res.sourceBpm, 1) << " -> " << juce::String (res.outBpm, 1) << " BPM";
        if (std::abs (semis) > 1.0e-6) w << "; pitched " << (semis > 0 ? "+" : "") << juce::String (semis, 2) << " semitones";
        if (! res.slices.empty()) w << "; chopped into " << (int) res.slices.size() << " slices";
        res.what = w;
        return res;
    }
}
