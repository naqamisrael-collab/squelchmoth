#pragma once
// SqSwarmChoir.h - Swarm Choir: many singers, each one a modelled throat and mouth of its own (SqVoiceTractDsp.h).
// A chorus effect copies one voice; here every note, and every singer on a note, is a separate person: a different
// throat length, a different moment of entry, a different vibrato, tuning a few cents apart, standing somewhere else.
// They share the words: a chord sings one syllable together. On the shared synth scaffolding (SqSynthCore.h).

#include "SqSylph.h"

namespace SqSynth
{
    /** A number in -1..1 that is always the same for the same three inputs (so a render is repeatable). */
    inline float choirHash (int a, int b, int c)
    {
        uint32_t x = (uint32_t) a * 73856093u ^ (uint32_t) b * 19349663u ^ (uint32_t) c * 83492791u;
        x ^= x >> 13; x *= 0x5bd1e995u; x ^= x >> 15; x *= 0x27d4eb2du; x ^= x >> 13;
        return (float) (x & 0xffffff) / 8388608.0f - 1.0f;
    }

    struct ChoirVoice : public VoiceBase
    {
        SqTract::Singer singer; SqTract::Syl next;
        float cm = 16.5f, pan = 0.0f, gain = 1.0f, detune = 0.0f, vibMul = 1.0f, vibPhase0 = 0.0f;
        int slot = 0, countdown = 0, parent = -1, fadeLeft = 0, fadeLen = 1; bool started = false, stopAtStart = false; uint32_t seed = 1;
        float tmp[64] = {};

        void prepare (double rate)   { VoiceBase::prepare (rate); singer.prepare (rate, cm, seed); started = false; }
        void start (int n, float vel, float, float)
        {
            // a singer taken for a new note while still sounding is faded over 6 ms first, not cut (2.26)
            const bool sounding = started && ! singer.finished;      // (the allocator has already marked a taken voice inactive)
            startBase (n, vel, 0.0f, 0.0f);
            if (sounding) { fadeLen = std::max (16, (int) (0.006 * sr)); fadeLeft = fadeLen; } else { fadeLeft = 0; singer.prepare (sr, cm, seed); }
            started = false; stopAtStart = false;
        }
        void release() override   { VoiceBase::release(); if (started) singer.stop(); else stopAtStart = true; }      // let go before it came in: it still sings its syllable, short
        inline void render (float* l, float* r, int n)
        {
            const double f = chunkFrequency (bend, detune);
            const float gl = gain * std::sqrt (0.5f * (1.0f - pan)), gr = gain * std::sqrt (0.5f * (1.0f + pan));
            for (int pos = 0; pos < n; pos += 64)
            {
                const int m = juce::jmin (64, n - pos);
                if (fadeLeft > 0)
                {
                    juce::FloatVectorOperations::clear (tmp, m); singer.render (tmp, m);
                    for (int i = 0; i < m; ++i) { const float g = (float) std::max (0, fadeLeft - i) / (float) fadeLen; l[pos + i] += tmp[i] * gl * g; r[pos + i] += tmp[i] * gr * g; }
                    fadeLeft -= m; if (fadeLeft <= 0) { fadeLeft = 0; singer.prepare (sr, cm, seed); }
                    continue;
                }
                if (! started)
                {
                    if (countdown >= m) { countdown -= m; continue; }
                    singer.start (next, f, false); singer.vibPhase = vibPhase0; started = true;
                    if (stopAtStart) singer.stop();
                }
                singer.setPitch (f);
                singer.control ((float) (m / sr));
                juce::FloatVectorOperations::clear (tmp, m);
                singer.render (tmp, m);
                for (int i = 0; i < m; ++i) { l[pos + i] += tmp[i] * gl; r[pos + i] += tmp[i] * gr; }
            }
            if (started && singer.finished) active = false;
        }
    };

    class SqSwarmChoirPlugin : public SynthPluginBase<ChoirVoice, 16>
    {
    public:
        enum P { section, singers, body, sizeSpread, tuneSpread, tightness, air, effort, breath, bright, ring, nasal, vowel, vibRate, vibDepth, vibDelay, vibAgree,
                 scoop, drift, attack, release, consonants, speed, velSens, spread, room, roomSize, width, level, harmony, harmKey, harmScale, numParams };
        static constexpr const char* xmlTypeName = "sqmSwarmChoir";
        static const char* getPluginName()   { return NEEDS_TRANS("Swarm Choir"); }
        juce::String getName() const override { return "Swarm Choir"; }
        juce::String getPluginType() override { return xmlTypeName; }
        juce::String getShortName (int) override { return "Swarm"; }
        juce::String getSelectableDescription() override { return "Swarm Choir"; }

        // ---- Harmony (2.25): one played note brings on the other parts, in the key
        static juce::StringArray harmonyNames()   { return { "OFF", "OCTAVES", "THIRD ABOVE", "THIRD BELOW", "SIXTH BELOW", "TRIAD ABOVE", "TRIAD BELOW", "SEVENTH", "FIFTHS", "FOUR PARTS", "VOICE LED" }; }
        static juce::StringArray harmScaleNames() { return { "MAJOR", "MINOR", "DORIAN", "MIXOLYDIAN", "HARMONIC MINOR" }; }
        /** A note moved `steps` places along the key's scale. A note outside the key keeps its distance from the scale note under it. */
        static int diatonic (int note, int steps, int key, int scale)
        {
            static const int all[5][7] = { { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 3, 5, 7, 9, 10 }, { 0, 2, 4, 5, 7, 9, 10 }, { 0, 2, 3, 5, 7, 8, 11 } };      // major, minor, dorian, mixolydian, harmonic minor (2.31)
            const int* sc = all[juce::jlimit (0, 4, scale)];
            const int rel = note - key, oct = (int) std::floor (rel / 12.0), pc = rel - 12 * oct;
            int deg = 0; for (int i = 0; i < 7; ++i) if (sc[i] <= pc) deg = i;
            const int off = pc - sc[deg], d = deg + steps, dOct = (int) std::floor (d / 7.0), dd = d - 7 * dOct;
            return key + 12 * (oct + dOct) + sc[dd] + off;
        }
        /** The notes a played note brings with it (not counting itself). Returns how many. */
        static int harmonyNotes (int mode, int note, int key, int scale, int out[3])
        {
            auto st = [&] (int steps) { return juce::jlimit (0, 127, diatonic (note, steps, key, scale)); };
            switch (mode)
            {
                case 1: out[0] = juce::jlimit (0, 127, note - 12); out[1] = juce::jlimit (0, 127, note + 12); return 2;
                case 2: out[0] = st (2); return 1;
                case 3: out[0] = st (-2); return 1;
                case 4: out[0] = st (-5); return 1;
                case 5: out[0] = st (2); out[1] = st (4); return 2;
                case 6: out[0] = st (-2); out[1] = st (-4); return 2;
                case 7: out[0] = st (2); out[1] = st (4); out[2] = st (6); return 3;
                case 8: out[0] = juce::jlimit (0, 127, note + 7); out[1] = juce::jlimit (0, 127, note + 12); return 2;
                case 9: out[0] = st (-2); out[1] = st (-4); out[2] = juce::jlimit (0, 127, st (-4) - 12); return 3;      // the played note on top, two parts under it, the bass on the root of that chord an octave lower
                default: return 0;
            }
        }
        bool voiceHeld (const ChoirVoice& v) const override   { return held.contains (v.parent); }

        static juce::StringArray sectionNames()   { return { "MIXED (BY PITCH)", "SOPRANOS", "ALTOS", "TENORS", "BASSES", "CHILDREN" }; }
        /** How long a singer's throat is: by section, or - in a mixed choir - by the note (low notes go to big voices). */
        static float throatFor (int sectionIndex, int note)
        {
            switch (sectionIndex)
            {
                case 1: return 14.0f; case 2: return 15.2f; case 3: return 17.0f; case 4: return 19.0f; case 5: return 12.0f;
                default: return juce::jlimit (13.6f, 19.2f, 17.0f - (float) (note - 55) * 0.15f);
            }
        }

        SqSwarmChoirPlugin (te::PluginCreationInfo info) : SynthPluginBase<ChoirVoice, 16> (info)
        {
            const std::vector<SqDsp::ParamSpec> specs = {
                { "section", "Section", 0, 5, 0, 1, "", 0 }, { "singers", "Singers", 1, 4, 2, 1, "", 0 }, { "body", "Body", -2.5f, 2.5f, 0, 1, " cm", 1 }, { "sizeSpread", "Size Spread", 0, 100, 50, 1, " %", 0 },
                { "tuneSpread", "Tuning Spread", 0, 35, 9, 1, " ct", 0 }, { "tightness", "Looseness", 0, 60, 18, 1, " ms", 0 },
                { "air", "Air", 0, 100, 58, 1, " %", 0 }, { "effort", "Effort", 0, 100, 42, 1, " %", 0 }, { "breath", "Breath", 0, 100, 18, 1, " %", 0 }, { "bright", "Bright", -12, 12, 0, 1, " dB", 1 },
                { "ring", "Ring", 0, 100, 20, 1, " %", 0 }, { "nasal", "Nasal", 0, 100, 10, 1, " %", 0 }, { "vowel", "Vowel", 0, 11, 0, 1, "", 0 },
                { "vibRate", "Vibrato Rate", 3, 8, 5.4f, 1, " Hz", 1 }, { "vibDepth", "Vibrato Depth", 0, 200, 22, 0.6f, " ct", 0 }, { "vibDelay", "Vibrato Delay", 0, 2000, 450, 0.6f, " ms", 0 }, { "vibAgree", "Vibrato Agree", 0, 100, 30, 1, " %", 0 },
                { "scoop", "Scoop", 0, 300, 25, 0.6f, " ct", 0 }, { "drift", "Drift", 0, 30, 8, 1, " ct", 0 }, { "attack", "Attack", 1, 2000, 70, 0.35f, " ms", 0 }, { "release", "Release", 5, 4000, 350, 0.35f, " ms", 0 },
                { "consonants", "Consonants", 0, 200, 90, 1, " %", 0 }, { "speed", "Articulation", 50, 200, 100, 1, " %", 0 }, { "velSens", "Velocity", 0, 100, 40, 1, " %", 0 },
                { "spread", "Stage Width", 0, 100, 75, 1, " %", 0 }, { "room", "Room", 0, 100, 32, 1, " %", 0 }, { "roomSize", "Room Size", 0, 100, 70, 1, " %", 0 }, { "width", "Width", 0, 200, 100, 1, " %", 0 }, { "level", "Level", -24, 12, -9, 1, " dB", 1 },
                { "harmony", "Harmony", 0, 10, 0, 1, "", 0 }, { "harmKey", "Key", 0, 11, 0, 1, "", 0 }, { "harmScale", "Scale", 0, 4, 0, 1, "", 0 } };   // -9: three notes with two singers each measured -3.2 dBFS at -3
            jassert ((int) specs.size() == numParams);
            bank.create (*this, specs);
            SylphDictionary::load();
            lyrics.referTo (state, "lyrics", getUndoManager(), juce::String());
            for (int i = 0; i < (int) voices.size(); ++i) voices[(size_t) i].slot = i;
            poll.owner = this; poll.startTimer (300);
            own (polyMode, 0); own (glideMode, 0); own (maxPoly, 16); own (quality, 0); defaultQuality = 0;
            parseLyrics();
        }
        ~SqSwarmChoirPlugin() override   { poll.stopTimer(); }
        void resetProps (juce::UndoManager* um) override   { SynthPluginBase::resetProps (um); quality.setValue (0, um); maxPoly.setValue (16, um); }

        //==========================================================================
        // The words (the same rules as Sylph: one syllable a note, a chord sings one together, a note in a clip sings
        // the syllable of its own place in the track)
        juce::CachedValue<juce::String> lyrics;
        void setLyrics (const juce::String& text)   { lyrics.setValue (text, getUndoManager()); parseLyrics(); }
        juce::String getLyrics() const              { return lyrics.get(); }
        void restartLyrics()                        { lyricPos = 0; }
        int lyricPosition() const                   { return lyricPos.load(); }
        int syllableCount() const                   { const juce::SpinLock::ScopedLockType sl (lock); return (int) syllables.size(); }
        int notesInClips() const                    { const juce::SpinLock::ScopedLockType sl (lock); return (int) noteStarts.size(); }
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
        void refreshNoteMap()
        {
            struct N { double start, end; int pitch; }; std::vector<N> ns;
            if (auto* at = dynamic_cast<te::AudioTrack*> (getOwnerTrack()))
                for (auto* c : at->getClips())
                    if (auto* mc = dynamic_cast<te::MidiClip*> (c))
                    {
                        const auto range = mc->getPosition().time; auto& seq = mc->isLooping() ? mc->getSequenceLooped() : mc->getSequence();
                        for (auto* n : seq.getNotes())
                        {
                            const auto t = n->getEditStartTime (*mc);
                            if (t >= range.getStart() && t < range.getEnd()) { const double b0 = edit.tempoSequence.toBeats (t).inBeats(); ns.push_back ({ b0, b0 + n->getLengthBeats().inBeats(), n->getNoteNumber() }); }
                        }
                    }
            std::sort (ns.begin(), ns.end(), [] (const N& a, const N& b) { return a.start < b.start; });
            // a chord (played a little apart, even) is one syllable; its top note is the tune
            std::vector<double> starts, ends; std::vector<int> tune;
            for (auto& n : ns)
            {
                if (! starts.empty() && std::abs (n.start - starts.back()) < 0.02) { tune.back() = juce::jmax (tune.back(), n.pitch); ends.back() = juce::jmax (ends.back(), n.end); }
                else { starts.push_back (n.start); ends.push_back (n.end); tune.push_back (n.pitch); }
            }
            // Voice Led (2.37): the whole written line is planned at once, so each chord is chosen for where the tune goes next too
            const int hm = (int) std::lround (bank[harmony]), hk = juce::jlimit (0, 11, (int) std::lround (bank[harmKey])), hs = juce::jlimit (0, 4, (int) std::lround (bank[harmScale]));
            const int sig = hm == 10 ? 1 + hk + 12 * hs : 0;
            if (starts == noteStarts && tune == planTune && sig == planSig) return;
            std::vector<Led> pl;
            if (hm == 10 && ! tune.empty())
            {
                std::vector<double> gap (tune.size(), 99.0); for (size_t i = 0; i + 1 < tune.size(); ++i) gap[i] = starts[i + 1] - ends[i];
                leadLine (tune, gap, hk, hs, pl);
            }
            const juce::SpinLock::ScopedLockType sl (lock);
            noteStarts.swap (starts); planTune.swap (tune); plan.swap (pl); planSig = sig;
        }
        /** The key a set of notes is most likely in (2.38): how long each of the twelve notes sounds, held against the
            well-known profiles of a major and a minor key in all twelve places. `confidence` is how far the best fit stands
            above the second best (0 = a coin toss). False when there is too little to tell (fewer than five notes or four
            different ones). scale: 0 major, 1 minor. */
        static bool keyOfNotes (const std::vector<std::pair<int, double>>& notesAndLengths, int& key, int& scale, float& confidence)
        {
            static const double maj[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 }, mnr[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
            double h[12] = {}; int kinds = 0; for (auto& n : notesAndLengths) h[((n.first % 12) + 12) % 12] += juce::jmax (0.05, n.second);
            for (double v : h) if (v > 0) ++kinds;
            if (notesAndLengths.size() < 5 || kinds < 4) return false;
            auto corr = [&] (const double* prof, int k) { double mh = 0, mp = 0; for (int i = 0; i < 12; ++i) { mh += h[i]; mp += prof[i]; } mh /= 12; mp /= 12; double a = 0, b = 0, c = 0; for (int i = 0; i < 12; ++i) { const double x = h[(i + k) % 12] - mh, y = prof[i] - mp; a += x * y; b += x * x; c += y * y; } return a / std::sqrt (b * c + 1e-12); };
            double best = -2, second = -2;
            for (int k = 0; k < 12; ++k) for (int m = 0; m < 2; ++m) { const double r = corr (m == 0 ? maj : mnr, k); if (r > best) { second = best; best = r; key = k; scale = m; } else if (r > second) second = r; }
            confidence = (float) (best - second);
            return true;
        }
        /** The key of what is written in this track's clips. Message thread. */
        bool keyOfClips (int& key, int& scale, float& confidence) const
        {
            std::vector<std::pair<int, double>> ns;
            if (auto* at = dynamic_cast<te::AudioTrack*> (const_cast<SqSwarmChoirPlugin*> (this)->getOwnerTrack()))
                for (auto* c : at->getClips())
                    if (auto* mc = dynamic_cast<te::MidiClip*> (c))
                        for (auto* n : mc->getSequence().getNotes()) ns.push_back ({ n->getNoteNumber(), n->getLengthBeats().inBeats() });
            return keyOfNotes (ns, key, scale, confidence);
        }
        /** For the tests and Claude: the parts planned for the notes in this track's clips ("" when Voice Led is off). */
        juce::String plannedChords() const
        {
            static const char* rn[7] = { "I", "ii", "iii", "IV", "V", "vi", "vii" }; juce::String t;
            const juce::SpinLock::ScopedLockType sl (lock);
            for (auto& l : plan) t << (t.isEmpty() ? "" : " ") << (l.alto < 0 ? juce::String ("-") : juce::String (rn[juce::jlimit (0, 6, l.root)]) + (l.inverted ? "6" : ""));
            return t;
        }

        //==========================================================================
        void blockStarting() override   { if (transportPlaying && ! wasPlaying) lyricPos = 0; wasPlaying = transportPlaying; }
        void prepared (double rate) override
        {
            if (juce::MessageManager::getInstance()->isThisTheMessageThread()) refreshNoteMap();
            for (auto& e : ringEq) e.reset(); for (auto& e : brightEq) e.reset();
            lastRing = lastBright = -999.0f; masterRate = rate; lyricPos = 0; wasPlaying = false; clock = 0; lastOn = -100000; led = Led(); ledTune = -1; ledAt = -100000;
        }
        // ---- Voice led (2.36): the played note is the tune; alto, tenor and bass are found for it, not copied from it.
        struct Led { int alto = -1, tenor = -1, bass = -1, root = -1; bool inverted = false; };      // root: the scale degree (0-6) the chord is built on; inverted: the bass sings its third (2.37)
        /** The seven notes of the key as pitch classes from the key note. */
        static const int* scaleOf (int scale)
        {
            static const int all[5][7] = { { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 2, 3, 5, 7, 9, 10 }, { 0, 2, 4, 5, 7, 9, 10 }, { 0, 2, 3, 5, 7, 8, 11 } };
            return all[juce::jlimit (0, 4, scale)];
        }
        static int degreeOf (int note, int key, int scale)   { const int* sc = scaleOf (scale); const int pc = ((note - key) % 12 + 12) % 12; for (int i = 0; i < 7; ++i) if (sc[i] == pc) return i; return -1; }
        /** Every way of putting three parts under a tune note: the chord is one of the key's own three-note chords with the
            tune note in it (as root, third or fifth); the alto and tenor are chord notes under the tune, in order, within an
            octave of the part above; the bass is the chord's root, or its third when nobody above sings the third. Empty
            when the note is outside the key. */
        static void waysUnder (int tune, int key, int scale, std::vector<Led>& out)
        {
            out.clear(); const int deg = degreeOf (tune, key, scale); if (deg < 0) return;
            const int* sc = scaleOf (scale); const int tunePc = ((tune % 12) + 12) % 12;
            for (int which = 0; which < 3; ++which)
            {
                const int r = ((deg - 2 * which) % 7 + 7) % 7;
                const int tones[3] = { (key + sc[r]) % 12, (key + sc[(r + 2) % 7]) % 12, (key + sc[(r + 4) % 7]) % 12 };
                auto isTone = [&] (int pc) { return pc == tones[0] || pc == tones[1] || pc == tones[2]; };
                for (int a = tune - 1; a >= tune - 12; --a)
                {
                    const int apc = ((a % 12) + 12) % 12; if (! isTone (apc)) continue;
                    for (int t = a - 1; t >= a - 12; --t)
                    {
                        const int tpc = ((t % 12) + 12) % 12; if (! isTone (tpc)) continue;
                        const bool thirdAbove = tunePc == tones[1] || apc == tones[1] || tpc == tones[1];
                        for (int inv = 0; inv < 2; ++inv)
                        {
                            if (inv == 1 && thirdAbove) continue;
                            for (int c = 28; c <= 60; ++c)
                                if (c % 12 == tones[inv] && c < t - 2 && c > t - 26) { Led l; l.alto = a; l.tenor = t; l.bass = c; l.root = r; l.inverted = inv == 1; out.push_back (l); }
                        }
                    }
                }
            }
        }
        /** What one way costs on its own. `phraseEnd`: nothing follows for a beat or more, so this is where the line comes to rest. */
        static float wayCost (int tune, int key, int scale, const Led& w, bool phraseEnd)
        {
            static const float chordCost[7] = { 0.0f, 1.3f, 3.0f, 0.0f, 0.0f, 1.0f, 4.5f };      // I ii iii IV V vi vii: home, fourth and fifth are free
            const int* sc = scaleOf (scale); const int third = (key + sc[(w.root + 2) % 7]) % 12, deg = degreeOf (tune, key, scale);
            auto pcOf = [] (int n) { return ((n % 12) + 12) % 12; };
            float c = chordCost[w.root];
            if (w.inverted) c += 1.4f;                                                                              // a chord on its third is weaker than one on its root
            if (! w.inverted && pcOf (tune) != third && pcOf (w.alto) != third && pcOf (w.tenor) != third) c += 6.0f;     // no third anywhere: hollow
            if (pcOf (w.alto) == pcOf (w.tenor)) c += 1.5f;                                                         // two inner parts on one note wastes a part
            if (w.tenor - w.bass > 19) c += 0.6f;                                                                   // a hole between the bass and the tenor
            if (w.bass < 36) c += 0.5f;                                                                             // under the low C the bass singers thin out
            if (deg == 0 && w.root == 0) c -= 1.0f;                                                                 // the key note in the tune wants the home chord
            if (phraseEnd)
            {
                // where the line comes to rest: home on its root if the tune allows it, the fifth chord if not; anything else is unfinished
                if (w.root == 0 && ! w.inverted) c -= 4.0f; else if (w.root == 4 && ! w.inverted) c -= 1.0f; else c += 2.5f;
            }
            return c;
        }
        /** What it costs to go from one way to the next: how far the alto, tenor and bass move, fifths or octaves moving side
            by side between any two of the four parts, and how the two chords follow each other. */
        static float stepCost (int tuneA, const Led& a, int tuneB, const Led& b)
        {
            float c = 0.45f * (float) (std::abs (b.alto - a.alto) + std::abs (b.tenor - a.tenor)) + 0.12f * (float) std::abs (b.bass - a.bass);
            if (std::abs (b.bass - a.bass) > 7) c += 0.8f;                                                           // a bass leap of more than a fifth
            const int was[4] = { tuneA, a.alto, a.tenor, a.bass }, is[4] = { tuneB, b.alto, b.tenor, b.bass };
            for (int x = 0; x < 4; ++x) for (int y = x + 1; y < 4; ++y)
            {
                const int i0 = ((was[x] - was[y]) % 12 + 12) % 12, i1 = ((is[x] - is[y]) % 12 + 12) % 12;
                if ((is[x] - was[x]) * (is[y] - was[y]) > 0 && i0 == i1 && (i1 == 0 || i1 == 7)) c += (x == 0 && y == 3) ? 4.0f : 3.0f;
            }
            // how chords follow: fifth-to-home and second-to-fifth are the strong moves; fifth-to-fourth and fifth-to-second pull backwards
            static const float follow[7][7] = { /* from I */ { 0.3f, 0, 0, 0, 0, 0, 0 }, /* ii */ { 1.0f, 0.3f, 1.0f, 1.0f, -0.7f, 1.0f, 0.3f }, /* iii */ { 0.5f, 0.5f, 0.3f, 0, 0.5f, -0.3f, 0.5f },
                                                /* IV */ { -0.2f, 0, 0.5f, 0.3f, -0.3f, 0.5f, 0.3f }, /* V */ { -1.0f, 0.8f, 0.8f, 0.8f, 0.3f, -0.2f, 0.8f }, /* vi */ { 0.5f, -0.3f, 0.5f, -0.3f, 0, 0.3f, 0.5f }, /* vii */ { -0.5f, 1, 1, 1, 0.5f, 1, 0.3f } };
            if (tuneA != tuneB || a.root != b.root) c += follow[a.root][b.root];
            return c;
        }
        /** Note by note, for playing live: the cheapest way under this note given the one before. `prev` may be unset (-1s).
            Returns false for a note outside the key. */
        static bool leadVoices (int tune, int prevTune, int key, int scale, const Led& prev, Led& out)
        {
            std::vector<Led> ways; waysUnder (tune, key, scale, ways); if (ways.empty()) return false;
            Led from = prev; const bool fresh = prev.alto < 0 || prevTune < 0;
            if (fresh) { from.alto = tune - 4; from.tenor = tune - 9; from.bass = juce::jlimit (36, 52, tune - 24); from.root = 0; }
            float best = 1e9f;
            for (auto& w : ways)
            {
                float c = wayCost (tune, key, scale, w, false);
                c += fresh ? 0.45f * (float) (std::abs (w.alto - from.alto) + std::abs (w.tenor - from.tenor)) + 0.12f * (float) std::abs (w.bass - from.bass) : stepCost (prevTune, from, tune, w);
                if (c < best - 1.0e-4f) { best = c; out = w; }
            }
            return true;
        }
        /** A whole line at once, for notes that are written in a clip: the cheapest path through every note's ways, so a chord
            is chosen for where the tune is going as well as where it has been. `gapAfter[i]` is the silence in beats after
            note i (a beat or more ends a phrase; so does the last note). Notes outside the key get alto = -1. */
        static void leadLine (const std::vector<int>& tune, const std::vector<double>& gapAfter, int key, int scale, std::vector<Led>& out)
        {
            const size_t n = tune.size(); out.assign (n, Led());
            size_t i = 0; Led carry; bool haveCarry = false;      // where the phrase before left the parts (2.38)
            while (i < n)
            {
                // a run of notes in the key, up to and including a phrase end
                if (degreeOf (tune[i], key, scale) < 0) { ++i; continue; }
                size_t j = i; while (j + 1 < n && degreeOf (tune[j + 1], key, scale) >= 0 && gapAfter[j] < 1.0) ++j;
                std::vector<std::vector<Led>> ways (j - i + 1); std::vector<std::vector<float>> cost (j - i + 1); std::vector<std::vector<int>> back (j - i + 1);
                for (size_t k = i; k <= j; ++k)
                {
                    auto& w = ways[k - i]; waysUnder (tune[k], key, scale, w); cost[k - i].assign (w.size(), 1e9f); back[k - i].assign (w.size(), -1);
                    const bool end = k == j && (k + 1 >= n || gapAfter[k] >= 1.0);
                    for (size_t q = 0; q < w.size(); ++q)
                    {
                        const float own = wayCost (tune[k], key, scale, w[q], end);
                        if (k == i)
                        {
                            // a new phrase starts near where the last one left the singers (a rest loosens this, it does not cancel it); the very first starts close under the tune
                            cost[0][q] = own + (haveCarry ? 0.25f * (float) (std::abs (w[q].alto - carry.alto) + std::abs (w[q].tenor - carry.tenor)) + 0.06f * (float) std::abs (w[q].bass - carry.bass)
                                                          : 0.2f * (float) std::abs (w[q].alto - (tune[k] - 4)) + 0.2f * (float) std::abs (w[q].tenor - (tune[k] - 9)));
                            continue;
                        }
                        const auto& pw = ways[k - i - 1];
                        for (size_t pq = 0; pq < pw.size(); ++pq)
                        {
                            const float c = cost[k - i - 1][pq] + own + stepCost (tune[k - 1], pw[pq], tune[k], w[q]);
                            if (c < cost[k - i][q]) { cost[k - i][q] = c; back[k - i][q] = (int) pq; }
                        }
                    }
                }
                int at = 0; { float best = 1e9f; auto& last = cost[j - i]; for (size_t q = 0; q < last.size(); ++q) if (last[q] < best) { best = last[q]; at = (int) q; } }
                for (size_t k = j + 1; k-- > i;) { if (at < 0 || ways[k - i].empty()) break; out[k] = ways[k - i][(size_t) at]; at = back[k - i][(size_t) at]; }
                if (out[j].alto >= 0) { carry = out[j]; haveCarry = true; }
                i = j + 1;
            }
        }
        juce::String keyNote;      // how the key was arrived at, when it was read off the clips (for 'get'; message thread)
        Led led; int ledTune = -1; juce::int64 ledAt = -100000; std::vector<int> planTune; std::vector<Led> plan; int planSig = 0;
        void noteOn (int note, float vel) override
        {
            held.removeAllInstancesOf (note); held.add (note);
            // the syllable: a note that arrives within 35 ms of the last one is part of the same chord and sings the same one
            const bool sameChord = clock - lastOn < (juce::int64) (0.035 * sr) && haveCurrent; lastOn = clock;
            if (! sameChord)
            {
                current = SqTract::Syl(); current.vowel = SqSylphPlugin::vowelPh ((int) std::lround (bank[vowel])); haveCurrent = true;
                const juce::SpinLock::ScopedTryLockType sl (lock);
                if (sl.isLocked() && ! pods.empty())
                {
                    const int n = (int) pods.size(); int at = lyricPos.load();
                    if (transportPlaying && ! noteStarts.empty())
                    {
                        const double now = chunkBeat() + (double) eventOffsetInChunk / sr * bpm / 60.0;
                        const auto it = std::upper_bound (noteStarts.begin(), noteStarts.end(), now + 0.03);
                        if (it != noteStarts.begin() && std::abs (*(it - 1) - now) < 0.06) at = (int) (it - noteStarts.begin()) - 1;
                    }
                    current = pods[(size_t) (at % n)]; lyricPos = at + 1;
                }
            }
            sing (note, note, vel);
            const int hm = (int) std::lround (bank[harmony]), hk = juce::jlimit (0, 11, (int) std::lround (bank[harmKey])), hs = juce::jlimit (0, 4, (int) std::lround (bank[harmScale]));
            int extra[3]; int ne = 0;
            if (hm == 10)
            {
                // voice led: after two seconds of silence the parts start afresh
                if (clock - ledAt > (juce::int64) (2.0 * sr)) { led = Led(); ledTune = -1; }
                Led now; bool planned = false;
                {
                    // a note that is written in a clip takes its place in the plan made for the whole line
                    const juce::SpinLock::ScopedTryLockType sl (lock);
                    if (sl.isLocked() && transportPlaying && ! noteStarts.empty() && plan.size() == noteStarts.size())
                    {
                        const double nowB = chunkBeat() + (double) eventOffsetInChunk / sr * bpm / 60.0;
                        const auto it = std::upper_bound (noteStarts.begin(), noteStarts.end(), nowB + 0.03);
                        if (it != noteStarts.begin() && std::abs (*(it - 1) - nowB) < 0.06)
                        { const size_t k = (size_t) (it - noteStarts.begin()) - 1; if (planTune[k] == note && plan[k].alto >= 0) { now = plan[k]; planned = true; } }
                    }
                }
                if (planned || leadVoices (note, ledTune, hk, hs, led, now)) { extra[0] = now.alto; extra[1] = now.tenor; extra[2] = now.bass; ne = 3; led = now; ledTune = note; }
                else ne = harmonyNotes (9, note, hk, hs, extra);          // a note outside the key: plain parts under it, and the led parts stay where they were
                ledAt = clock;
            }
            else ne = harmonyNotes (hm, note, hk, hs, extra);
            for (int i = 0; i < ne; ++i) if (extra[i] != note) sing (extra[i], note, vel * 0.85f);       // the played line a little in front of its harmony
            lastNoteHz = (float) SqDsp::noteHz (note); lastNoteNumber = note;
        }
        /** Brings on this note's singers. `parent` is the key that was played: letting it go lets these go. */
        void sing (int note, int parent, float vel)
        {
            const int count = juce::jlimit (1, 4, (int) std::lround (bank[singers])), sec = juce::jlimit (0, 5, (int) std::lround (bank[section]));
            const float base = throatFor (sec, note) + bank[body], g = 1.0f / std::sqrt ((float) count);
            for (int u = 0; u < count; ++u)
            {
                auto* v = allocateVoice(); if (v == nullptr) break;
                v->parent = parent;
                // who this singer is: always the same for the same note and place in the section, so a song renders the same twice
                const float h1 = choirHash (note, u, 1), h2 = choirHash (note, u, 2), h3 = choirHash (note, u, 3), h4 = choirHash (note, u, 4), h5 = choirHash (note, u, 5), h6 = choirHash (note, u, 6);
                v->cm = juce::jlimit (10.5f, 19.5f, base + 1.6f * bank[sizeSpread] * 0.01f * h1);
                v->detune = bank[tuneSpread] * h2;
                v->countdown = (int) (bank[tightness] * 0.001f * std::abs (h3) * (float) v->sr);
                v->vibMul = 1.0f + 0.14f * (1.0f - bank[vibAgree] * 0.01f) * h4; v->vibPhase0 = (1.0f - bank[vibAgree] * 0.01f) * (0.5f + 0.5f * h5);
                v->pan = juce::jlimit (-1.0f, 1.0f, bank[spread] * 0.01f * (0.75f * h6 + 0.25f * juce::jlimit (-1.0f, 1.0f, (float) (note - 60) / 24.0f)));
                v->gain = g; v->seed = (uint32_t) (1000003 * (note + 1) + 7919 * (u + 1)); v->next = current; v->bend = pitchBend; v->unisonIndex = u;
                v->start (note, vel, 0.0f, 0.0f);
            }
        }
        void noteOff (int note) override
        {
            held.removeAllInstancesOf (note);
            if (sustainPedal) return;
            for (auto& v : voices) if (v.active && v.parent == note && ! v.releasing) v.release();
        }
        void updateChunk (const ModValues& mv) override
        {
            clock += chunk;      // (2.44: the song starting is seen in blockStarting(), before the block's notes)
            shared.breath = bank[breath] * 0.01f; shared.nasal = bank[nasal] * 0.01f; shared.consonants = bank[consonants] * 0.01f; shared.speed = bank[speed] * 0.01f;
            shared.vibRate = bank[vibRate]; shared.vibCents = bank[vibDepth] * (1.0f + 1.5f * mv.v[(int) ModSource::modWheel]); shared.vibDelay = bank[vibDelay] * 0.001f;
            shared.scoop = bank[scoop]; shared.drift = bank[drift]; shared.attack = bank[attack] * 0.001f; shared.release = bank[release] * 0.001f;
            shared.rough = 0.0f; shared.fry = 0.0f; shared.movement = 1.0f;
            const float rg = bank[ring] * 0.09f, br = bank[bright];
            if (std::abs (rg - lastRing) > 0.01f) { for (auto& e : ringEq) e.peak (masterRate, 3000.0, 1.6, rg); lastRing = rg; }
            if (std::abs (br - lastBright) > 0.01f) { for (auto& e : brightEq) e.highShelf (masterRate, 3500.0, br); lastBright = br; }
        }
        void prepareVoice (ChoirVoice& v) override
        {
            auto& c = v.singer.c; c = shared; const float vs = bank[velSens] * 0.01f;
            c.air = juce::jlimit (0.0f, 1.0f, bank[air] * 0.01f * (1.0f - vs + vs * (0.4f + 0.75f * v.velocity)) + 0.4f * aftertouch);
            c.effort = juce::jlimit (0.0f, 1.0f, bank[effort] * 0.01f + 0.15f * vs * (v.velocity - 0.6f));
            c.vibRate = shared.vibRate * v.vibMul;
        }
        void renderMaster (float* l, float* r, int n) override
        {
            for (int i = 0; i < n; ++i) { l[i] = brightEq[0].process (ringEq[0].process (l[i])); r[i] = brightEq[1].process (ringEq[1].process (r[i])); }
            reverb.set (bank[roomSize] * 0.01f, 0.35f, 1.0f, bank[room] * 0.01f); reverb.process (l, r, n);
            const float g = juce::Decibels::decibelsToGain (bank[level]), wid = bank[width] * 0.01f;
            for (int i = 0; i < n; ++i) { const float mid = 0.5f * (l[i] + r[i]), side = 0.5f * (l[i] - r[i]) * wid; l[i] = SqTract::softCeiling ((mid + side) * g); r[i] = SqTract::softCeiling ((mid - side) * g); }
        }

        /** For the face: who is standing where. */
        struct SingerInfo { bool singing; float cm, pan, level; int note; };
        SingerInfo singerInfo (int i) const
        {
            const auto& v = voices[(size_t) juce::jlimit (0, 15, i)];
            return { v.active, v.cm, v.pan, v.singer.level, v.note };
        }

    private:
        void parseLyrics()
        {
            auto parsed = SqTract::toSyllables (lyrics.get().toStdString());
            std::vector<SqTract::Syl> flat; flat.reserve (parsed.size()); for (auto& x : parsed) flat.emplace_back (x);
            const juce::SpinLock::ScopedLockType sl (lock);
            syllables.swap (parsed); pods.swap (flat); lyricPos = 0;
        }
        mutable juce::SpinLock lock;
        std::vector<SqTract::Syllable> syllables; std::vector<SqTract::Syl> pods; std::vector<double> noteStarts;
        struct Poll : public juce::Timer { SqSwarmChoirPlugin* owner = nullptr; void timerCallback() override { if (owner != nullptr) owner->refreshNoteMap(); } } poll;
        std::atomic<int> lyricPos { 0 };
        bool wasPlaying = false, haveCurrent = false; juce::int64 clock = 0, lastOn = -100000;
        SqTract::Syl current; SqTract::Controls shared;
        SqTract::Biquad ringEq[2], brightEq[2]; float lastRing = -999.0f, lastBright = -999.0f; double masterRate = 48000.0;
    };
}
