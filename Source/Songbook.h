#pragma once
// Squelchmoth - the Songbook (2.70).
//
// A style record says how a style is built; a random walk over a scale then has to turn that into music, and the
// owner's ear caught it every time: "weak, lazy, not well put together", "sounds like a five year old made it".
// A producer does not walk a scale. He knows the idiom: the vamp a neo-soul keyboard player sits on, the piano
// figure a pain-rap beat is made of, the bass line that makes mobb music mobb music. So the Songbook holds WRITTEN
// loops, each one a whole idea composed by hand in the idiom of one style - drums, bass, chords with their
// comping, a tune and an answer - in a notation short enough to read. build_beat picks one by the seed, moves it
// to the key and tempo of a reference of that style, and arranges it (intro, hooks, verses, drop-outs).
//
// Every loop is original writing. Nothing here is taken from a record: no melody, no chord voicing, no break.
//
// THE NOTATION
//   drum rows   16 steps a bar, bars split by '|'. x hit, X accent, g ghost, . nothing. Hats also: r two
//               thirty-seconds, t three triplet sixteenths across this step and the next.
//   chords      one or two symbols a bar ("i9 | bVImaj7 iv9"), as steps of the key. The numeral is counted on the
//               MAJOR scale, so the flat ones are written flat (bIII, bVI, bVII); small letters are minor.
//               Qualities: 7 9 11 13 6 69 maj7 maj9 sus2 sus4 7sus4 9sus4 add9 dim dim7 m7b5 7#9 7b9 7#5 aug 5.
//   comp        how the chord instrument plays, 16 steps a bar: x strike, X accent, > strike the NEXT chord early,
//               - hold, . silence.
//   lines       bass, tune and answer: "5/2 b7/2 8/4 -/4 5/4" = scale step / length in sixteenths. Steps are
//               counted on the major scale (b3 is the minor third); ' lifts an octave, , drops one; - is a rest;
//               = holds the note before it; ~ in front glides into the note (808s); ! louder, ? softer;
//               a length of t is a triplet eighth (three to the beat). Every bar must add up to 16.

#include <deque>
#include "BeatArchitect.h"

namespace Songbook
{
    struct Song
    {
        const char* style; const char* name;                 // the bank's style group; a working title, never shown as a credit
        bool minor; int bpmLo, bpmHi; double swing; const char* kit;
        const char* kick; const char* snare; const char* clap; const char* hat; const char* open; const char* perc; const char* rim; const char* ride;
        const char* chords; const char* comp; int compStyle; // 0 struck together, 1 rolled bottom to top, 2 one note a strike (arpeggio), 3 piano: left hand roots under the right hand
        const char* bass; bool bass808;
        const char* melody; const char* counter;
        const char* chordSound; const char* padSound; const char* melodySound; const char* counterSound; const char* bassSound;   // a recorded instrument's name, or a synth preset
        double lufs = -10.0;
        int melodyOctave = 0, counterOctave = 0, chordOctave = 0;   // whole octaves up or down from where the part sits by default
        bool verseMelody = false;                            // the tune keeps going, quieter, under the verses (sample-style beats)
        int bassOctave = 0;                                  // for a bass sound that speaks an octave under the key played
        int keyRoot = -1;                                    // a loop written from a heard reference keeps that reference's key (0 = C)
    };

    const std::vector<Song>& songs();                        // SongbookSongs.h

    /** 2.70: loops written from the reference beats heard part by part (the Ears 2 pipeline: a beat tracker for the bar
        lines, the stems apart, the drums read on the grid, the notes of the music transcribed). One line a loop in
        songbook.tsv beside the recorded library; a loop is one reference's drum pattern and chord movement with a new
        tune on the rhythm of its tune. Loaded once. No names and no audio in it. */
    inline const std::vector<Song>& heard()
    {
        static std::vector<Song> all; static std::deque<std::string> text; static bool loaded = false;
        if (loaded) return all;
        loaded = true;
        const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile); juce::File f;
        for (auto c : { exe.getSiblingFile ("Library/songbook.tsv"), exe.getParentDirectory().getSiblingFile ("Resources/Library/songbook.tsv") }) if (! f.existsAsFile() && c.existsAsFile()) f = c;
        for (auto d = exe.getParentDirectory(); ! f.existsAsFile() && d.isDirectory() && d != d.getParentDirectory(); d = d.getParentDirectory())
            if (d.getChildFile ("Resources/library/songbook.tsv").existsAsFile()) f = d.getChildFile ("Resources/library/songbook.tsv");
        if (! f.existsAsFile()) return all;
        juce::StringArray lines; lines.addLines (f.loadFileAsString());
        for (auto& line : lines)
        {
            juce::StringArray c; c.addTokens (line, "\t", ""); if (c.size() < 34 || line.startsWith ("#")) continue;
            auto str = [&] (int i) -> const char* { if (c[i] == "-") return nullptr; text.push_back (c[i].toStdString()); return text.back().c_str(); };
            Song g {};
            g.style = str (0); g.name = str (1); g.minor = c[2] == "1"; g.bpmLo = c[3].getIntValue(); g.bpmHi = c[4].getIntValue(); g.swing = c[5].getDoubleValue(); g.kit = str (6);
            g.kick = str (7); g.snare = str (8); g.clap = str (9); g.hat = str (10); g.open = str (11); g.perc = str (12); g.rim = str (13); g.ride = str (14);
            g.chords = str (15); g.comp = str (16); g.compStyle = c[17].getIntValue(); g.bass = str (18); g.bass808 = c[19] == "1"; g.melody = str (20); g.counter = str (21);
            g.chordSound = str (22); g.padSound = str (23); g.melodySound = str (24); g.counterSound = str (25); g.bassSound = str (26);
            g.lufs = c[27].getDoubleValue(); g.melodyOctave = c[28].getIntValue(); g.counterOctave = c[29].getIntValue(); g.chordOctave = c[30].getIntValue();
            g.verseMelody = c[31] == "1"; g.bassOctave = c[32].getIntValue(); g.keyRoot = c[33].getIntValue();
            if (g.style != nullptr && g.name != nullptr && g.kit != nullptr && g.chords != nullptr) all.push_back (g);
        }
        return all;
    }

    inline juce::String check (const Song& s);

    /** The loops of a style: the ones written from heard references when the style has at least two that are sound,
        the hand-written ones otherwise. */
    inline std::vector<const Song*> forStyle (const juce::String& style)
    {
        std::vector<const Song*> out;
        for (auto& s : heard()) if (style == s.style && check (s).isEmpty()) out.push_back (&s);
        if (out.size() >= 2) return out;
        out.clear();
        for (auto& s : songs()) if (style == s.style) out.push_back (&s);
        return out;
    }

    namespace detail
    {
        struct Ev { double pos = 0, len = 0; int semis = 0; bool rest = false, glide = false; int accent = 0; };   // pos, len in sixteenths from the line's start

        /** A written line as events. bars: how many bars it holds. err: what is wrong with it, empty when sound. */
        inline std::vector<Ev> parseLine (const char* text, int& bars, juce::String& err)
        {
            std::vector<Ev> out; bars = 0; err = {};
            if (text == nullptr || *text == 0) return out;
            juce::StringArray barTexts; barTexts.addTokens (juce::String (text), "|", "");
            static const int major[] = { 0, 2, 4, 5, 7, 9, 11 };
            for (auto& barText : barTexts)
            {
                juce::StringArray toks; toks.addTokens (barText, " ", ""); toks.removeEmptyStrings();
                if (toks.isEmpty()) continue;
                double at = 0;
                for (auto tk : toks)
                {
                    const auto pitch = tk.upToFirstOccurrenceOf ("/", false, false), lenText = tk.fromFirstOccurrenceOf ("/", false, false);
                    const double len = lenText == "t" ? 4.0 / 3.0 : lenText == "h" ? 0.5 : lenText.getDoubleValue();
                    if (len <= 0) { err = "bar " + juce::String (bars + 1) + ": no length in '" + tk + "'"; return out; }
                    Ev e; e.pos = bars * 16.0 + at; e.len = len;
                    if (pitch == "-") e.rest = true;
                    else if (pitch == "=") { if (! out.empty() && ! out.back().rest) out.back().len += len; at += len; continue; }
                    else
                    {
                        int i = 0; int sem = 0;
                        if (pitch[i] == '~') { e.glide = true; ++i; }
                        while (pitch[i] == 'b') { --sem; ++i; }
                        while (pitch[i] == '#') { ++sem; ++i; }
                        const int d = pitch[i] - '1';
                        if (d < 0 || d > 6) { err = "bar " + juce::String (bars + 1) + ": '" + tk + "' is not a scale step"; return out; }
                        sem += major[d]; ++i;
                        for (; i < pitch.length(); ++i)
                        {
                            if (pitch[i] == '\'') sem += 12; else if (pitch[i] == ',') sem -= 12;
                            else if (pitch[i] == '!') e.accent = 1; else if (pitch[i] == '?') e.accent = -1;
                            else { err = "bar " + juce::String (bars + 1) + ": '" + tk + "'"; return out; }
                        }
                        e.semis = sem;
                    }
                    out.push_back (e); at += len;
                }
                if (std::abs (at - 16.0) > 0.02) { err = "bar " + juce::String (bars + 1) + " adds up to " + juce::String (at, 2) + " sixteenths, not 16"; return out; }
                ++bars;
            }
            return out;
        }

        struct Chd { int root = 0; std::vector<int> iv; juce::String suffix; bool minor = false; bool ok = false; };

        inline Chd parseChord (juce::String sym)
        {
            Chd c; sym = sym.trim(); int i = 0, acc = 0;
            while (sym[i] == 'b') { --acc; ++i; } while (sym[i] == '#') { ++acc; ++i; }
            juce::String num; while (juce::String ("ivIV").containsChar (sym[i]) && sym[i] != 0) num << sym[i++];
            static const char* const romans[] = { "i", "ii", "iii", "iv", "v", "vi", "vii" }; static const int steps[] = { 0, 2, 4, 5, 7, 9, 11 };
            int deg = -1; for (int k = 0; k < 7; ++k) if (num.equalsIgnoreCase (romans[k])) deg = k;
            if (deg < 0) return c;
            c.minor = num == num.toLowerCase(); c.root = ((steps[deg] + acc) % 12 + 12) % 12;
            const auto q = sym.substring (i); const int t = c.minor ? 3 : 4; c.suffix = q;
            struct Q { const char* name; std::vector<int> major, minor; };
            static const std::vector<Q> table {
                { "", { 0, 4, 7 }, { 0, 3, 7 } }, { "7", { 0, 4, 7, 10 }, { 0, 3, 7, 10 } }, { "maj7", { 0, 4, 7, 11 }, { 0, 3, 7, 11 } },
                { "9", { 0, 4, 7, 10, 14 }, { 0, 3, 7, 10, 14 } }, { "maj9", { 0, 4, 7, 11, 14 }, { 0, 3, 7, 11, 14 } },
                { "11", { 0, 7, 10, 14, 17 }, { 0, 3, 7, 10, 14, 17 } }, { "13", { 0, 4, 10, 14, 21 }, { 0, 3, 10, 14, 21 } },
                { "6", { 0, 4, 7, 9 }, { 0, 3, 7, 9 } }, { "69", { 0, 4, 7, 9, 14 }, { 0, 3, 7, 9, 14 } },
                { "sus2", { 0, 2, 7 }, { 0, 2, 7 } }, { "sus4", { 0, 5, 7 }, { 0, 5, 7 } }, { "7sus4", { 0, 5, 7, 10 }, { 0, 5, 7, 10 } }, { "9sus4", { 0, 5, 7, 10, 14 }, { 0, 5, 7, 10, 14 } },
                { "add9", { 0, 4, 7, 14 }, { 0, 3, 7, 14 } }, { "dim", { 0, 3, 6 }, { 0, 3, 6 } }, { "dim7", { 0, 3, 6, 9 }, { 0, 3, 6, 9 } }, { "m7b5", { 0, 3, 6, 10 }, { 0, 3, 6, 10 } },
                { "7#9", { 0, 4, 7, 10, 15 }, { 0, 4, 7, 10, 15 } }, { "7b9", { 0, 4, 7, 10, 13 }, { 0, 4, 7, 10, 13 } }, { "7#5", { 0, 4, 8, 10 }, { 0, 4, 8, 10 } },
                { "aug", { 0, 4, 8 }, { 0, 4, 8 } }, { "5", { 0, 7 }, { 0, 7 } }, { "maj7#11", { 0, 4, 7, 11, 18 }, { 0, 4, 7, 11, 18 } } };
            juce::ignoreUnused (t);
            for (auto& e : table) if (q == e.name) { c.iv = c.minor ? e.minor : e.major; c.ok = true; }
            return c;
        }

        /** The chord in the right hand: every note inside one octave around the centre, so chords that follow each
            other share a hand position (the smooth voice leading a keyboard player gets without thinking). With five
            notes or more the root is left to the bass. */
        inline std::vector<int> voicing (const Chd& c, int keyRoot, int centre, bool keepRoot)
        {
            std::vector<int> out;
            const bool drop = c.iv.size() >= 5 && ! keepRoot;
            for (int iv : c.iv)
            {
                if (drop && iv == 0) continue;
                int p = keyRoot + c.root + iv; while (p < centre - 6) p += 12; while (p > centre + 5) p -= 12;
                if (std::find (out.begin(), out.end(), p) == out.end()) out.push_back (p);
            }
            std::sort (out.begin(), out.end());
            return out;
        }

        inline juce::String chordName (const Chd& c, int keyRoot)
        {
            static const char* const names[] = { "C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
            return juce::String (names[(keyRoot + c.root) % 12]) + (c.minor && ! c.suffix.startsWith ("m7b5") && c.suffix != "dim" && c.suffix != "dim7" ? "m" : "") + c.suffix;
        }

        struct Harmony { std::vector<Chd> half; int bars = 0; };   // two slots a bar

        inline Harmony parseChords (const char* text, juce::String& err)
        {
            Harmony h; err = {};
            juce::StringArray barTexts; barTexts.addTokens (juce::String (text != nullptr ? text : ""), "|", "");
            for (auto& bt : barTexts)
            {
                juce::StringArray syms; syms.addTokens (bt, " ", ""); syms.removeEmptyStrings();
                if (syms.isEmpty()) continue;
                if (syms.size() > 2) { err = "chord bar " + juce::String (h.bars + 1) + " has more than two chords"; return h; }
                for (int k = 0; k < 2; ++k)
                {
                    auto c = parseChord (syms[juce::jmin (k, syms.size() - 1)]);
                    if (! c.ok) { err = "chord '" + syms[juce::jmin (k, syms.size() - 1)] + "' in bar " + juce::String (h.bars + 1); return h; }
                    h.half.push_back (c);
                }
                ++h.bars;
            }
            if (h.bars == 0) err = "no chords";
            return h;
        }

        inline juce::StringArray rows (const char* text) { juce::StringArray a; if (text != nullptr && *text != 0) a.addTokens (juce::String (text), "|", ""); a.removeEmptyStrings(); return a; }
    }

    /** What is wrong with a written song (a bar that does not add up, a chord that is not one, a row of the wrong
        length); empty when it is sound. The self-test reads every song through this. */
    inline juce::String check (const Song& s)
    {
        using namespace detail; juce::String err; int bars = 0;
        for (auto row : { s.kick, s.snare, s.clap, s.hat, s.open, s.perc, s.rim, s.ride, s.comp })
            for (auto& r : rows (row)) if (r.length() != 16) return juce::String (s.name) + ": a row of " + juce::String (r.length()) + " steps: " + r;
        parseChords (s.chords, err); if (err.isNotEmpty()) return juce::String (s.name) + ": " + err;
        for (auto line : { s.bass, s.melody, s.counter }) { parseLine (line, bars, err); if (err.isNotEmpty()) return juce::String (s.name) + ": " + err; }
        if (rows (s.kick).isEmpty() || s.bass == nullptr || s.comp == nullptr) return juce::String (s.name) + ": no kick, bass or comp";
        return {};
    }

    /** Is this name one of the recorded instruments? (the names in Resources/library/library.json) */
    inline bool isRecorded (const juce::String& n)
    {
        static const char* const names[] = { "Reed Electric Piano", "FM Electric Piano", "Grand Piano", "Electric Bass", "Upright Bass", "Acoustic Guitar", "String Section", "Pizzicato Strings",
                                             "Harp", "Flute", "Trumpet", "Vibraphone", "Marimba", "Glockenspiel", "Tenor Saxophone", "Kalimba" };
        for (auto* k : names) if (n == k) return true;
        return false;
    }

    /** The notes a recorded instrument has (MIDI); a written line is folded by octaves to stay on it. */
    inline std::pair<int, int> rangeOf (const juce::String& sound)
    {
        struct R { const char* name; int lo, hi; };
        static const R ranges[] = { { "Reed Electric Piano", 28, 96 }, { "FM Electric Piano", 28, 100 }, { "Grand Piano", 24, 104 }, { "Electric Bass", 24, 64 }, { "Upright Bass", 24, 62 },
                                    { "Acoustic Guitar", 40, 88 }, { "String Section", 36, 93 }, { "Pizzicato Strings", 40, 93 }, { "Harp", 30, 100 }, { "Flute", 60, 98 }, { "Trumpet", 52, 86 },
                                    { "Vibraphone", 53, 92 }, { "Marimba", 45, 96 }, { "Glockenspiel", 72, 108 }, { "Tenor Saxophone", 44, 80 }, { "Kalimba", 55, 90 } };
        for (auto& r : ranges) if (sound == r.name) return { r.lo, r.hi };
        return { 24, 103 };
    }

    /** How long a recorded instrument takes to speak, in milliseconds (measured 2.70: a note played on the beat, the time
        to half its level). A player of a wind or a bowed string starts that much early so the note lands on the beat; a
        written line does the same. Struck and plucked instruments speak at once. */
    inline double speaksAfterMs (const juce::String& sound)
    {
        struct L { const char* name; double ms; };
        static const L late[] = { { "Flute", 38.0 }, { "Tenor Saxophone", 34.0 }, { "Trumpet", 28.0 }, { "String Section", 45.0 }, { "Pizzicato Strings", 12.0 } };
        for (auto& l : late) if (sound == l.name) return l.ms;
        return 0.0;
    }

    /** The song, written out as a beat plan in the given key and tempo. maxBars > 0 stops the form there. */
    inline Architect::Plan write (const Song& s, double bpm, int keyRoot, juce::uint32 seed, int maxBars = 0)
    {
        using namespace detail; using namespace Architect;
        enum { nKick = 36, nRim = 37, nSnare = 38, nClap = 39, nHat = 42, nOpen = 46, nCrash = 49, nRide = 51, nPerc = 56 };
        juce::Random rnd ((juce::int64) seed * 2654435761LL + 977);
        auto vel = [&] (int v, int spread) { return juce::jlimit (1, 127, v + rnd.nextInt (spread * 2 + 1) - spread); };
        auto stepBeat = [&] (double sixteenth) { const double i = std::fmod (sixteenth, 16.0); const int whole = (int) std::floor (i + 1e-6);
                                                 const bool odd = std::abs (i - whole) < 1e-3 && whole % 2 == 1;
                                                 return odd ? (whole - 1) * 0.25 + s.swing * 0.5 : i * 0.25; };

        Plan p; p.style = s.style; p.seed = seed; p.lufs = s.lufs; p.fromReference = false;
        p.kit = juce::String (s.kit).upToFirstOccurrenceOf (" - ", false, false) + " - Punch";      // 2.70: short, clicky hits, as the reference beats' drums measure
        p.bpm = juce::jlimit ((double) s.bpmLo, (double) s.bpmHi, bpm > 0 ? bpm : (double) (s.bpmLo + s.bpmHi) / 2); p.swing = s.swing;
        p.minor = s.minor; p.keyRoot = ((keyRoot % 12) + 12) % 12;
        p.keyName = juce::String (SqRef::noteNames[p.keyRoot]) + (p.minor ? " minor" : " major");

        static const SectionSpec form[] = { { "Intro", 4 }, { "Hook", 8 }, { "Verse", 16 }, { "Hook", 8 }, { "Verse", 16 }, { "Hook", 16 }, { "Outro", 4 } };
        { int bar = 1; for (auto& f : form) { if (maxBars > 0 && bar - 1 + f.bars > maxBars) break; p.sections.push_back ({ f.name, bar, f.bars }); bar += f.bars; }
          if (p.sections.empty()) p.sections.push_back ({ "Hook", 1, juce::jmax (4, maxBars) }); }
        p.totalBars = p.sections.back().bar - 1 + p.sections.back().bars;

        juce::String err; int bassBars = 0, melBars = 0, cntBars = 0;
        const auto harm = parseChords (s.chords, err);
        const auto bassLine = parseLine (s.bass, bassBars, err), tune = parseLine (s.melody, melBars, err), answer = parseLine (s.counter, cntBars, err);
        const auto kickR = rows (s.kick), snareR = rows (s.snare), clapR = rows (s.clap), hatR = rows (s.hat), openR = rows (s.open), percR = rows (s.perc), rimR = rows (s.rim), rideR = rows (s.ride), compR = rows (s.comp);
        if (harm.bars == 0) return p;
        for (int b = 0; b < harm.bars; ++b) { p.chordNames.add (chordName (harm.half[(size_t) b * 2], p.keyRoot)); if (harm.half[(size_t) b * 2 + 1].root != harm.half[(size_t) b * 2].root || harm.half[(size_t) b * 2 + 1].suffix != harm.half[(size_t) b * 2].suffix) p.chordNames.add (chordName (harm.half[(size_t) b * 2 + 1], p.keyRoot)); }

        // where each part sits. The tonic of the tune lies between G4 and F#5, the answer an octave under it, the chords
        // around middle D, the bass tonic between G1 and F#2.
        const int tonicHi = 60 + p.keyRoot + (p.keyRoot >= 7 ? 0 : 12);
        const int melBase = tonicHi + 12 * s.melodyOctave, cntBase = tonicHi - 12 + 12 * s.counterOctave, centre = 62 + 12 * s.chordOctave;
        int bassBase = 24 + p.keyRoot; if (bassBase < 31) bassBase += 12;      // G1 .. F#2: a written line can reach a fifth under the tonic and stay above D1
        bassBase += 12 * s.bassOctave;
        // 2.70: an 808 sits where the 808s of the reference beats sit - their deep sub (20 to 45 Hz) carries about a sixth of
        // the whole mix, ours carried a hundredth: the tonic an octave lower, between C1 (33 Hz) and B1 (62 Hz)
        if (s.bass808) bassBase = 24 + p.keyRoot;

        auto sound = [] (const char* name, const char* fallback) { return juce::String (name != nullptr && *name != 0 ? name : fallback); };
        auto track = [&] (const char* name, const char* role, const char* snd, const char* synthFallback, double db, double pan)
        {
            const auto want = sound (snd, synthFallback);
            Track t { name, role, "Pollen", isRecorded (want) ? juce::String (synthFallback) : want, db, pan, {} };
            if (isRecorded (want)) t.recorded = want;
            else if (want.contains (": ")) { t.instrument = want.upToFirstOccurrenceOf (": ", false, false); t.preset = want.fromFirstOccurrenceOf (": ", false, false); }   // "Sim Moth: Whistle" - another of the built-in synths
            return t;
        };
        const auto melRange = rangeOf (sound (s.melodySound, "")), cntRange = rangeOf (sound (s.counterSound, "")), bassRange = rangeOf (sound (s.bassSound, ""));
        const double beatsPerMs = p.bpm / 60000.0, melEarly = speaksAfterMs (sound (s.melodySound, "")) * beatsPerMs, cntEarly = speaksAfterMs (sound (s.counterSound, "")) * beatsPerMs, chordEarly = speaksAfterMs (sound (s.chordSound, "")) * beatsPerMs;
        Track drums { "Drums", "drums", "kit", s.kit, -7.0, 0.0, {} };
        Track sub { "808", "808", "Moth 808", "Long Trap 808", -8.0, 0.0, {} };   // 2.70: the 808s of the reference beats carry about 8 dB more grit above 150 Hz than the plain one, and hold
        Track bass = track ("Bass", "bass", s.bassSound, "Pluck Bass Soft", -10.0, 0.0);
        Track keys = track ("Chords", "chords", s.chordSound, "Electric Piano", -13.0, -0.1);
        Track pad = track ("Pad", "pad", s.padSound, "Warm Analog Pad", -19.0, 0.15);
        Track lead = track ("Melody", "melody", s.melodySound, "Soft Keys", -14.0, 0.1);
        Track counter = track ("Counter", "counter", s.counterSound, "Harp", -17.0, -0.25);

        auto line = [&] (Clip& into, const std::vector<Ev>& evs, int lineBars, int songBar, int secBar, int base, int v0, bool glides, double untilStep, int lo, int hi, double early = 0.0)
        {
            if (lineBars <= 0) return;
            const int lb = songBar % lineBars;
            for (auto& e : evs)
            {
                if (e.rest || e.pos < lb * 16.0 - 1e-6 || e.pos >= (lb + 1) * 16.0 - 1e-6) continue;
                const double in = e.pos - lb * 16.0; if (in >= untilStep) continue;
                const double start = secBar * 4.0 + stepBeat (in), endStep = untilStep < 16.0 ? juce::jmin (in + e.len, untilStep) : in + e.len;   // a held note may cross the bar line
                const double len = (endStep >= 16.0 ? 4.0 + (endStep - 16.0) * 0.25 : stepBeat (endStep)) - stepBeat (in);
                int pitch = base + e.semis; while (pitch < lo) pitch += 12; while (pitch > hi) pitch -= 12;
                if (glides && e.glide && ! into.notes.empty() && into.notes.back().start < start) into.notes.back().length = juce::jmax (into.notes.back().length, start - into.notes.back().start + 0.12);
                into.notes.push_back ({ pitch, juce::jmax (0.0, start - early + (glides ? 0.0 : (rnd.nextDouble() - 0.5) * 0.012)), juce::jmax (0.12, len * (glides ? 1.0 : 0.94) - (glides ? 0.02 : 0.0)), vel (v0 + e.accent * 14, 5) });
            }
        };

        for (size_t si = 0; si < p.sections.size(); ++si)
        {
            const auto& sec = p.sections[si]; const juce::String nm = sec.name;
            const bool intro = nm == "Intro", hook = nm == "Hook", verse = nm == "Verse", outro = nm == "Outro";
            const bool nextIsHook = si + 1 < p.sections.size() && p.sections[si + 1].name == "Hook";
            Clip dc { sec.bar, sec.bars, nm + " drums", {} }, sc { sec.bar, sec.bars, nm + " 808", {} }, bc { sec.bar, sec.bars, nm + " bass", {} }, kc { sec.bar, sec.bars, nm + " chords", {} },
                 pc { sec.bar, sec.bars, nm + " pad", {} }, lc { sec.bar, sec.bars, nm + " melody", {} }, cc { sec.bar, sec.bars, nm + " counter", {} };
            for (int b = 0; b < sec.bars; ++b)
            {
                const double b0 = b * 4.0; const bool lastBar = b == sec.bars - 1, drop = lastBar && nextIsHook && ! intro;
                const double until = drop ? 8.0 : 16.0;                       // the half bar of air before a hook
                const bool drumsHere = hook || verse, secondHalf = b >= sec.bars / 2;
                auto rowAt = [&] (const juce::StringArray& r) { return r.isEmpty() ? juce::String() : r[b % r.size()]; };

                if (drumsHere)
                {
                    if (b == 0) dc.notes.push_back ({ nCrash, b0, 1.0, hook ? 108 : 88 });
                    const auto k = rowAt (kickR), sn = rowAt (snareR), cl = rowAt (clapR), h = rowAt (hatR), op = rowAt (openR), pe = rowAt (percR), ri = rowAt (rimR), rd = rowAt (rideR);
                    for (int i = 0; i < 16; ++i)
                    {
                        if (i >= until) { if (i == 12 && drop) { if (sn.isNotEmpty()) dc.notes.push_back ({ nSnare, b0 + 3.0, 0.25, 104 }); else if (cl.isNotEmpty()) dc.notes.push_back ({ nClap, b0 + 3.0, 0.25, 104 }); } continue; }
                        const double t = b0 + stepBeat (i);
                        auto hit = [&] (const juce::String& row, int note, int loud, int soft, int ghost, double len)
                        {
                            if (i >= row.length()) return; const auto c = row[i];
                            if (c == 'X') dc.notes.push_back ({ note, t, len, vel (loud, 4) }); else if (c == 'x') dc.notes.push_back ({ note, t, len, vel (soft, 5) }); else if (c == 'g') dc.notes.push_back ({ note, t, len, vel (ghost, 6) });
                        };
                        hit (k, nKick, 120, 110, 78, 0.25); hit (sn, nSnare, 118, 108, 42, 0.25); hit (cl, nClap, 110, 98, 50, 0.25);
                        hit (ri, nRim, 96, 82, 50, 0.2); hit (rd, nRide, 92, 76, 52, 0.4);
                        if (hook || secondHalf) hit (pe, nPerc, 88, 72, 48, 0.2);
                        hit (op, nOpen, 96, 84, 56, 0.5);
                        // the turn at the end of every eight bars: the hats break into a roll and a ghost stroke leads back in
                        const bool turn = b % 8 == 7 && ! drop && ! lastBar && h.containsChar ('x');
                        if (turn && i == 15 && (sn.isNotEmpty() || cl.isNotEmpty())) dc.notes.push_back ({ sn.isNotEmpty() ? (int) nSnare : (int) nClap, t, 0.2, vel (58, 5) });
                        if (turn && (i == 12 || i == 14)) { dc.notes.push_back ({ nHat, b0 + i * 0.25, 0.08, vel (90, 4) }); dc.notes.push_back ({ nHat, b0 + i * 0.25 + 0.125, 0.08, vel (72, 4) }); }
                        else if (i < h.length())
                        {
                            const auto c = h[i];
                            if (c == 'r') { dc.notes.push_back ({ nHat, b0 + i * 0.25, 0.08, vel (84, 4) }); dc.notes.push_back ({ nHat, b0 + i * 0.25 + 0.125, 0.08, vel (66, 4) }); }
                            else if (c == 't') for (int q = 0; q < 3; ++q) dc.notes.push_back ({ nHat, b0 + i * 0.25 + q * (0.5 / 3.0), 0.07, vel (88 - q * 9, 3) });
                            else hit (h, nHat, 102, 82, 52, 0.2);
                        }
                    }
                }

                // the bass: an 808 or a played bass, as written
                if (drumsHere)
                {
                    if (s.bass808) line (sc, bassLine, bassBars, b, b, bassBase, 112, true, until, 22, 50);
                    else           line (bc, bassLine, bassBars, b, b, bassBase, 100, false, until, juce::jmax (24, bassRange.first) + 12 * s.bassOctave, (isRecorded (sound (s.bassSound, "")) ? bassRange.second : 58) + 12 * s.bassOctave);
                }

                // the chords
                {
                    const auto comp = rowAt (compR); const int hb = (b % harm.bars) * 2;
                    const int base = intro || outro ? 70 : hook ? 86 : 76;
                    int arpAt = 0;
                    for (int i = 0; i < 16 && i < comp.length(); ++i)
                    {
                        const auto c = comp[i]; if (c != 'x' && c != 'X' && c != '>') continue;
                        int slot = hb + (i >= 8 ? 1 : 0); if (c == '>') slot = (slot + 1) % (int) harm.half.size();
                        const auto& ch = harm.half[(size_t) slot];
                        int end = i + 1; while (end < 16 && end < comp.length() && comp[end] == '-') ++end;
                        const double t = juce::jmax (0.0, b0 + stepBeat (i) - chordEarly), len = juce::jmax (0.15, (end >= 16 ? 4.0 : stepBeat (end)) - stepBeat (i) - 0.03);
                        const auto v = voicing (ch, p.keyRoot, centre, s.compStyle == 3 || s.compStyle == 2);
                        const int accent = c == 'X' ? 10 : c == '>' ? -8 : 0;
                        if (s.compStyle == 2)
                        {
                            static const int order[] = { 0, 1, 2, 3, 2, 1 }; const int n = (int) v.size();
                            const int idx = juce::jmin (n - 1, order[arpAt % 6] % juce::jmax (1, n)); ++arpAt;
                            kc.notes.push_back ({ v[(size_t) idx], t, juce::jmax (len, 0.9), vel (base + accent + (idx == n - 1 ? 6 : 0), 5) });
                            continue;
                        }
                        if (s.compStyle == 3 && (i == 0 || i == 8 || c == '>'))
                        {
                            int r = 36 + p.keyRoot + ch.root; while (r > 47) r -= 12;
                            kc.notes.push_back ({ r, t, len, vel (base + accent - 2, 4) }); kc.notes.push_back ({ r + 12, t, len, vel (base + accent - 8, 4) });
                        }
                        const double spread = s.compStyle == 1 ? 0.04 : 0.006;
                        for (size_t q = 0; q < v.size(); ++q)
                            kc.notes.push_back ({ v[q], t + (double) q * spread, juce::jmax (0.12, len - (double) q * spread), vel (base + accent - 6 + (q + 1 == v.size() ? 10 : (int) q * 2), 4) });
                    }
                    if (s.padSound != nullptr && *s.padSound != 0 && (hook || intro || outro))
                        for (int half = 0; half < 2; ++half)
                        {
                            const auto& ch = harm.half[(size_t) hb + (size_t) half];
                            if (half == 1 && ch.root == harm.half[(size_t) hb].root && ch.suffix == harm.half[(size_t) hb].suffix) { for (auto& n : pc.notes) if (n.start >= b0 - 1e-6 && n.start < b0 + 0.01) n.length = 3.95; continue; }
                            auto v = voicing (ch, p.keyRoot, centre + 7, false); if (v.size() > 3) v.erase (v.begin(), v.end() - 3);
                            for (int n : v) pc.notes.push_back ({ n, b0 + half * 2.0, 1.95, vel (58, 3) });
                        }
                }

                // the tune and its answer
                const bool tuneHere = hook || outro || (intro && tune.size() > 0) || (verse && s.verseMelody);
                if (tuneHere && ! tune.empty()) line (lc, tune, melBars, b, b, melBase, hook ? 98 : verse ? 74 : 82, false, 16.0, melRange.first, melRange.second, melEarly);
                const bool answerHere = (hook && (secondHalf || si + 2 >= p.sections.size())) || (verse && secondHalf) || (intro && tune.empty());   // the answer comes in half way through a hook: the hook grows
                if (answerHere && ! answer.empty()) line (cc, answer, cntBars, b, b, cntBase, hook ? 82 : 72, false, 16.0, cntRange.first, cntRange.second, cntEarly);
            }
            auto keep = [] (Track& t, Clip& c) { if (! c.notes.empty()) t.clips.push_back (std::move (c)); };
            keep (drums, dc); keep (sub, sc); keep (bass, bc); keep (keys, kc); keep (pad, pc); keep (lead, lc); keep (counter, cc);
        }
        for (auto& c : drums.clips) mergeDrumTies (c.notes);
        for (auto* t : { &drums, &sub, &bass, &keys, &pad, &lead, &counter }) if (! t->clips.empty()) p.tracks.push_back (std::move (*t));
        return p;
    }
}

#include "SongbookSongs.h"
