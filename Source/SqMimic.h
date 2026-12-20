#pragma once
// SqMimic.h - Mimic: mouth drums and creatures. Every sound is the modelled mouth of SqVoiceTractDsp.h playing a
// short gesture - a closure let go, a hiss, a thump of voice through nearly shut lips - the way a beatboxer makes
// them. Sixteen drums on the usual drum notes, eight creatures an octave and a half up. A hit sounds when its note
// arrives: the mouth starts in position, so there is nothing to wait for and no latency to report.

#include "SqSwarmChoir.h"
#include "SqMimicPatterns.h"

namespace SqSynth
{
    struct MimicVoice : public VoiceBase
    {
        SqTract::Mouth mouth; int pad = -1; float pan = 0.0f, gain = 1.0f; float tmp[64] = {};
        void prepare (double rate)   { VoiceBase::prepare (rate); mouth.prepare (rate, 1); }
        void begin (int padIndex, int n, float vel, uint32_t seed)
        {
            startBase (n, vel, 0.0f, 0.0f); pad = padIndex;
            mouth.start (SqTract::gesture (padIndex), seed);
        }
        void start (int n, float vel, float, float)   { startBase (n, vel, 0.0f, 0.0f); }      // the scaffolding's own note-on asks for this; Mimic strikes pads through begin()
        void release() override   { VoiceBase::release(); mouth.stop(); }
        inline void render (float* l, float* r, int n)
        {
            const float gl = gain * std::sqrt (0.5f * (1.0f - pan)), gr = gain * std::sqrt (0.5f * (1.0f + pan));
            for (int pos = 0; pos < n; pos += 64)
            {
                const int m = juce::jmin (64, n - pos);
                mouth.control ((float) (m / sr));
                juce::FloatVectorOperations::clear (tmp, m);
                mouth.render (tmp, m);
                for (int i = 0; i < m; ++i) { l[pos + i] += tmp[i] * gl; r[pos + i] += tmp[i] * gr; }
            }
            if (mouth.finished) active = false;
        }
    };

    class SqMimicPlugin : public SynthPluginBase<MimicVoice, 12>
    {
    public:
        static constexpr int numPads = SqTract::numGestures, perPad = 4;
        enum PadParam { pTune, pDecay, pLevel, pPan };
        enum P { padBase = 0, air = numPads * perPad, throat, punch, variation, proximity, presence, squeeze, room, roomSize, width, level, numParams };
        static constexpr const char* xmlTypeName = "sqmMimic";
        static const char* getPluginName()   { return NEEDS_TRANS("Mimic"); }
        juce::String getName() const override { return "Mimic"; }
        juce::String getPluginType() override { return xmlTypeName; }
        juce::String getShortName (int) override { return "Mimic"; }
        juce::String getSelectableDescription() override { return "Mimic mouth drums and creatures"; }

        /** The note each pad answers to: the drums on the usual drum notes, the creatures from C4. */
        static int noteForPad (int pad)
        {
            static const int n[numPads] = { 36, 35, 38, 40, 39, 37, 42, 44, 46, 45, 43, 49, 47, 48, 50, 51, 60, 61, 62, 63, 64, 65, 66, 67 };
            return n[juce::jlimit (0, numPads - 1, pad)];
        }
        static int padForNote (int note)   { for (int i = 0; i < numPads; ++i) if (noteForPad (i) == note) return i; return -1; }
        static juce::String padName (int pad)   { return SqTract::gesture (pad).name; }
        static int pp (int pad, int which)      { return padBase + pad * perPad + which; }

        SqMimicPlugin (te::PluginCreationInfo info) : SynthPluginBase<MimicVoice, 12> (info)
        {
            // the parameter names and ids have to outlive the bank: they are kept here
            std::vector<SqDsp::ParamSpec> specs;
            for (int i = 0; i < numPads; ++i)
            {
                const juce::String nm = padName (i), id = "p" + juce::String (i);
                static const char* suffix[perPad] = { " Tune", " Decay", " Level", " Pan" }; static const char* idSuffix[perPad] = { "tune", "decay", "level", "pan" };
                for (int k = 0; k < perPad; ++k) { names.add (nm + suffix[k]); ids.add (id + idSuffix[k]); }
            }
            for (int i = 0; i < numPads; ++i)
            {
                const int b = i * perPad;
                specs.push_back ({ ids[b].toRawUTF8(), names[b].toRawUTF8(), -12, 12, 0, 1, " st", 1 });
                specs.push_back ({ ids[b + 1].toRawUTF8(), names[b + 1].toRawUTF8(), 25, 300, 100, 0.6f, " %", 0 });
                specs.push_back ({ ids[b + 2].toRawUTF8(), names[b + 2].toRawUTF8(), -24, 12, 0, 1, " dB", 1 });
                specs.push_back ({ ids[b + 3].toRawUTF8(), names[b + 3].toRawUTF8(), -100, 100, defaultPan (i), 1, "", 0 });
            }
            const std::vector<SqDsp::ParamSpec> rest = {
                { "air", "Air", 0, 100, 80, 1, " %", 0 }, { "throat", "Throat", -3, 3, 0, 1, " cm", 1 }, { "punch", "Punch", 0, 200, 100, 1, " %", 0 }, { "variation", "Variation", 0, 100, 25, 1, " %", 0 },
                { "proximity", "Proximity", 0, 12, 6, 1, " dB", 1 }, { "presence", "Presence", -6, 9, 2, 1, " dB", 1 }, { "squeeze", "Squeeze", 0, 100, 35, 1, " %", 0 },
                { "room", "Room", 0, 100, 8, 1, " %", 0 }, { "roomSize", "Room Size", 0, 100, 35, 1, " %", 0 }, { "width", "Width", 0, 200, 100, 1, " %", 0 }, { "level", "Level", -24, 12, 0, 1, " dB", 1 } };
            specs.insert (specs.end(), rest.begin(), rest.end());
            jassert ((int) specs.size() == numParams);
            bank.create (*this, specs);
            own (polyMode, 0); own (glideMode, 0); own (maxPoly, 12); own (quality, 0); defaultQuality = 0;
        }
        ~SqMimicPlugin() override {}
        void resetProps (juce::UndoManager* um) override   { SynthPluginBase::resetProps (um); quality.setValue (0, um); maxPoly.setValue (12, um); }
        static float defaultPan (int pad)
        {
            static const float p[numPads] = { 0, 0, 0, 0, 0, 10, -25, -25, -25, 30, -30, 35, 20, 0, 0, 0, -20, 20, 0, 0, -30, 30, 15, 0 };
            return p[juce::jlimit (0, numPads - 1, pad)];
        }

        //==========================================================================
        void blockStarting() override   { if (transportPlaying && ! wasPlaying) hitCount = 0; wasPlaying = transportPlaying; }      // the same song, the same performance
        void prepared (double rate) override
        {
            for (auto& e : shelf) e.reset(); for (auto& e : pres) e.reset();
            lastShelf = lastPres = -999.0f; masterRate = rate; hitCount = 0; wasPlaying = false; env = 0.0f; auditionOff = 0;
        }
        /** Play a pad from the face or from Claude (heard on the next block; a held sound is let go after 0.4 s). */
        void audition (int pad)   { auditionPad = juce::jlimit (0, numPads - 1, pad); }
        /** Writes `bars` bars of one of the written beats (SqMimicPatterns.h) as a MIDI clip on this plug-in's track, from a
            bar line. startBeat < 0 means the bar the playhead is in. Returns how many notes were written (0 = nothing done). */
        int writeBeat (int style, int bars, double startBeat, bool setTempo)
        {
            auto* t = dynamic_cast<te::AudioTrack*> (getOwnerTrack());
            const auto& ss = MimicPatterns::styles();
            if (t == nullptr || style < 0 || style >= (int) ss.size()) return 0;
            bars = juce::jlimit (1, 64, bars);
            auto* um = &edit.getUndoManager();
            if (setTempo) if (auto* ts = edit.tempoSequence.getTempo (0)) ts->setBpm ((double) ss[(size_t) style].bpm);
            if (startBeat < 0) startBeat = std::floor (edit.tempoSequence.toBeats (edit.getTransport().getPosition()).inBeats() / 4.0) * 4.0;
            const auto t0 = edit.tempoSequence.toTime (te::BeatPosition::fromBeats (startBeat)), t1 = edit.tempoSequence.toTime (te::BeatPosition::fromBeats (startBeat + bars * 4.0));
            auto clip = t->insertMIDIClip (juce::String (ss[(size_t) style].name) + " beat", { t0, t1 }, nullptr);
            if (clip == nullptr) return 0;
            const auto notes = MimicPatterns::build (style, bars);
            for (auto& n : notes) clip->getSequence().addNote (noteForPad (n.pad), te::BeatPosition::fromBeats (n.beat), te::BeatDuration::fromBeats (n.length), n.velocity, 0, um);
            lastBeat = juce::String (ss[(size_t) style].name) + ", " + juce::String (bars) + (bars == 1 ? " bar" : " bars") + " from bar " + juce::String ((int) (startBeat / 4.0) + 1) + ", " + juce::String ((int) notes.size()) + " notes"
                       + (setTempo ? ", tempo set to " + juce::String (ss[(size_t) style].bpm) + " BPM" : ", written for about " + juce::String (ss[(size_t) style].bpm) + " BPM");
            return (int) notes.size();
        }
        juce::String lastBeat;

        // ---------------------------------------------------------------- hearing a beat (2.31)
        struct Heard { double seconds; int pad; float strength; };
        /** Finds the hits in a recording of ONE mouth (or one drum at a time) and says which each is: a kick (most of its
            energy under 150 Hz), a hat (most of it over 5 kHz; an open one if it is still ringing after 150 ms) or a snare
            (everything else). Fixed written rules; two sounds at once are heard as one, hits closer than 110 ms are one
            hit (so thirty-second rolls are lost), and anything under an eighth of the loudest hit is left out. */
        static std::vector<Heard> hearBeat (const float* x, int n, double fs)
        {
            std::vector<Heard> out; const int N = 1024, hop = 256;
            if (x == nullptr || n < N * 4 || fs <= 0) return out;
            juce::dsp::FFT fft (10); std::vector<float> win ((size_t) N), buf ((size_t) N * 2), prev ((size_t) N / 2 + 1, 0.0f), flux;
            for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / (float) N);
            for (int p = 0; p + N <= n; p += hop)
            {
                for (int i = 0; i < N; ++i) buf[(size_t) i] = x[p + i] * win[(size_t) i];
                std::fill (buf.begin() + N, buf.end(), 0.0f); fft.performFrequencyOnlyForwardTransform (buf.data());
                float f = 0; for (int b = 0; b <= N / 2; ++b) { f += juce::jmax (0.0f, buf[(size_t) b] - prev[(size_t) b]); prev[(size_t) b] = buf[(size_t) b]; }
                flux.push_back (flux.empty() ? 0.0f : f);
            }
            if (flux.size() < 8) return out;
            auto sorted = flux; std::sort (sorted.begin(), sorted.end());
            const float top = sorted.back(), thr = sorted[sorted.size() / 2] * 3.0f + 0.05f * top;
            float peakAll = 0; for (int i = 0; i < n; ++i) peakAll = juce::jmax (peakAll, std::abs (x[i]));
            if (top <= 0 || peakAll < 1.0e-4f) return out;
            juce::dsp::FFT big (11); const int M = 2048; std::vector<float> wb ((size_t) M), bb ((size_t) M * 2);
            for (int i = 0; i < M; ++i) wb[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / (float) M);
            juce::dsp::FFT longFft (13); std::vector<float> lb ((size_t) 8192 * 2);
            double lastT = -1.0;
            for (int i = 3; i + 3 < (int) flux.size(); ++i)
            {
                if (flux[(size_t) i] < thr) continue;
                bool isMax = true; for (int k = i - 3; k <= i + 3; ++k) if (flux[(size_t) k] > flux[(size_t) i]) isMax = false;
                if (! isMax) continue;
                // the flux peaks when the sound is fullest; the hit began where its level first left the floor
                const int centre = i * hop + N / 2; float local = 0; for (int k = centre; k < juce::jmin (n, centre + (int) (0.05 * fs)); ++k) local = juce::jmax (local, std::abs (x[k]));
                int start = centre; const int back = juce::jmax (0, centre - (int) (0.12 * fs));
                int quiet = 0; for (int k = centre; k >= back; --k) { if (std::abs (x[k]) > 0.12f * local) { start = k; quiet = 0; } else if (++quiet > (int) (0.004 * fs)) break; }
                const double t = start / fs;
                if (t - lastT < 0.11) continue;                  // a kick's body follows its click by a tenth of a second: that is one hit, not two
                if (local < 0.12f * peakAll) continue;           // the flutter in an open hat's tail is not a hit
                lastT = t;
                if (start + M > n) continue;
                for (int k = 0; k < M; ++k) bb[(size_t) k] = x[start + k] * wb[(size_t) k];
                std::fill (bb.begin() + M, bb.end(), 0.0f); big.performFrequencyOnlyForwardTransform (bb.data());
                double low = 0, high = 0, all = 1.0e-20;
                for (int b = 1; b <= M / 2; ++b) { const double hz = b * fs / M, e = (double) bb[(size_t) b] * bb[(size_t) b]; all += e; if (hz > 5000.0) high += e; }
                // the low end is weighed over 190 ms, because a kick's body arrives after its click
                { const int L = 8192; double allL = 1.0e-20; for (int k = 0; k < L; ++k) lb[(size_t) k] = start + k < n ? x[start + k] * (0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) k / (float) L)) : 0.0f;
                  std::fill (lb.begin() + L, lb.end(), 0.0f); longFft.performFrequencyOnlyForwardTransform (lb.data());
                  for (int b = 1; b <= L / 2; ++b) { const double hz = b * fs / L, e = (double) lb[(size_t) b] * lb[(size_t) b]; allL += e; if (hz < 150.0) low += e; }
                  low = low / allL * all; }
                auto rmsAt = [&] (double a, double b2) { double s2 = 0; int c = 0; for (int k = start + (int) (a * fs); k < juce::jmin (n, start + (int) (b2 * fs)); ++k) { s2 += (double) x[k] * x[k]; ++c; } return std::sqrt (s2 / juce::jmax (1, c)); };
                int pad = 3;                                                             // K Snare
                if (low / all > 0.3) pad = 0;                                            // Deep Kick
                else if (high / all > 0.45) pad = rmsAt (0.15, 0.2) > 0.15 * rmsAt (0.0, 0.05) ? 8 : 6;      // Open Hat or Closed Hat
                out.push_back ({ t, pad, juce::jlimit (0.2f, 1.0f, local / peakAll) });
            }
            return out;
        }
        /** Hears a recording and writes what it heard as a MIDI clip on this plug-in's track. Returns the notes written,
            or -1 with `err` set. `counts` (kick, snare, closed hat, open hat) says what it took the hits for. */
        int writeFromAudio (const juce::File& f, double startBeat, bool quantise, juce::String& err, int counts[4])
        {
            for (int k = 0; k < 4; ++k) counts[k] = 0;
            auto* t = dynamic_cast<te::AudioTrack*> (getOwnerTrack()); if (t == nullptr) { err = "Mimic is not on a track that can hold a MIDI clip"; return -1; }
            if (! f.existsAsFile()) { err = "No file at \"" + f.getFullPathName() + "\""; return -1; }
            juce::AudioFormatManager fm; fm.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
            if (r == nullptr) { err = "\"" + f.getFileName() + "\" is not audio this program can read"; return -1; }
            const int n = (int) juce::jmin ((juce::int64) (r->sampleRate * 300.0), (juce::int64) r->lengthInSamples);
            juce::AudioBuffer<float> b ((int) juce::jmax (1u, r->numChannels), juce::jmax (1, n)); r->read (&b, 0, n, 0, true, true);
            std::vector<float> mono ((size_t) n); for (int i = 0; i < n; ++i) { double s = 0; for (int c = 0; c < b.getNumChannels(); ++c) s += b.getSample (c, i); mono[(size_t) i] = (float) (s / b.getNumChannels()); }
            const auto hits = hearBeat (mono.data(), n, r->sampleRate);
            if (hits.empty()) { err = "No hits found in \"" + f.getFileName() + "\""; return -1; }
            const double bpmNow = edit.tempoSequence.getBpmAt (edit.tempoSequence.toTime (te::BeatPosition::fromBeats (startBeat)));
            const double lengthBeats = std::ceil ((n / r->sampleRate) * bpmNow / 60.0 / 4.0) * 4.0;
            const auto t0 = edit.tempoSequence.toTime (te::BeatPosition::fromBeats (startBeat)), t1 = edit.tempoSequence.toTime (te::BeatPosition::fromBeats (startBeat + lengthBeats));
            auto clip = t->insertMIDIClip ("Heard from " + f.getFileNameWithoutExtension(), { t0, t1 }, nullptr);
            if (clip == nullptr) { err = "Could not create the clip"; return -1; }
            for (auto& h : hits)
            {
                double beat = h.seconds * bpmNow / 60.0; if (quantise) beat = std::round (beat * 4.0) / 4.0;
                if (beat >= lengthBeats) continue;
                clip->getSequence().addNote (noteForPad (h.pad), te::BeatPosition::fromBeats (beat), te::BeatDuration::fromBeats (0.22), juce::jlimit (1, 127, (int) std::lround (127.0f * h.strength)), 0, &edit.getUndoManager());
                ++counts[h.pad == 0 ? 0 : h.pad == 3 ? 1 : h.pad == 6 ? 2 : 3];
            }
            lastBeat = "heard " + juce::String ((int) hits.size()) + " hits in " + f.getFileName() + ": " + juce::String (counts[0]) + " kicks, " + juce::String (counts[1]) + " snares, " + juce::String (counts[2]) + " closed hats, " + juce::String (counts[3]) + " open hats";
            return (int) hits.size();
        }

        // ---------------------------------------------------------------- the step grid (2.31): the bar under the playhead, on this track's own clip
        static int gridPad (int row)      { static const int p[10] = { 0, 1, 2, 3, 5, 6, 8, 9, 10, 13 }; return p[juce::jlimit (0, 9, row)]; }      // kicks, snares, rim, hats, click, pop, throat bass
        static constexpr int gridRows = 10;
        int gridBar() const               { return (int) std::floor (edit.tempoSequence.toBeats (edit.getTransport().getPosition()).inBeats() / 4.0); }
        te::MidiClip* clipAtBar (int bar, bool create)
        {
            auto* t = dynamic_cast<te::AudioTrack*> (getOwnerTrack()); if (t == nullptr) return nullptr;
            const double b0 = bar * 4.0 + 0.001;
            for (auto* c : t->getClips()) if (auto* mc = dynamic_cast<te::MidiClip*> (c))
            { const double s = edit.tempoSequence.toBeats (mc->getPosition().getStart()).inBeats(), e = edit.tempoSequence.toBeats (mc->getPosition().getEnd()).inBeats(); if (b0 >= s && b0 < e) return mc; }
            if (! create) return nullptr;
            const auto t0 = edit.tempoSequence.toTime (te::BeatPosition::fromBeats (bar * 4.0)), t1 = edit.tempoSequence.toTime (te::BeatPosition::fromBeats (bar * 4.0 + 4.0));
            return t->insertMIDIClip ("Mimic steps", { t0, t1 }, nullptr).get();
        }
        te::MidiNote* stepNote (te::MidiClip& mc, int pad, int bar, int step) const
        {
            const double want = bar * 4.0 + step * 0.25 - edit.tempoSequence.toBeats (mc.getPosition().getStart()).inBeats() + mc.getPosition().getOffset().inSeconds() * 0.0;
            for (auto* nt : mc.getSequence().getNotes()) if (nt->getNoteNumber() == noteForPad (pad) && nt->getStartBeat().inBeats() > want - 0.03 && nt->getStartBeat().inBeats() < want + 0.09) return nt;      // a swung step sits a little late
            return nullptr;
        }
        bool stepOn (int pad, int bar, int step)   { if (auto* mc = clipAtBar (bar, false)) return stepNote (*mc, pad, bar, step) != nullptr; return false; }
        /** Puts a hit on a step of the bar, or takes it off. Makes a one-bar clip if the bar has none. */
        bool toggleStep (int pad, int bar, int step)
        {
            auto* mc = clipAtBar (bar, true); if (mc == nullptr) return false;
            auto* um = &edit.getUndoManager();
            if (auto* nt = stepNote (*mc, pad, bar, step)) { mc->getSequence().removeNote (*nt, um); return false; }
            const double at = bar * 4.0 + step * 0.25 - edit.tempoSequence.toBeats (mc->getPosition().getStart()).inBeats();
            mc->getSequence().addNote (noteForPad (pad), te::BeatPosition::fromBeats (at), te::BeatDuration::fromBeats (pad == 13 ? 0.5 : 0.22), 100, 0, um);
            return true;
        }

        void noteOn (int note, float vel) override
        {
            const int pad = padForNote (note); if (pad < 0) return;
            held.removeAllInstancesOf (note); held.add (note);
            strike (pad, note, vel);
        }
        void noteOff (int note) override
        {
            held.removeAllInstancesOf (note);
            for (auto& v : voices) if (v.active && v.note == note && ! v.releasing) v.release();
        }
        void updateChunk (const ModValues&) override
        {
            // (2.44: the song starting is seen in blockStarting(), before the block's notes)
            if (const int a = auditionPad.exchange (-1); a >= 0) { strike (a, noteForPad (a), 0.9f); auditionOff = (int) (0.4 * sr); auditionNote = noteForPad (a); }
            if (auditionOff > 0) { auditionOff -= chunk; if (auditionOff <= 0) for (auto& v : voices) if (v.active && v.note == auditionNote && ! v.releasing) v.release(); }
            const float sh = bank[proximity], pr = bank[presence];
            if (std::abs (sh - lastShelf) > 0.01f) { for (auto& e : shelf) e.lowShelf (masterRate, 120.0, sh); lastShelf = sh; }
            if (std::abs (pr - lastPres) > 0.01f) { for (auto& e : pres) e.peak (masterRate, 3500.0, 0.9, pr); lastPres = pr; }
        }
        void renderMaster (float* l, float* r, int n) override
        {
            // the close microphone: proximity, presence, then a compressor that holds the kit together
            const float amount = bank[squeeze] * 0.01f, ratio = 1.0f + 4.0f * amount, thresh = juce::Decibels::decibelsToGain (-18.0f), makeup = juce::Decibels::decibelsToGain (6.0f * amount);
            const float atk = 1.0f - std::exp (-1.0f / (0.003f * (float) masterRate)), rel = 1.0f - std::exp (-1.0f / (0.09f * (float) masterRate)); float gr = 1.0f;
            for (int i = 0; i < n; ++i)
            {
                float a = pres[0].process (shelf[0].process (l[i])), b = pres[1].process (shelf[1].process (r[i]));
                const float pk = juce::jmax (std::abs (a), std::abs (b)); env += (pk - env) * (pk > env ? atk : rel);
                gr = env > thresh && amount > 0.001f ? std::pow (env / thresh, 1.0f / ratio - 1.0f) : 1.0f;
                l[i] = a * gr * makeup; r[i] = b * gr * makeup;
            }
            reductionDb = juce::Decibels::gainToDecibels (gr, -60.0f);
            reverb.set (bank[roomSize] * 0.01f, 0.4f, 1.0f, bank[room] * 0.01f); reverb.process (l, r, n);
            const float g = juce::Decibels::decibelsToGain (bank[level]), wid = bank[width] * 0.01f;
            for (int i = 0; i < n; ++i) { const float mid = 0.5f * (l[i] + r[i]), side = 0.5f * (l[i] - r[i]) * wid; l[i] = SqTract::softCeiling ((mid + side) * g); r[i] = SqTract::softCeiling ((mid - side) * g); }
        }

        /** For the face. */
        float padLevel (int pad) const      { float lv = 0.0f; for (auto& v : voices) if (v.active && v.pad == pad) lv = juce::jmax (lv, v.mouth.level); return lv; }
        int lastPad() const                 { return lastStruck.load(); }
        float compressionDb() const         { return reductionDb; }
        float mouthCm() const               { const auto* v = newest(); return v != nullptr ? (float) (v->mouth.tract.n * 35000.0 / v->mouth.tract.rate) : 0.0f; }
        int mouthSections() const           { const auto* v = newest(); return v != nullptr ? v->mouth.tract.n : 0; }
        float mouthDiameter (int i) const   { const auto* v = newest(); return v != nullptr ? v->mouth.tract.d[(size_t) juce::jlimit (0, SqTract::maxSections - 1, i)] : 0.0f; }

    private:
        const MimicVoice* newest() const
        {
            const MimicVoice* best = nullptr;
            for (auto& v : voices) if (v.active && (best == nullptr || v.ageCounter > best->ageCounter)) best = &v;
            return best;
        }
        /** What brings each pad to its place in the kit (2.30). Measured: at full strength the raw mouths peaked anywhere from
            -33.5 dBFS (Lip Pop) and -28.3 (Lip Snare) to -3.5 (Monkey); a beat's snare was 18 dB under its kick. Each trim is
            (the level that pad should peak at) minus (what it measured): kicks -10, snares -12, rim -14, hats -16 / -15,
            click -15, pop -13, crash -12, roll -14, throat bass -11, hum and siren -14, every creature -12. */
        static float padTrimDb (int pad)
        {
            static const float measured[numPads] = { -12.5f, -10.2f, -28.3f, -9.9f, -8.9f, -20.9f, -12.0f, -11.7f, -13.2f, -17.4f, -33.5f, -9.1f, -13.1f, -12.1f, -13.7f, -14.4f,
                                                     -13.9f, -11.9f, -8.6f, -10.4f, -12.7f, -5.1f, -3.5f, -9.8f };
            static const float wanted[numPads]   = { -10.0f, -10.0f, -12.0f, -12.0f, -12.0f, -14.0f, -16.0f, -15.0f, -15.0f, -15.0f, -13.0f, -12.0f, -14.0f, -11.0f, -14.0f, -14.0f,
                                                     -12.0f, -12.0f, -12.0f, -12.0f, -12.0f, -12.0f, -12.0f, -12.0f };
            pad = juce::jlimit (0, numPads - 1, pad); return wanted[pad] - measured[pad];
        }
        void strike (int pad, int note, float vel)
        {
            const auto& gest = SqTract::gesture (pad);
            if (gest.chokeGroup > 0) for (auto& v : voices) if (v.active && v.pad >= 0 && SqTract::gesture (v.pad).chokeGroup == gest.chokeGroup) v.mouth.choke();   // a closed hat stops an open one
            auto* v = allocateVoice(); if (v == nullptr) return;
            const int hit = hitCount++; const float var = bank[variation] * 0.01f;
            const float h1 = choirHash (pad, hit, 1), h2 = choirHash (pad, hit, 2), h3 = choirHash (pad, hit, 3);
            auto& m = v->mouth;
            m.tune = bank[pp (pad, pTune)] + 0.35f * var * h1;                              // no two hits are quite the same mouth
            m.decay = bank[pp (pad, pDecay)] * 0.01f * (1.0f + 0.15f * var * h2);
            m.air = juce::jlimit (0.0f, 1.0f, bank[air] * 0.01f * (0.45f + 0.55f * vel) * (1.0f + 0.12f * var * h3));
            m.punch = bank[punch] * 0.01f * (0.5f + 0.5f * vel); m.throat = bank[throat];
            v->gain = juce::Decibels::decibelsToGain (bank[pp (pad, pLevel)] + padTrimDb (pad)) * (0.35f + 0.65f * vel); v->pan = bank[pp (pad, pPan)] * 0.01f;
            v->begin (pad, note, vel, (uint32_t) (7919 * (pad + 1) + 104729 * (hit + 1)));
            lastStruck = pad; lastNoteNumber = note;
        }
        juce::StringArray names, ids;
        std::atomic<int> auditionPad { -1 }, lastStruck { -1 };
        int hitCount = 0, auditionOff = 0, auditionNote = -1; bool wasPlaying = false;
        SqTract::Biquad shelf[2], pres[2]; float lastShelf = -999.0f, lastPres = -999.0f, env = 0.0f, reductionDb = 0.0f; double masterRate = 48000.0;
    };
}
