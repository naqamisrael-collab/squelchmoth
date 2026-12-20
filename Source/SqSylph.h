#pragma once
// SqSylph.h - Sylph: one singer made from a modelled throat and mouth (SqVoiceTractDsp.h). Type the words; each
// note sings the next syllable. With no words it sings the vowel on the dial. On the shared synth scaffolding
// (SqSynthCore.h: MIDI, legato, glide, HD, the FX), so it behaves in the rack like every other instrument.

#include "SqSynths2.h"
#include "SqVoiceTractDsp.h"

namespace SqSynth
{
    /** The pronouncing dictionary (Resources/voice/sqdict.bin.gz, packed by scripts/make_dict.py): unpacked once, on the
        message thread, the first time a Sylph is made; looked up by binary search. */
    struct SylphDictionary
    {
        static juce::MemoryBlock& blob()   { static juce::MemoryBlock b; return b; }
        static int wordCount()             { return blob().getSize() >= 4 ? (int) juce::ByteOrder::littleEndianInt (blob().getData()) : 0; }
        static void load()
        {
            if (blob().getSize() > 0) return;
            int size = 0;
            if (auto* data = BinaryData::getNamedResource ("sqdict_bin_gz", size))
            {
                juce::MemoryInputStream in (data, (size_t) size, false);
                juce::GZIPDecompressorInputStream gz (&in, false, juce::GZIPDecompressorInputStream::gzipFormat);
                gz.readIntoMemoryBlock (blob());
            }
            if (wordCount() > 0) SqTract::dictionary() = &lookup;
        }
        static bool lookup (const std::string& word, std::vector<SqTract::Ph>& out, std::vector<uint8_t>* stress)
        {
            const auto* base = static_cast<const juce::uint8*> (blob().getData()); const int n = wordCount();
            int lo = 0, hi = n - 1;
            while (lo <= hi)
            {
                const int mid = (lo + hi) / 2; const auto* e = base + juce::ByteOrder::littleEndianInt (base + 4 + 4 * mid);
                const int c = std::strcmp (word.c_str(), reinterpret_cast<const char*> (e));
                if (c == 0) { e += std::strlen (reinterpret_cast<const char*> (e)) + 1; while (*e != 0xff) { out.push_back ((SqTract::Ph) (*e & 0x3f)); if (stress != nullptr) stress->push_back ((uint8_t) (*e >> 6)); ++e; } return true; }
                if (c < 0) hi = mid - 1; else lo = mid + 1;
            }
            return false;
        }
    };

    struct SylphVoice : public VoiceBase
    {
        SqTract::Singer singer;
        SqTract::Syl next;                      // set by the plug-in just before start
        float cm = 16.5f; bool fresh = true;
        float accentSt = 0.0f, accentNow = 0.0f;      // semitones a stressed or spoken syllable sits above the note (2.29)
        float tmp[128] = {};

        void prepare (double rate)   { VoiceBase::prepare (rate); singer.prepare (rate, cm, 0x5eed1234u); fresh = true; }
        void start (int n, float vel, float glideSecs, float fromHz)
        {
            startBase (n, vel, glideSecs, fromHz);
            if (std::abs (singer.lengthCm - cm) > 0.05f || singer.finished) { singer.prepare (sr, cm, 0x5eed1234u); }
            singer.start (next, hz, false);
        }
        /** The next syllable on a note that joins the one before (legato). */
        void slur (int n, float glideSecs)   { retarget (n, glideSecs); releasing = false; singer.start (next, hz, true); }
        void release() override              { VoiceBase::release(); singer.stop(); }
        void kill() override                 { VoiceBase::kill(); singer.prepare (sr, cm, 0x5eed1234u); }
        inline void render (float* l, float* r, int n)
        {
            accentNow += (accentSt - accentNow) * 0.04f;
            singer.setPitch (chunkFrequency (bend) * std::pow (2.0, (double) accentNow / 12.0));
            for (int pos = 0; pos < n; pos += 64)
            {
                const int m = juce::jmin (64, n - pos);
                singer.control ((float) (m / sr));
                juce::FloatVectorOperations::clear (tmp, m);
                singer.render (tmp, m);
                for (int i = 0; i < m; ++i) { l[pos + i] += tmp[i]; r[pos + i] += tmp[i]; }
            }
            if (singer.finished) active = false;
        }
    };

    class SqSylphPlugin : public SynthPluginBase<SylphVoice, 1>
    {
    public:
        enum P { size, air, effort, movement, bright, breath, rough, fry, ring, nasal, vowel, glide, vibRate, vibDepth, vibDelay, scoop, drift,
                 attack, release, consonants, speed, velSens, doubleMix, fxDelay, fxDelayTime, fxDelayFb, fxReverb, fxSize, width, level, flow, flowRate, flowGate, flowAccent, numParams };
        static constexpr const char* xmlTypeName = "sqmSylph";
        static const char* getPluginName()   { return NEEDS_TRANS("Sylph"); }
        juce::String getName() const override { return "Sylph"; }
        juce::String getPluginType() override { return xmlTypeName; }
        juce::String getShortName (int) override { return "Sylph"; }
        juce::String getSelectableDescription() override { return "Sylph singing voice"; }

        /** The words the "Words" presets load (a preset names one by its place here). */
        static juce::StringArray wordSets()   { return { "hello world", "la la la la", "ooh ~ ah ~", "daisy daisy give me your answer do", "hallelujah hallelujah", "ah ~ men ~",
                                                         "ta ka ta ka ta ka ta ka", "one two three four five six seven eight",
                                                         "hello, how are you today? i am a voice made of air.", "welcome to the show. tonight, we begin." }; }
        // ---- Flow (2.28): one held note runs through the words on a tempo grid
        static juce::StringArray flowNames()       { return { "SING", "FLOW", "SPEAK" }; }
        static juce::StringArray flowRateNames()   { return { "1/4", "1/8", "1/8 T", "1/16", "1/16 T", "1/32" }; }
        static double flowBeats (int i)            { static const double b[] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 }; return b[juce::jlimit (0, 5, i)]; }
        static juce::StringArray vowelNames()   { return { "AH (father)", "A (cat)", "UH (cup)", "AW (law)", "EH (bed)", "ER (bird)", "AY (day)", "IH (sit)", "EE (see)", "OH (go)", "U (book)", "OO (blue)" }; }
        static SqTract::Ph vowelPh (int i)
        {
            static const SqTract::Ph v[] = { SqTract::AA, SqTract::AE, SqTract::AH, SqTract::AO, SqTract::EH, SqTract::ER, SqTract::EY, SqTract::IH, SqTract::IY, SqTract::OW, SqTract::UH, SqTract::UW };
            return v[juce::jlimit (0, 11, i)];
        }

        SqSylphPlugin (te::PluginCreationInfo info) : SynthPluginBase<SylphVoice, 1> (info)
        {
            const std::vector<SqDsp::ParamSpec> specs = {
                { "size", "Size", 10.5f, 19.5f, 16.5f, 1, " cm", 1 }, { "air", "Air", 0, 100, 60, 1, " %", 0 }, { "effort", "Effort", 0, 100, 45, 1, " %", 0 }, { "movement", "Movement", 0, 150, 100, 1, " %", 0 },
                { "bright", "Bright", -12, 12, 0, 1, " dB", 1 }, { "breath", "Breath", 0, 100, 15, 1, " %", 0 }, { "rough", "Rough", 0, 100, 0, 1, " %", 0 }, { "fry", "Fry", 0, 100, 0, 1, " %", 0 },
                { "ring", "Ring", 0, 100, 20, 1, " %", 0 }, { "nasal", "Nasal", 0, 100, 10, 1, " %", 0 }, { "vowel", "Vowel", 0, 11, 0, 1, "", 0 }, { "glide", "Glide", 0, 2000, 60, 0.4f, " ms", 0 },
                { "vibRate", "Vibrato Rate", 3, 8, 5.6f, 1, " Hz", 1 }, { "vibDepth", "Vibrato Depth", 0, 200, 35, 0.6f, " ct", 0 }, { "vibDelay", "Vibrato Delay", 0, 2000, 350, 0.6f, " ms", 0 },
                { "scoop", "Scoop", 0, 300, 40, 0.6f, " ct", 0 }, { "drift", "Drift", 0, 30, 6, 1, " ct", 0 }, { "attack", "Attack", 1, 2000, 25, 0.35f, " ms", 0 }, { "release", "Release", 5, 4000, 180, 0.35f, " ms", 0 },
                { "consonants", "Consonants", 0, 200, 100, 1, " %", 0 }, { "speed", "Articulation", 50, 200, 100, 1, " %", 0 }, { "velSens", "Velocity", 0, 100, 50, 1, " %", 0 },
                { "doubleMix", "Double", 0, 100, 0, 1, " %", 0 }, { "fxDelay", "Delay", 0, 100, 0, 1, " %", 0 }, { "fxDelayTime", "Delay Time", 0.125f, 2, 0.5f, 1, " beats", 3 }, { "fxDelayFb", "Delay FB", 0, 95, 35, 1, " %", 0 },
                { "fxReverb", "Reverb", 0, 100, 18, 1, " %", 0 }, { "fxSize", "Reverb Size", 0, 100, 55, 1, " %", 0 }, { "width", "Width", 0, 200, 100, 1, " %", 0 }, { "level", "Level", -24, 12, -4, 1, " dB", 1 },      // -4 (2.32): at 0 a sung line peaked within 1 dB of full scale and a leaned-on word reached the ceiling
                { "flow", "Flow", 0, 2, 0, 1, "", 0 }, { "flowRate", "Flow Rate", 0, 5, 3, 1, "", 0 }, { "flowGate", "Flow Gate", 20, 100, 100, 1, " %", 0 },
                { "flowAccent", "Flow Accent", 0, 100, 60, 1, " %", 0 } };
            jassert ((int) specs.size() == numParams);
            bank.create (*this, specs);
            SylphDictionary::load();
            lyrics.referTo (state, "lyrics", getUndoManager(), juce::String());
            poll.owner = this; poll.startTimer (300);
            own (polyMode, 2); own (glideMode, 2); own (maxPoly, 1); own (quality, 0); defaultQuality = 0;      // the tract already runs at twice the rate
            parseLyrics();
        }
        ~SqSylphPlugin() override   { poll.stopTimer(); }
        void resetProps (juce::UndoManager* um) override   { SynthPluginBase::resetProps (um); polyMode.setValue (2, um); glideMode.setValue (2, um); maxPoly.setValue (1, um); quality.setValue (0, um); }

        //==========================================================================
        // The words
        juce::CachedValue<juce::String> lyrics;
        void setLyrics (const juce::String& text)   { lyrics.setValue (text, getUndoManager()); parseLyrics(); }
        juce::String getLyrics() const              { return lyrics.get(); }
        void restartLyrics()                        { lyricPos = 0; }
        int lyricPosition() const                   { return lyricPos.load(); }
        int syllableCount() const                   { const juce::SpinLock::ScopedLockType sl (lock); return (int) syllables.size(); }
        /** The syllables as text, e.g. "HH AX | L OW", for the display and for Claude. */
        juce::String describeSyllables() const
        {
            const juce::SpinLock::ScopedLockType sl (lock); juce::StringArray parts;
            for (auto& s : syllables)
            {
                if (s.text == "~") { parts.add ("~"); continue; }
                juce::String t; for (auto p : s.onset) t << SqTract::phName (p) << " "; t << SqTract::phName (s.vowel); for (auto p : s.coda) t << " " << SqTract::phName (p);
                parts.add (t);
            }
            return parts.joinIntoString (" | ");
        }
        /** Each syllable's stress (1 main, 2 lesser, 0 none), with a slash after the last syllable of a phrase: "0 1 0 / 1". */
        juce::String describeStress() const
        {
            const juce::SpinLock::ScopedLockType sl (lock); juce::String t;
            for (auto& s : syllables) { t << (t.isEmpty() ? "" : " ") << s.stress; if (s.phraseEnd && s.question) t << " ?"; else if (s.phraseEnd && &s != &syllables.back()) t << " /"; }
            return t;
        }
        void valueTreePropertyChanged (juce::ValueTree& v, const juce::Identifier& id) override
        {
            SynthPluginBase::valueTreePropertyChanged (v, id);
            if (v == state && id == juce::Identifier ("lyrics")) { lyrics.forceUpdateOfCachedValue(); parseLyrics(); }
        }
        void restorePluginStateFromValueTree (const juce::ValueTree& v) override
        {
            SynthPluginBase::restorePluginStateFromValueTree (v);
            if (v.hasProperty ("lyrics")) lyrics.setValue (v.getProperty ("lyrics").toString(), nullptr);
            parseLyrics();
        }

        //==========================================================================
        // Which syllable a note sings. While the song plays, a note in a clip sings the syllable of its own place in the
        // track - the count of notes before it - so playing from the middle of the song sings the right word. The places
        // are read from the clips on the message thread; a note that is not in a clip (keys played live) takes the next one.
        void refreshNoteMap()
        {
            std::vector<double> starts;
            if (auto* at = dynamic_cast<te::AudioTrack*> (getOwnerTrack()))
                for (auto* c : at->getClips())
                    if (auto* mc = dynamic_cast<te::MidiClip*> (c))
                    {
                        const auto range = mc->getPosition().time; auto& seq = mc->isLooping() ? mc->getSequenceLooped() : mc->getSequence();
                        for (auto* n : seq.getNotes())
                        {
                            const auto t = n->getEditStartTime (*mc);
                            if (t >= range.getStart() && t < range.getEnd()) starts.push_back (edit.tempoSequence.toBeats (t).inBeats());
                        }
                    }
            std::sort (starts.begin(), starts.end());
            starts.erase (std::unique (starts.begin(), starts.end(), [] (double a, double b) { return std::abs (a - b) < 1.0e-3; }), starts.end());   // a chord is one syllable
            if (starts == noteStarts) return;
            const juce::SpinLock::ScopedLockType sl (lock);
            noteStarts.swap (starts);
        }
        int notesInClips() const   { const juce::SpinLock::ScopedLockType sl (lock); return (int) noteStarts.size(); }

        void prepared (double rate) override
        {
            if (juce::MessageManager::getInstance()->isThisTheMessageThread()) refreshNoteMap();
            ringEq.reset(); brightEq.reset(); lastRing = lastBright = -999.0f; masterRate = rate; lyricPos = 0; wasPlaying = false;
        }
        void blockStarting() override   { if (transportPlaying && ! wasPlaying) lyricPos = 0; wasPlaying = transportPlaying; }      // the song starts: so do the words
        void noteOn (int note, float vel) override
        {
            held.removeAllInstancesOf (note); held.add (note);
            auto& v = voices[0];
            // the next syllable: from the words, or the vowel on the dial
            SqTract::Syl s; s.vowel = vowelPh ((int) std::lround (bank[vowel]));
            {
                const juce::SpinLock::ScopedTryLockType sl (lock);
                if (sl.isLocked() && ! pods.empty())
                {
                    const int n = (int) pods.size(); int at = lyricPos.load();
                    if (transportPlaying && ! noteStarts.empty() && bank[flow] < 0.5f)      // (in Flow a note sings several syllables, so the words simply run on)
                    {
                        const double now = chunkBeat() + (double) eventOffsetInChunk / sr * bpm / 60.0;
                        const auto it = std::upper_bound (noteStarts.begin(), noteStarts.end(), now + 0.03);
                        if (it != noteStarts.begin() && std::abs (*(it - 1) - now) < 0.06) at = (int) (it - noteStarts.begin()) - 1;      // this note is in a clip: its own place
                    }
                    if (bank[flow] > 1.5f) { int guard = 0; while (at % n != 0 && ! pods[(size_t) ((at - 1) % n)].phraseEnd && guard++ < n) ++at; }      // Speak: every note says the next whole phrase
                    s = pods[(size_t) (at % n)]; lyricPos = at + 1;
                }
            }
            shapeSyllable (s, juce::jlimit (0, 2, (int) std::lround (bank[flow]))); speakDone = false;
            v.next = s; v.cm = bank[size]; v.bend = pitchBend;
            const bool joined = v.active && ! v.releasing;
            if (joined) { v.slur (note, glideSeconds (true)); v.velocity = vel; }
            else v.start (note, vel, 0.0f, lastNoteHz);
            lastNoteHz = (float) SqDsp::noteHz (note); lastNoteNumber = note;
            flowClock = 0.0; flowGated = false;
        }
        /** What a syllable's stress and its place in the phrase do to it (2.29). Flow: stressed syllables are higher and
            fuller. Speak: the same, on a line that falls through the phrase, with stressed syllables longer. */
        void shapeSyllable (const SqTract::Syl& s, int mode)
        {
            auto& v = voices[0]; const float a = bank[flowAccent] * 0.01f;
            if (mode == 0) { v.accentSt = 0.0f; flowAir = 1.0f; flowStep = 1.0; return; }
            const float st = s.stress == 3 ? 1.6f : s.stress == 1 ? 1.0f : s.stress == 2 ? 0.5f : 0.0f;      // 3: a word leaned on
            flowAir = juce::jmin (1.15f, 1.0f - 0.35f * a * (1.0f - st));
            if (mode == 1) { v.accentSt = 2.0f * a * st; flowStep = 1.0; }
            else
            {
                // a statement drops at its end; a question rises there
                v.accentSt = a * (1.5f - 4.0f * s.phrasePos) + 2.5f * a * st + (s.phraseEnd ? (s.question ? 6.5f * a : -1.5f * a) : 0.0f);
                flowStep = (s.stress == 3 ? 1.5 : s.stress == 1 ? 1.25 : s.stress == 2 ? 1.0 : 0.72) * (s.phraseEnd ? 1.3 : 1.0);
            }
            flowPhraseEnd = s.phraseEnd;
        }
        /** Flow and Speak: while a key is held the words run on. Flow: a syllable to a step of the grid, for as long as the
            key is down. Speak: one phrase (up to the next , . ! ? or the end of the words), at speaking lengths, then silence. */
        void runFlow()
        {
            auto& v = voices[0]; const int mode = juce::jlimit (0, 2, (int) std::lround (bank[flow]));
            if (mode == 0 || held.isEmpty() || speakDone || (v.active && v.releasing)) return;
            const double step = juce::jmax (0.02, flowBeats ((int) std::lround (bank[flowRate])) * 60.0 / juce::jmax (20.0, (double) bpm)) * sr * flowStep;
            flowClock += chunk;
            const double gate = bank[flowGate] * 0.01;
            if (mode == 1 && gate < 0.995 && ! flowGated && flowClock >= gate * step && v.active) { v.singer.stop(); flowGated = true; }
            if (flowClock < step) return;
            flowClock -= step; flowGated = false;
            if (mode == 2 && flowPhraseEnd) { if (v.active) v.singer.stop(); speakDone = true; return; }      // the phrase is said
            SqTract::Syl s; bool have = false;
            {
                const juce::SpinLock::ScopedTryLockType sl (lock);
                if (sl.isLocked() && ! pods.empty()) { const int at = lyricPos.load(); s = pods[(size_t) (at % (int) pods.size())]; lyricPos = at + 1; have = true; }
            }
            if (! have) return;                                   // no words: the vowel on the dial is simply held
            shapeSyllable (s, mode);
            if (v.active) v.singer.follow (s, v.singer.hz);
            else { v.next = s; v.cm = bank[size]; v.start (held.getLast(), v.velocity, 0.0f, 0.0f); }
        }
        float flowAir = 1.0f; double flowStep = 1.0; bool flowPhraseEnd = false, speakDone = false;
        double flowClock = 0.0; bool flowGated = false;
        void noteOff (int note) override
        {
            held.removeAllInstancesOf (note);
            auto& v = voices[0];
            if (! held.isEmpty()) { if (v.active && ! v.releasing && v.note == note) v.retarget (held.getLast(), glideSeconds (true)); return; }   // back to the note still held, on the same vowel
            if (sustainPedal) return;
            if (v.active && ! v.releasing) v.release();
        }
        void updateChunk (const ModValues& mv) override
        {
            // (2.44: the song starting is seen in blockStarting(), before the block's notes)
            runFlow();
            auto& c = voices[0].singer.c; const float vel = voices[0].velocity, vs = bank[velSens] * 0.01f;
            c.air = juce::jlimit (0.0f, 1.0f, (bank[air] * 0.01f * (1.0f - vs + vs * (0.4f + 0.75f * vel)) + 0.5f * aftertouch) * flowAir);
            c.effort = juce::jlimit (0.0f, 1.0f, bank[effort] * 0.01f + 0.15f * vs * (vel - 0.6f)); c.breath = bank[breath] * 0.01f; c.rough = bank[rough] * 0.01f; c.fry = bank[fry] * 0.01f;
            c.nasal = bank[nasal] * 0.01f; c.movement = bank[movement] * 0.01f; c.consonants = bank[consonants] * 0.01f; c.speed = bank[speed] * 0.01f;
            c.vibRate = bank[vibRate]; c.vibCents = bank[vibDepth] * (1.0f + 1.5f * mv.v[(int) ModSource::modWheel]); c.vibDelay = bank[vibDelay] * 0.001f; c.scoop = bank[scoop]; c.drift = bank[drift];
            c.attack = bank[attack] * 0.001f; c.release = bank[release] * 0.001f;
            glideTime = bank[glide] * 0.001f;
            if (bank[flow] > 1.5f) { c.vibCents = 0.0f; c.scoop = 0.0f; }        // speech has no vibrato and no scoop
            const float rg = bank[ring] * 0.09f, br = bank[bright];
            if (std::abs (rg - lastRing) > 0.01f) { ringEq.peak (masterRate, 3000.0, 1.6, rg); lastRing = rg; }
            if (std::abs (br - lastBright) > 0.01f) { brightEq.highShelf (masterRate, 3500.0, br); lastBright = br; }
        }
        void renderMaster (float* l, float* r, int n) override
        {
            for (int i = 0; i < n; ++i) { const float y = brightEq.process (ringEq.process (l[i])); l[i] = y; r[i] = y; }       // the voice is mono until here
            renderFx (l, r, n, bank[doubleMix] * 0.006f, bank[fxDelay] * 0.01f, bank[fxDelayTime], bank[fxDelayFb] * 0.01f, bank[fxReverb] * 0.01f, bank[fxSize] * 0.01f, bank[width] * 0.01f, bank[level]);
            for (int i = 0; i < n; ++i) { l[i] = SqTract::softCeiling (l[i]); r[i] = SqTract::softCeiling (r[i]); }
        }
        /** For the face: the mouth's shape now (diameter of every section, glottis first) and what it is singing. */
        int tractSections() const                 { return voices[0].singer.tract.n; }
        float tractDiameter (int i) const         { return voices[0].singer.tract.d[(size_t) juce::jlimit (0, SqTract::maxSections - 1, i)]; }
        float velumOpening() const                { return voices[0].singer.tract.velumNow; }
        float voiceLevel() const                  { return voices[0].singer.level; }

    private:
        void renderFx (float* l, float* r, int n, float chorusMix, float delayMix, float delayBeats, float delayFb, float reverbMix, float reverbSize, float wid, float levelDb)
        {
            const float dt = juce::jlimit (0.02f, 2.0f, (float) (60.0 / bpm) * delayBeats);
            for (int i = 0; i < n; ++i)
            {
                if (chorusMix > 0.001f) chorus.process (l[i], r[i], 0.35f, 0.5f, chorusMix);
                if (delayMix > 0.001f) delay.process (l[i], r[i], dt, dt * 0.75f, delayFb, 5000.0f, delayMix, true);
            }
            reverb.set (reverbSize, 0.4f, 1.0f, reverbMix); reverb.process (l, r, n);
            const float g = juce::Decibels::decibelsToGain (levelDb);
            for (int i = 0; i < n; ++i) { const float mid = 0.5f * (l[i] + r[i]), side = 0.5f * (l[i] - r[i]) * wid; l[i] = (mid + side) * g; r[i] = (mid - side) * g; }
        }
        void parseLyrics()
        {
            auto parsed = SqTract::toSyllables (lyrics.get().toStdString());
            std::vector<SqTract::Syl> flat; flat.reserve (parsed.size()); for (auto& x : parsed) flat.emplace_back (x);
            for (size_t a0 = 0; a0 < flat.size();) { size_t b0 = a0; while (b0 < flat.size() - 1 && ! flat[b0].phraseEnd) ++b0; for (size_t k = a0; k <= b0; ++k) flat[k].phrasePos = b0 > a0 ? (float) (k - a0) / (float) (b0 - a0) : 0.0f; a0 = b0 + 1; }
            const juce::SpinLock::ScopedLockType sl (lock);
            syllables.swap (parsed); pods.swap (flat); lyricPos = 0;
        }
        mutable juce::SpinLock lock;
        std::vector<SqTract::Syllable> syllables; std::vector<SqTract::Syl> pods; std::vector<double> noteStarts;
        struct Poll : public juce::Timer { SqSylphPlugin* owner = nullptr; void timerCallback() override { if (owner != nullptr) owner->refreshNoteMap(); } } poll;
        std::atomic<int> lyricPos { 0 };
        bool wasPlaying = false;
        SqTract::Biquad ringEq, brightEq; float lastRing = -999.0f, lastBright = -999.0f; double masterRate = 48000.0;
    };
}
