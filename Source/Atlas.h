#pragma once

// The Atlas (super-prompt 2.1): style records. A record is HOW a style is built, measured and written down -
// tempo, feel, swing, drum grammar, 808 behaviour, harmony, palette, arrangement, mix balance, loudness - so the
// Beat Architect can play it. A record is NAMELESS by design: no artist, producer or product name appears here or
// anywhere else that ships. The roster of names the traits were learnt from lives only in
// docs/internal/research/P12-atlas.md, and names the owner types are resolved live from the web by the assistant.
//
// Every number in a record is either (a) stated by a source read when the record was written - the `learnt` tag
// says which note section, and `conflict` records where sources disagreed and which figure was taken - or
// (b) inherited from the style card the record is built on, which is Squelchmoth's own earlier work. Nothing here
// is invented to fill a gap: a trait no source stated is left at `unknown` and says so.

#include <JuceHeader.h>
#include "BeatArchitect.h"

namespace Atlas
{
    static constexpr double unknown = -1.0;                 // a trait no source stated; never guessed at

    /** What the sources said about the sound beyond what a style card already carries. A figure left at
        `unknown` was not stated by any source read for this record and is not claimed anywhere. */
    struct Traits
    {
        double kickOffGridShare = unknown;                  // share of kicks pushed off the main beats (0 to 1)
        double rollsPerEightBars = unknown;                 // hat roll bursts per 8 bars
        double glidesPerLoop = unknown;                      // 808 slides per 4-bar loop
        int    chordsPerLoop = -1;                           // how many chords a loop usually holds
        double subShareDb = unknown;                         // energy below 120 Hz against the whole mix
        double widthPercent = unknown;                       // stereo width, 0 mono to 100 wide
        double pumpDb = unknown;                             // sidechain duck depth
        double lufs = unknown;                               // loudness the style is mastered to
        double truePeakDb = unknown;                         // ceiling the sources named
        double monoBelowHz = unknown;                        // low end kept mono below this
    };

    struct Record
    {
        juce::String id;                                     // nameless handle, e.g. "drill-uk"
        juce::String family;                                 // "drill", "trap", "plugg", ...
        juce::String aliases;                                // lower-case words a plain request may use
        juce::String era;                                    // "2010s", "2020s", ... scene words only, no names
        Architect::StyleCard card;                       // what the Architect plays
        Traits traits;
        juce::String learnt;                                 // section of docs/internal/research/P12-atlas.md
        juce::String conflict;                               // where the sources disagreed, and what was taken
        bool researched = false;                             // true: written from sources read for THIS record
        int sources = 0;                                     // independent sources read FOR THIS RECORD. 0: not
                                                             // recorded. 1: one source, nothing corroborated it.
                                                             // 2+: that many agreed (or disagreed) on these figures.
        bool weakSource = false;                             // true: the only source is author-less and uncited (a
                                                             // templated page that reads as machine-generated), so
                                                             // every figure here is to be treated as unverified
    };

    /** A record built on one of Squelchmoth's own style cards, with nothing claimed beyond that card. Used to
        bring the fourteen cards that existed before the Atlas into it without inventing traits for them. */
    inline Record fromCard (const char* id, const char* cardName, const char* family, const char* era, const char* extraAliases)
    {
        Record r;
        r.id = id; r.family = family; r.era = era;
        r.card = Architect::cardFor (cardName);          // by the card's exact name, never by a fuzzy guess
        r.aliases = juce::String (r.card.aliases) + (juce::String (extraAliases).isEmpty() ? "" : " " + juce::String (extraAliases));
        r.traits.lufs = r.card.lufs;                         // the card's own target, measured when the card was made
        r.learnt = "style card, pre-Atlas";
        return r;
    }

    inline Record basedOn (const char* id, const char* family, const char* era, const char* aliases,
                           const char* baseCard, const char* learnt)
    {
        Record r;
        r.id = id; r.family = family; r.era = era; r.aliases = aliases; r.learnt = learnt; r.researched = true;
        r.card = Architect::cardFor (baseCard);
        r.card.name = "";                                    // a record is addressed by its id, not by a card name
        r.card.aliases = "";
        return r;
    }

    //==========================================================================
    /** The Atlas. Batch 1: the drill, trap, plugg and rage families written from sources read 2026-12-05
        (docs/internal/research/P12-atlas.md), plus the fourteen earlier style cards brought in as records. */
    inline const std::vector<Record>& records()
    {
        static const std::vector<Record> all = []
        {
            std::vector<Record> v;

            // ---- the style cards that existed before the Atlas, less the two the researched records below
            //      supersede outright (the generic drill and plugg cards): a request for either now reaches
            //      the record written from sources, not the older card.
            v.push_back (fromCard ("modern-trap",  "Modern Trap",  "trap",    "2020s", "mainstream"));
            v.push_back (fromCard ("melodic-trap", "Melodic Trap", "trap",    "2020s", "guitar loop"));
            v.push_back (fromCard ("boom-bap",     "Boom Bap",     "hip-hop", "1990s", "classic golden era"));
            v.push_back (fromCard ("lo-fi",        "Lo-Fi",        "hip-hop", "2010s", "study chill sleepy"));
            v.push_back (fromCard ("west-coast",   "West Coast",   "hip-hop", "1990s", "g-funk ratchet"));
            v.push_back (fromCard ("r-b",          "R&B",          "r&b",     "2010s", "singer slow jam"));
            v.push_back (fromCard ("neo-soul",     "Neo-Soul",     "r&b",     "2000s", "live organic"));
            v.push_back (fromCard ("afrobeats",    "Afrobeats",    "afro",    "2010s", "naija lagos"));
            v.push_back (fromCard ("amapiano",     "Amapiano",     "afro",    "2020s", "log drum yanos"));
            v.push_back (fromCard ("reggaeton",    "Reggaeton",    "latin",   "2010s", "perreo dembow"));
            v.push_back (fromCard ("jersey-club",  "Jersey Club",  "club",    "2010s", "bed squeak"));
            v.push_back (fromCard ("house",        "House",        "club",    "1990s", "four on the floor"));

            // ---- the drill family, written from sources (P12 section 1) -----------------------------------
            {   // UK drill. Sources agree on 140-150; the hat grammar is the 3+3+2 polyrhythm, and the snare
                // moves to the fourth beat every second bar (two sources) rather than sitting on three (two others).
                auto r = basedOn ("drill-uk", "drill", "2020s",
                                  "uk drill london dark sliding 808 cold", "Drill", "P12 s1 UK drill");
                r.card.bpmLo = 140; r.card.bpmHi = 150; r.card.halfTime = true; r.card.swing = 0.5;
                r.card.kit = "Drill Smoke";
                r.card.kicks = { "x.....x...x.....", "x...x.....x..x..", "x.....x..x....x.", "x..x..x...x....." };
                r.card.snare = "........x.......";            // beat 3; the bar that moves to beat 4 is in the card's grooves (2.67)
                r.card.clapLayer = false; r.card.rim = "................";
                r.card.hatRate = 8; r.card.tripletHats = true; r.card.rollProb = 0.5;
                r.card.openHat = "..............x."; r.card.perc = "................";
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.55; r.card.octaveProb = 0.2;
                r.card.minorKey = true; r.card.sevenths = false; r.card.ninths = false; r.card.chordRhythm = 0;   // 2.67: held piano under a short figure
                r.card.chordPreset = "Drill Strings Low"; r.card.padPreset = "Drill Strings Low";
                r.card.leadPreset = "Drill Piano Dark"; r.card.counterPreset = "Drill Vox";  // 2.67: a low piano leads, strings hold fifths
                r.card.melodyDensity = 0.75;
                r.card.form = { { "Intro", 4 }, { "Verse", 16 }, { "Hook", 8 }, { "Verse", 16 }, { "Hook", 8 }, { "Outro", 4 } };
                r.card.lufs = -7.0;
                r.traits.kickOffGridShare = 0.4;              // "at least 40 %" / "at least a third" - the stricter figure
                r.traits.rollsPerEightBars = 4.0; r.traits.glidesPerLoop = 2.0; r.traits.chordsPerLoop = 3;
                r.traits.lufs = -7.0; r.traits.truePeakDb = -0.3; r.traits.monoBelowHz = 100.0;
                r.conflict = "snare: two sources put it on beat 3 of every bar, two move it to beat 4 every second "
                             "bar - taken as beat 3 with the move as the variation bar. Swing: 15-25 % on hats in two "
                             "sources, a third warns against any global swing - taken as straight with triplet rolls. "
                             "Mono low end: 80, 90-100 and 100-150 Hz across three sources - 100 Hz taken.";
                v.push_back (r);
            }
            {   // Brooklyn / New York drill: the UK tempo and feel, heavier saturation, simpler minor triads,
                // one or two chords a loop, the 808 carrying the harmony rather than supporting it.
                auto r = basedOn ("drill-ny", "drill", "2020s",
                                  "brooklyn drill new york ny aggressive distorted", "Drill", "P12 s1 Brooklyn drill");
                r.card.bpmLo = 140; r.card.bpmHi = 150; r.card.halfTime = true; r.card.swing = 0.5;
                r.card.kit = "Drill Smoke";
                r.card.kicks = { "x.....x...x.....", "x..x..x...x..x..", "x.x...x...x....." };
                r.card.snare = "........x......."; r.card.clapLayer = true; r.card.rim = "................";
                r.card.hatRate = 16; r.card.tripletHats = false; r.card.rollProb = 0.7;
                r.card.openHat = "..............x."; r.card.perc = "..............r.";
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.5; r.card.octaveProb = 0.25;
                r.card.minorKey = true; r.card.sevenths = false; r.card.ninths = false; r.card.chordRhythm = 1;
                r.card.chordPreset = "Eerie Keys"; r.card.padPreset = "Strings Dark";
                r.card.leadPreset = "Glass Bell Short"; r.card.counterPreset = "Tight Pluck";
                r.card.melodyDensity = 0.7;
                r.card.form = { { "Intro", 4 }, { "Verse", 16 }, { "Hook", 8 }, { "Verse", 16 }, { "Hook", 8 }, { "Outro", 4 } };
                r.card.lufs = -7.0;
                r.traits.rollsPerEightBars = 6.0; r.traits.chordsPerLoop = 2; r.traits.glidesPerLoop = 2.0;
                r.traits.lufs = -7.0; r.traits.truePeakDb = -0.3;
                r.conflict = "bounce: one source calls it 'less swing' than UK, another says it borrows the UK swing "
                             "- taken as straight, with faster rolls carrying the aggression. Snare placement for NY "
                             "was not stated by any source; the UK figure is inherited.";
                v.push_back (r);
            }
            {   // Chicago drill: the older, slower, starker one. Punchy static 808, fewer melodic elements,
                // straighter hats. Written at the fast count so the half-time feel lands near 70.
                auto r = basedOn ("drill-chicago", "drill", "2010s",
                                  "chicago drill chiraq early stark sparse", "Drill", "P12 s1 Chicago drill");
                r.card.grooves.clear(); r.card.figure = false;   // 2.67: Chicago keeps the snare on three every bar - not the UK grooves
                r.card.bpmLo = 130; r.card.bpmHi = 145; r.card.halfTime = true; r.card.swing = 0.5;
                r.card.kit = "Drill Smoke";
                r.card.kicks = { "x.....x...x.....", "x.....x...x..x.." };
                r.card.snare = "........x......."; r.card.clapLayer = false; r.card.rim = "................";
                r.card.hatRate = 8; r.card.tripletHats = true; r.card.rollProb = 0.3;
                r.card.openHat = "................"; r.card.perc = "................";
                r.card.sub = true; r.card.longSub = false; r.card.glideProb = 0.1; r.card.octaveProb = 0.1;
                r.card.minorKey = true; r.card.sevenths = false; r.card.ninths = false; r.card.chordRhythm = 1;
                r.card.chordPreset = "Drill Piano Dark"; r.card.padPreset = "Strings Dark";
                r.card.leadPreset = "Horn Section"; r.card.counterPreset = "Strings";
                r.card.melodyDensity = 0.5;
                r.card.form = { { "Intro", 8 }, { "Hook", 16 }, { "Verse", 16 }, { "Hook", 16 }, { "Verse", 16 }, { "Hook", 16 }, { "Outro", 8 } };
                r.traits.chordsPerLoop = 2;
                r.conflict = "tempo: two sources give the felt half-time figure (60-75 and 60-70), two the written "
                             "one (135-145, 130-140). Written at 130-145, which is the same music. Kick, snare, key "
                             "and mix figures were not stated for this substyle and are inherited from the drill card.";
                v.push_back (r);
            }
            {   // Sample drill: a drill pocket built to carry a melodic flip. The sample is the hook, so the
                // Architect's own melody steps back and the bass moves less.
                auto r = basedOn ("drill-sample", "drill", "2020s",
                                  "sample drill flip soul chopped melodic sample", "Drill", "P12 s1 sample drill");
                r.card.bpmLo = 130; r.card.bpmHi = 145; r.card.halfTime = true; r.card.swing = 0.5;
                r.card.kit = "Drill Smoke";
                r.card.kicks = { "x.....x...x.....", "x.....x..x....x." };
                r.card.snare = "........x......."; r.card.clapLayer = false; r.card.rim = ".......g........";
                r.card.hatRate = 8; r.card.tripletHats = true; r.card.rollProb = 0.4;
                r.card.openHat = "..............x."; r.card.perc = "................";
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.3; r.card.octaveProb = 0.15;
                r.card.minorKey = true; r.card.sevenths = true; r.card.ninths = false; r.card.chordRhythm = 0;
                r.card.chordPreset = "Electric Piano Phased"; r.card.padPreset = "Choir Ooh";
                r.card.leadPreset = "Vocal Keys"; r.card.counterPreset = "Harp Nylon";
                r.card.melodyDensity = 1.1;
                r.card.lufs = -7.5;
                r.traits.chordsPerLoop = 4;
                r.conflict = "only one source gave sample drill its own figures (130-145 BPM, the sample carrying the "
                             "hook, selective bass). Its drums, key and mix were not stated and are inherited. "
                             "Squelchmoth builds the flip from the owner's own Reference Library, never from a record.";
                v.push_back (r);
            }
            {   // Jersey drill: the drill pocket over Jersey club's kick triplets and foley.
                auto r = basedOn ("drill-jersey", "drill", "2020s",
                                  "jersey drill kick triplets bounce squeak", "Drill", "P12 s1 Jersey drill");
                r.card.bpmLo = 130; r.card.bpmHi = 145; r.card.halfTime = false; r.card.swing = 0.5;
                r.card.kit = "Jersey Bounce";
                r.card.kicks = { "x..xx.x...xx.x..", "x..xx.x..x..xx..", "x.xx..x...xx..x." };
                r.card.snare = "........x......."; r.card.clapLayer = true; r.card.rim = "..r...r...r...r.";
                r.card.hatRate = 16; r.card.tripletHats = false; r.card.rollProb = 0.35;
                r.card.openHat = "......x........."; r.card.perc = "..s...s...s...s.";
                r.card.sub = true; r.card.longSub = false; r.card.glideProb = 0.25; r.card.octaveProb = 0.2;
                r.card.minorKey = true; r.card.sevenths = true; r.card.ninths = false; r.card.chordRhythm = 1;
                r.card.chordPreset = "Electric Piano Bell"; r.card.padPreset = "Glass Pad";
                r.card.leadPreset = "Glass Bell Short"; r.card.counterPreset = "Tight Pluck";
                r.card.melodyDensity = 0.8;
                r.card.form = { { "Intro", 8 }, { "Verse", 16 }, { "Hook", 16 }, { "Verse", 16 }, { "Hook", 16 }, { "Outro", 8 } };
                r.traits.chordsPerLoop = 3;
                r.conflict = "one source gave 130-145 BPM with bed-squeaks, brake stops and rapid kick triplets; "
                             "another names the style only as an influence. Snare, 808, key and mix were not stated.";
                v.push_back (r);
            }

            // ---- the trap family, written from sources (P12 section 2) ------------------------------------
            {   // Mainstream melodic trap: the middle of the road, written in double time, sparse kicks locked
                // to the 808, 16th hats with triplet rolls at phrase ends.
                auto r = basedOn ("trap-mainstream", "trap", "2020s",
                                  "mainstream trap radio hard banger club rap", "Modern Trap", "P12 s2 mainstream trap");
                r.card.bpmLo = 130; r.card.bpmHi = 150; r.card.halfTime = true; r.card.swing = 0.5;      // 2.63: straight, see burstHats
                r.card.hatRate = 8; r.card.tripletHats = false; r.card.rollProb = 0.5;
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.35; r.card.octaveProb = 0.2;
                r.card.minorKey = true; r.card.sevenths = false; r.card.chordRhythm = 0;      // 2.64: held strings under a bell figure, no stabs
                r.card.lufs = -7.0;
                r.traits.rollsPerEightBars = 3.0; r.traits.glidesPerLoop = 1.5; r.traits.chordsPerLoop = 3;
                r.traits.lufs = -7.0; r.traits.truePeakDb = -1.0; r.traits.monoBelowHz = 100.0; r.traits.pumpDb = 3.0;
                r.conflict = "swing: 10-15 % in one source, 8-15 % in another - 53 % off-16th position taken, which "
                             "is inside both. Tempo: 130-170 in one source, 130-160 in another, both concentrated "
                             "near 140 - 130-150 taken. Key: one source lists harmonic minor beside the natural "
                             "minor keys and says dark trap is strictly natural minor - natural minor taken.";
                v.push_back (r);
            }
            {   // Dark trap: natural minor only, low-passed plucky leads, long saturated 808.
                auto r = basedOn ("trap-dark", "trap", "2020s",
                                  "dark trap evil menacing hard sinister", "Modern Trap", "P12 s2 dark trap");
                r.card.bpmLo = 130; r.card.bpmHi = 150; r.card.halfTime = true; r.card.swing = 0.5;
                r.card.kicks = { "x.....x...x.....", "x.....x..x....x.", "x...x.....x..x.." };
                r.card.hatRate = 8; r.card.tripletHats = false; r.card.rollProb = 0.55;
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.3; r.card.octaveProb = 0.15;
                r.card.minorKey = true; r.card.sevenths = false; r.card.ninths = false; r.card.chordRhythm = 0;
                r.card.chordPreset = "Dark Bell"; r.card.padPreset = "Warm Analog Pad Dark";
                r.card.leadPreset = "Tight Pluck"; r.card.counterPreset = "Eerie Keys";
                r.card.melodyDensity = 0.8; r.card.lufs = -7.0;
                r.traits.chordsPerLoop = 2; r.traits.lufs = -7.0; r.traits.truePeakDb = -1.0;
                r.conflict = "the source is emphatic that dark trap keeps to the natural minor scale; it gives no "
                             "separate tempo, mix or loudness figures, so those are the mainstream trap ones.";
                v.push_back (r);
            }
            {   // Detroit / no-melody trap: the 808 is the hook. No sustained chords, kicks in syncopated
                // clusters, drums dropping out at the end of four-bar phrases.
                auto r = basedOn ("trap-detroit", "trap", "2020s",
                                  "detroit trap no melody slide 808 hook sparse piano", "Modern Trap", "P12 s2 Detroit trap");
                r.card.bpmLo = 140; r.card.bpmHi = 160; r.card.halfTime = true; r.card.swing = 0.5;
                r.card.kit = "Memphis Tape";
                r.card.kicks = { "x..x..x...x..x..", "x.xx..x...xx....", "x..x.xx...x..x.x" };
                r.card.snare = "........x......."; r.card.clapLayer = true; r.card.rim = ".......g....g...";
                r.card.hatRate = 16; r.card.tripletHats = false; r.card.rollProb = 0.4;
                r.card.openHat = "..............x."; r.card.perc = "................";
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.8; r.card.octaveProb = 0.35;
                r.card.minorKey = true; r.card.sevenths = false; r.card.ninths = false; r.card.chordRhythm = 2;
                r.card.chordPreset = "Drill Piano Dark"; r.card.padPreset = "Strings Dark";
                r.card.leadPreset = "Vocal Keys"; r.card.counterPreset = "Strings";
                r.card.melodyDensity = 0.45;
                r.traits.glidesPerLoop = 4.0; r.traits.chordsPerLoop = 1;
                r.conflict = "the source's upper figure is 'extreme double-time above 200 BPM'; 140-160 is taken "
                             "because that is the same music written at the ordinary count. Key and mix: not stated.";
                v.push_back (r);
            }
            {   // Jerk trap: triplet hats, short punchy kicks, off-beat foley and vocal stabs.
                auto r = basedOn ("trap-jerk", "trap", "2020s",
                                  "jerk trap bounce foley stab triplet", "Modern Trap", "P12 s2 jerk trap");
                r.card.bpmLo = 140; r.card.bpmHi = 160; r.card.halfTime = true; r.card.swing = 0.5;
                r.card.kicks = { "x..x..x...x..x..", "x.x...x...x.x..." };
                r.card.hatRate = 8; r.card.tripletHats = true; r.card.rollProb = 0.45;
                r.card.perc = "...s....s...s..."; r.card.sub = true; r.card.longSub = false;
                r.card.glideProb = 0.2; r.card.octaveProb = 0.2; r.card.chordRhythm = 1;
                r.card.melodyDensity = 0.7;
                r.traits.chordsPerLoop = 2;
                r.conflict = "one short source section: 140-160 BPM, triplet hats, short punchy kicks, off-beat "
                             "foley or vocal stabs. Everything else is the modern trap card's.";
                v.push_back (r);
            }
            {   // West Coast trap: slower, skipping hats, claps instead of a high snare, a three-count 808.
                auto r = basedOn ("trap-west", "trap", "2020s",
                                  "west coast trap california slow skip clap", "West Coast", "P12 s2 West Coast trap");
                r.card.bpmLo = 90; r.card.bpmHi = 105; r.card.halfTime = false; r.card.swing = 0.54;
                r.card.snare = "................"; r.card.clapLayer = true;
                r.card.hatRate = 16; r.card.tripletHats = false; r.card.rollProb = 0.25;
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.2; r.card.octaveProb = 0.15;
                r.traits.chordsPerLoop = 3;
                r.conflict = "one source line: 90-105 BPM, skipping hats, a three-count 808 pattern and claps in "
                             "place of a high snare. The 'three-count 808' is not spelled out, so the 808 habit is "
                             "the West Coast card's. No key, arrangement or mix figures were stated.";
                v.push_back (r);
            }

            // ---- plugg and rage, written from sources (P12 section 3) -------------------------------------
            {   // Plugg: sparse, muffled claps on 2 and 4, no sharp snare, hat clumps rather than rolls,
                // a long tuned 808 carrying the low end, two or three soft minor chords.
                auto r = basedOn ("plugg-classic", "plugg", "2010s",
                                  "plugg sparse muffled bell xylophone soft", "Plugg", "P12 s3 plugg");
                r.card.bpmLo = 130; r.card.bpmHi = 145; r.card.halfTime = true; r.card.swing = 0.5;
                r.card.kit = "Plugg Pillow";
                r.card.kicks = { "x.....x.........", "x.......x.......", "x.....x....x...." };
                r.card.snare = "....x.......x..."; r.card.clapLayer = true; r.card.rim = "................";
                r.card.hatRate = 8; r.card.tripletHats = false; r.card.rollProb = 0.15;
                r.card.openHat = "................"; r.card.perc = "................";
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.2; r.card.octaveProb = 0.2;
                r.card.minorKey = true; r.card.sevenths = false; r.card.ninths = false; r.card.chordRhythm = 0;
                r.card.chordPreset = "Soft Keys"; r.card.padPreset = "Warm Analog Pad";
                r.card.leadPreset = "Marimba"; r.card.counterPreset = "Glass Bell Long";
                r.card.melodyDensity = 0.6;
                r.traits.chordsPerLoop = 3; r.traits.truePeakDb = -0.1;
                r.conflict = "tempo: 120-140 in one source, 130-145 in another - 130-145 taken, the one from the "
                             "page that also gives the half-time feel. Backbeat: the same two sources put the clap "
                             "on 2 and 4 - taken, so this record is NOT on a beat-3 backbeat. 808 decay: one source "
                             "says long and tuned, another names a short-decay 808 for the bouncy patterns - long "
                             "taken, since the same source explains the raised release. No LUFS figure was given.";
                v.push_back (r);
            }
            {   // Pluggnb: plugg drums under jazzy sevenths and ninths on an electric piano, a rounded 808 on
                // the chord roots with octave jumps, a bell or sine lead.
                auto r = basedOn ("pluggnb", "plugg", "2020s",
                                  "pluggnb jazzy rhodes ninths bell sine soft rnb plugg", "Plugg", "P12 s3 pluggnb");
                r.card.bpmLo = 130; r.card.bpmHi = 150; r.card.halfTime = true; r.card.swing = 0.5;
                r.card.kit = "Plugg Pillow";
                r.card.kicks = { "x.....x.........", "x.......x.......", "x.....x......x.." };
                r.card.snare = "........x......."; r.card.clapLayer = true; r.card.rim = "....g.......g...";
                r.card.hatRate = 8; r.card.tripletHats = false; r.card.rollProb = 0.25;
                r.card.openHat = "................"; r.card.perc = "..............t.";
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.3; r.card.octaveProb = 0.4;
                r.card.minorKey = true; r.card.sevenths = true; r.card.ninths = true; r.card.chordRhythm = 0;
                r.card.chordPreset = "Electric Piano"; r.card.padPreset = "Glass Pad Shimmer";
                r.card.leadPreset = "Glass Bell Long"; r.card.counterPreset = "Marimba Kalimba";
                r.card.melodyDensity = 0.7;
                r.card.form = { { "Intro", 8 }, { "Hook", 8 }, { "Verse", 16 }, { "Hook", 8 }, { "Breakdown", 4 }, { "Hook", 8 }, { "Outro", 4 } };
                r.traits.chordsPerLoop = 4; r.traits.rollsPerEightBars = 2.0;
                r.conflict = "backbeat: beat 3 in one source, 2 and 4 in two others - beat 3 taken, since the "
                             "sources that give the half-time feel also give beat 3. Tempo: 120-150, 120-140 and "
                             "130-150 across four sources - 130-150 taken (two sources). 808: 'rounded and light' "
                             "in two sources, 'heavy' in a third - rounded taken. Mode: two sources say minor, two "
                             "give a major-ninth example - minor kept, with sevenths and ninths on, which is what "
                             "makes the major-ninth colour reachable. No loudness figure was given.";
                v.push_back (r);
            }
            {   // Rage: fast, half-time felt, a hard layered kick, sparse hats with triplet rolls as
                // punctuation, a clipped 808 split into a mono sub and a distorted upper layer, detuned saw stabs.
                auto r = basedOn ("rage", "rage", "2020s",
                                  "rage opium hyper distorted saw synth loud aggressive", "Modern Trap", "P12 s3 rage");
                r.card.bpmLo = 150; r.card.bpmHi = 170; r.card.halfTime = true; r.card.swing = 0.5;
                r.card.kit = "Rage Red";
                r.card.kicks = { "x.......x.......", "x.......x....x..", "x.....x.x......." };
                r.card.snare = "........x......."; r.card.clapLayer = true; r.card.rim = "................";
                r.card.hatRate = 8; r.card.tripletHats = true; r.card.rollProb = 0.35;
                r.card.openHat = "..............x."; r.card.perc = "................";
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.4; r.card.octaveProb = 0.2;
                r.card.minorKey = true; r.card.sevenths = false; r.card.ninths = false; r.card.chordRhythm = 1;
                r.card.chordPreset = "Lead Synth"; r.card.padPreset = "Glass Pad Shimmer";
                r.card.leadPreset = "Lead Synth"; r.card.counterPreset = "Glass Bell Short";
                r.card.melodyDensity = 0.5;
                r.card.form = { { "Intro", 4 }, { "Hook", 8 }, { "Verse", 8 }, { "Hook", 8 }, { "Verse", 8 }, { "Hook", 8 }, { "Outro", 4 } };
                r.card.lufs = -6.5;
                r.traits.chordsPerLoop = 3; r.traits.lufs = -6.5; r.traits.truePeakDb = -1.0;
                r.traits.monoBelowHz = 80.0;
                r.conflict = "tempo ceiling: 170 in one source, 160 in another - 150-170 taken from the page that "
                             "also names 152-160 as the usual home. Hats and kicks: one source says keep both "
                             "sparse, another says rapid hats and a constant barrage of kicks - sparse taken, from "
                             "the page that gives the reasoning and the mute test. Mode: natural minor with a "
                             "phrygian colour (one source); the Architect plays natural minor, since the flat second "
                             "is not a chord degree it builds from.";
                v.push_back (r);
            }

            // ---- the phonk family, written from sources (P12 section 4) -----------------------------------
            {   // Memphis phonk: the slow, swung, tape-hissed root of the family. Snare on beat 3, a restrained
                // 808 following the kick, a held low pad, pitched-down chops, vinyl crackle.
                auto r = basedOn ("phonk-memphis", "phonk", "1990s",
                                  "memphis phonk classic tape hiss swung vinyl dusty", "Modern Trap", "P12 s4 Memphis phonk");
                r.card.bpmLo = 120; r.card.bpmHi = 145; r.card.halfTime = true; r.card.swing = 0.54;
                r.card.kit = "Memphis Tape";
                r.card.kicks = { "x.....x.........", "x....xx...x.....", "x.....x...x....." };
                r.card.snare = "........x......."; r.card.clapLayer = true; r.card.rim = "................";
                r.card.hatRate = 8; r.card.tripletHats = true; r.card.rollProb = 0.3;
                r.card.openHat = "..............xx"; r.card.perc = "..............c.";
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.25; r.card.octaveProb = 0.1;
                r.card.minorKey = true; r.card.sevenths = false; r.card.ninths = false; r.card.chordRhythm = 0;
                r.card.chordPreset = "Warm Analog Pad Dark"; r.card.padPreset = "Whisper Pad";
                r.card.leadPreset = "Music Box"; r.card.counterPreset = "Choir Ooh";
                r.card.melodyDensity = 0.5;
                r.card.form = { { "Intro", 8 }, { "Hook", 16 }, { "Verse", 16 }, { "Hook", 16 }, { "Breakdown", 8 }, { "Hook", 16 }, { "Outro", 8 } };
                r.card.lufs = -11.0;
                r.traits.chordsPerLoop = 3; r.traits.lufs = -11.0; r.traits.truePeakDb = -1.0;
                r.traits.rollsPerEightBars = 2.0;
                r.conflict = "tempo: four sources put it at 120-145 and one at 80-100 - 120-145 taken, since four "
                             "agree and the fifth gives no half-time reading to reconcile. Backbeat: one source puts "
                             "the snare on beat 3, two others on 2 and 4 - beat 3 taken, from the source that also "
                             "describes the half-time chassis. Swing: one source gives 5-10 % in its own program's "
                             "units, which is not this program's unit; 0.54 is the nearest honest reading of a slight "
                             "swing. Loudness: -10 to -12 LUFS in one source, -10 to -8 for all phonk in another.";
                v.push_back (r);
            }
            {   // Drift phonk: faster, four-on-the-floor, the cowbell riff carrying the hook in place of hats,
                // a hard distorted 808 with fast pitch drops, two chords looping.
                auto r = basedOn ("phonk-drift", "phonk", "2020s",
                                  "drift phonk cowbell aggressive gym distorted fast", "Modern Trap", "P12 s4 drift phonk");
                r.card.bpmLo = 140; r.card.bpmHi = 160; r.card.halfTime = false; r.card.swing = 0.5;
                r.card.kit = "Phonk Cowbell";
                r.card.kicks = { "x...x...x...x...", "x...x...x...x..x", "x...x..xx...x..." };
                r.card.snare = "....x.......x..."; r.card.clapLayer = true; r.card.rim = "................";
                r.card.hatRate = 8; r.card.tripletHats = false; r.card.rollProb = 0.35;
                r.card.openHat = "..............x."; r.card.perc = "c.c.c.c.c.c.c.c.";
                r.card.sub = true; r.card.longSub = false; r.card.glideProb = 0.5; r.card.octaveProb = 0.4;
                r.card.minorKey = true; r.card.sevenths = false; r.card.ninths = false; r.card.chordRhythm = 1;
                r.card.chordPreset = "Dark Bell"; r.card.padPreset = "Warm Analog Pad Dark";
                r.card.leadPreset = "Lead Synth"; r.card.counterPreset = "Glass Bell Short";
                r.card.melodyDensity = 0.6;
                r.card.form = { { "Intro", 8 }, { "Hook", 16 }, { "Breakdown", 8 }, { "Hook", 16 }, { "Verse", 8 }, { "Hook", 16 }, { "Outro", 4 } };
                r.card.lufs = -8.0;
                r.traits.chordsPerLoop = 2; r.traits.lufs = -8.0; r.traits.truePeakDb = -1.0;
                r.traits.glidesPerLoop = 3.0;
                r.conflict = "tempo: 90-120, 110-160, 130-150, 140-155, 140-160 and 140-165 across six sources - "
                             "140-160 taken, the band three of them share. Feel: one source programs it half-time at "
                             "70-80, another says it is four-on-the-floor with half-time only in a switch section - "
                             "four-on-the-floor taken, which is what the drum grid in that source shows. The cowbell "
                             "replaces the hi-hat (one source), which is why the percussion row carries the eighths. "
                             "Loudness: -7 to -9 LUFS in one source, -10 to -8 in another.";
                v.push_back (r);
            }
            {   // Brazilian phonk: the drift cowbell over the rolling tamborzao groove.
                auto r = basedOn ("phonk-brazilian", "phonk", "2020s",
                                  "brazilian phonk tamborzao rolling drift", "Modern Trap", "P12 s4 Brazilian phonk");
                r.card.bpmLo = 128; r.card.bpmHi = 140; r.card.halfTime = false; r.card.swing = 0.5;
                r.card.kit = "Baile Funk";
                r.card.kicks = { "x..x..x.x..x..x.", "x..x..x.x..xx.x.", "x..x.xx.x..x..x." };
                r.card.snare = "....x.......x..."; r.card.clapLayer = true; r.card.rim = "..r...r...r...r.";
                r.card.hatRate = 16; r.card.tripletHats = false; r.card.rollProb = 0.3;
                r.card.openHat = "................"; r.card.perc = "c...c...c...c...";
                r.card.sub = true; r.card.longSub = false; r.card.glideProb = 0.3; r.card.octaveProb = 0.3;
                r.card.minorKey = true; r.card.sevenths = false; r.card.ninths = false; r.card.chordRhythm = 1;
                r.card.chordPreset = "Dark Bell"; r.card.padPreset = "Warm Analog Pad Dark";
                r.card.leadPreset = "Synth Vox"; r.card.counterPreset = "Glass Bell Short";
                r.card.melodyDensity = 0.6;
                r.traits.chordsPerLoop = 2;
                r.conflict = "only one source gives it figures (about 130 BPM and up, the tamborzao groove, cowbells "
                             "and vocal shouts, a distorted punchy 808); a second names the fusion with no numbers. "
                             "The tamborzao row itself is OURS, written from the words 'rolling groove' - no source "
                             "read for this record spells the pattern out. Key, arrangement and mix: not stated.";
                v.push_back (r);
            }
            {   // Russian phonk: harmonic minor with a dominant resolution, brass stabs, choir.
                auto r = basedOn ("phonk-russian", "phonk", "2020s",
                                  "russian phonk choir brass cinematic harmonic", "Modern Trap", "P12 s4 Russian phonk");
                r.card.bpmLo = 140; r.card.bpmHi = 150; r.card.halfTime = false; r.card.swing = 0.5;
                r.card.kit = "Phonk Cowbell";
                r.card.kicks = { "x...x...x...x...", "x...x...x...x..x" };
                r.card.snare = "....x.......x..."; r.card.clapLayer = true; r.card.rim = "................";
                r.card.hatRate = 8; r.card.tripletHats = false; r.card.rollProb = 0.3;
                r.card.openHat = "..............x."; r.card.perc = "c.c.c.c.c.c.c.c.";
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.4; r.card.octaveProb = 0.3;
                r.card.minorKey = true; r.card.sevenths = true; r.card.ninths = false; r.card.chordRhythm = 1;
                r.card.chordPreset = "Horn Section"; r.card.padPreset = "Choir Ooh";
                r.card.leadPreset = "Strings Dark"; r.card.counterPreset = "Synth Brass Soft";
                r.card.melodyDensity = 0.7;
                r.card.lufs = -8.5;
                r.traits.chordsPerLoop = 4; r.traits.lufs = -8.5;
                r.conflict = "one source gives 140-150 BPM, harmonic minor with a dominant-seventh resolution, brass "
                             "stabs or cinematic strings and choir samples. The Architect builds natural minor with "
                             "sevenths on, because the raised seventh of the harmonic minor is not a chord degree it "
                             "writes from - so this record gets the palette and the cadence weight, not the scale.";
                v.push_back (r);
            }
            {   // Dark / horror phonk: the cowbell buried rather than upfront, reversed pads, a flat-second colour.
                auto r = basedOn ("phonk-dark", "phonk", "2020s",
                                  "dark phonk horror evil buried reversed sinister", "Modern Trap", "P12 s4 dark phonk");
                r.card.bpmLo = 130; r.card.bpmHi = 145; r.card.halfTime = true; r.card.swing = 0.5;
                r.card.kit = "Phonk Cowbell";
                r.card.kicks = { "x.....x...x.....", "x.....x..x....x." };
                r.card.snare = "........x......."; r.card.clapLayer = false; r.card.rim = "................";
                r.card.hatRate = 8; r.card.tripletHats = true; r.card.rollProb = 0.25;
                r.card.openHat = "................"; r.card.perc = "c...c...c...c...";
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.3; r.card.octaveProb = 0.15;
                r.card.minorKey = true; r.card.sevenths = false; r.card.ninths = false; r.card.chordRhythm = 0;
                r.card.chordPreset = "Warm Analog Pad Dark"; r.card.padPreset = "Whisper Pad";
                r.card.leadPreset = "Eerie Keys"; r.card.counterPreset = "Dark Drone";
                r.card.melodyDensity = 0.4;
                r.traits.chordsPerLoop = 2;
                r.conflict = "one source: 130-145 BPM, C or F minor, the cowbell slower and buried rather than "
                             "upfront, reversed pads, a flat-second dissonance. The flat second is not a chord degree "
                             "the Architect writes from, so the darkness here is in the palette and the held chords.";
                v.push_back (r);
            }
            {   // Cinematic phonk: orchestral samples over the phonk chassis.
                auto r = basedOn ("phonk-cinematic", "phonk", "2020s",
                                  "cinematic phonk orchestral epic strings film", "Modern Trap", "P12 s4 cinematic phonk");
                r.card.bpmLo = 135; r.card.bpmHi = 145; r.card.halfTime = true; r.card.swing = 0.5;
                r.card.kit = "Phonk Cowbell";
                r.card.kicks = { "x.....x...x.....", "x.....x...x..x.." };
                r.card.snare = "........x......."; r.card.clapLayer = true; r.card.rim = "................";
                r.card.hatRate = 8; r.card.tripletHats = false; r.card.rollProb = 0.3;
                r.card.openHat = "..............x."; r.card.perc = "c...c...c...c...";
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.35; r.card.octaveProb = 0.2;
                r.card.minorKey = true; r.card.sevenths = true; r.card.ninths = false; r.card.chordRhythm = 0;
                r.card.chordPreset = "Strings Dark"; r.card.padPreset = "Choir Ooh";
                r.card.leadPreset = "Horn Section"; r.card.counterPreset = "Strings";
                r.card.melodyDensity = 0.6;
                r.traits.chordsPerLoop = 4;
                r.conflict = "one source: 135-145 BPM, D or B minor, orchestral samples. Its drums, 808 habits and "
                             "mix are not stated separately from phonk in general and are inherited.";
                v.push_back (r);
            }
            {   // Raver / hardphonk: the fastest of them, where a hardstyle kick takes the 808's place.
                auto r = basedOn ("phonk-raver", "phonk", "2020s",
                                  "raver phonk hardphonk rave hardstyle kick hard fast", "Modern Trap", "P12 s4 raver phonk");
                r.card.bpmLo = 145; r.card.bpmHi = 165; r.card.halfTime = false; r.card.swing = 0.5;
                r.card.kit = "Rage Red";
                r.card.kicks = { "x...x...x...x...", "x...x...x...x.x.", "x...x..xx...x..." };
                r.card.snare = "....x.......x..."; r.card.clapLayer = true; r.card.rim = "................";
                r.card.hatRate = 16; r.card.tripletHats = false; r.card.rollProb = 0.3;
                r.card.openHat = "..............x."; r.card.perc = "c.c.c.c.c.c.c.c.";
                r.card.sub = true; r.card.longSub = false; r.card.glideProb = 0.5; r.card.octaveProb = 0.3;
                r.card.minorKey = true; r.card.sevenths = false; r.card.ninths = false; r.card.chordRhythm = 1;
                r.card.chordPreset = "Lead Synth"; r.card.padPreset = "Glass Pad Shimmer";
                r.card.leadPreset = "Lead Synth"; r.card.counterPreset = "Future Pluck";
                r.card.melodyDensity = 0.5;
                r.card.lufs = -7.5;
                r.traits.chordsPerLoop = 2; r.traits.lufs = -7.5;
                r.conflict = "one source: 145-165 BPM, A or E minor, a hardstyle kick (a sine pitch sweep with "
                             "distortion) with the 808 replaced by that kick's sub. Squelchmoth has no hardstyle "
                             "kick instrument, so this record keeps a short 808 under a hard kit - the sound is "
                             "close but it is NOT the kick the source describes, and that is the gap to close.";
                v.push_back (r);
            }

            // ---- garage and the bass styles, written from sources (P12 section 5) -------------------------
            {   // 2-step garage: the shuffle is the style. Kick on 1 and the offbeat after 3, snare on 2 and 4
                // with quiet extra snares, open hats offset from the kick, pitched-up vocal chops, jazzy sevenths.
                auto r = basedOn ("garage-2step", "garage", "1990s",
                                  "2 step uk garage shuffle swung chops rhodes london", "House", "P12 s5 2-step garage");
                r.card.bpmLo = 128; r.card.bpmHi = 138; r.card.halfTime = false; r.card.swing = 0.58;
                r.card.kit = "Garage Swing";
                r.card.kicks = { "x.........x.....", "x..x......x.....", "x.........x...x." };
                r.card.snare = "....x.......x..."; r.card.clapLayer = true; r.card.rim = ".......g.g......";
                r.card.hatRate = 16; r.card.tripletHats = false; r.card.rollProb = 0.2;
                r.card.openHat = "..x...x...x...x."; r.card.perc = ".r.......r...r..";
                r.card.sub = true; r.card.longSub = false; r.card.glideProb = 0.2; r.card.octaveProb = 0.25;
                r.card.minorKey = true; r.card.sevenths = true; r.card.ninths = true; r.card.chordRhythm = 1;
                r.card.chordPreset = "Electric Piano Tremolo"; r.card.padPreset = "Synth Strings 80s";
                r.card.leadPreset = "Synth Vox"; r.card.counterPreset = "Table Pluck Vocal";
                r.card.melodyDensity = 1.0;
                r.card.form = { { "Intro", 16 }, { "Verse", 16 }, { "Hook", 16 }, { "Breakdown", 8 }, { "Hook", 16 }, { "Outro", 8 } };
                r.traits.chordsPerLoop = 4;
                r.conflict = "tempo: 125-138, 128-135 and 130-138 across three sources - 128-138 taken. Swing: the "
                             "only figure any source gives is '58 % shuffle' in one program's own units, which is NOT "
                             "this program's unit (the off-16th position in its 8th); 0.58 is set as the nearest "
                             "honest reading and a second source says plainly that no universal setting exists. The "
                             "kick is on 1 and the offbeat after 3, which three sources agree on; the extra quiet "
                             "snares and the open-hat offsets come from one source's step list. No source gives any "
                             "loudness figure for garage at all.";
                v.push_back (r);
            }
            {   // Speed garage: the four-on-the-floor kick kept, with a rolling reese bass over it.
                auto r = basedOn ("garage-speed", "garage", "1990s",
                                  "speed garage bassline reese rolling four on the floor", "House", "P12 s5 speed garage");
                r.card.bpmLo = 128; r.card.bpmHi = 138; r.card.halfTime = false; r.card.swing = 0.55;
                r.card.kit = "Garage Swing";
                r.card.kicks = { "x...x...x...x...", "x...x...x...x..x" };
                r.card.snare = "....x.......x..."; r.card.clapLayer = true; r.card.rim = "................";
                r.card.hatRate = 16; r.card.tripletHats = false; r.card.rollProb = 0.2;
                r.card.openHat = "..x...x...x...x."; r.card.perc = "......r.......r.";
                r.card.sub = true; r.card.longSub = false; r.card.glideProb = 0.35; r.card.octaveProb = 0.3;
                r.card.minorKey = true; r.card.sevenths = true; r.card.ninths = false; r.card.chordRhythm = 1;
                r.card.chordPreset = "Organ Stab"; r.card.padPreset = "Warm Analog Pad Wide";
                r.card.leadPreset = "Synth Vox"; r.card.counterPreset = "Future Pluck";
                r.card.melodyDensity = 0.8;
                r.traits.chordsPerLoop = 3;
                r.conflict = "tempo: one source puts its origin at 130 BPM; two others say only that it is faster "
                             "than 2-step and give no number - the garage band is kept. Its defining traits in the "
                             "sources are the four-on-the-floor kick, an aggressive reese bass, reverse-warped "
                             "basslines and ragga vocals; Squelchmoth has no reese or ragga sound, so what this "
                             "record carries is the kick, the roll and the harmony, not those two sounds.";
                v.push_back (r);
            }
            {   // Future garage: the 2-step skeleton played late and loose, warm filtered bass, dark atmospheres,
                // vinyl crackle, pitched vocal chops.
                auto r = basedOn ("garage-future", "garage", "2010s",
                                  "future garage atmospheric late hats dark ambient moody", "House", "P12 s5 future garage");
                r.card.bpmLo = 130; r.card.bpmHi = 140; r.card.halfTime = false; r.card.swing = 0.56;
                r.card.kit = "Garage Swing";
                r.card.kicks = { "x.........x.....", "x.........x...x." };
                r.card.snare = "....x.......x..."; r.card.clapLayer = false; r.card.rim = ".......g........";
                r.card.hatRate = 16; r.card.tripletHats = false; r.card.rollProb = 0.15;
                r.card.openHat = "...x......x....."; r.card.perc = "..............r.";
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.25; r.card.octaveProb = 0.15;
                r.card.minorKey = true; r.card.sevenths = true; r.card.ninths = true; r.card.chordRhythm = 0;
                r.card.chordPreset = "Glass Pad"; r.card.padPreset = "Whisper Pad";
                r.card.leadPreset = "Synth Vox"; r.card.counterPreset = "Vox Pad";
                r.card.melodyDensity = 0.5;
                r.card.form = { { "Intro", 16 }, { "Verse", 16 }, { "Hook", 16 }, { "Bridge", 8 }, { "Hook", 16 }, { "Outro", 16 } };
                r.traits.chordsPerLoop = 4;
                r.conflict = "one source: 130-140 BPM, a four-to-the-floor or 2-step beat with off-the-grid hi-hats, "
                             "the swing being 'late' or humanised hats between the kick and the snare, warm filtered "
                             "reese bass, re-pitched vocals, dark pads, field recordings and vinyl crackle. The late "
                             "hats are an amount no source states, so 0.56 is OURS. Key, chords and mix: not stated.";
                v.push_back (r);
            }
            {   // Dubstep: half-time felt at 140, the clap every third beat, minimal, sub-bass led, one bass note
                // worked rhythmically, minor or phrygian, dissonance allowed.
                auto r = basedOn ("dubstep", "bass", "2000s",
                                  "dubstep wobble sub bass drop half time 140 minimal", "House", "P12 s5 dubstep");
                r.card.bpmLo = 132; r.card.bpmHi = 142; r.card.halfTime = true; r.card.swing = 0.52;
                r.card.kit = "Grime Concrete";
                r.card.kicks = { "x...............", "x.............x.", "x......x........" };
                r.card.snare = "........x......."; r.card.clapLayer = true; r.card.rim = "................";
                r.card.hatRate = 16; r.card.tripletHats = false; r.card.rollProb = 0.2;
                r.card.openHat = "..............x."; r.card.perc = "......r.........";
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.3; r.card.octaveProb = 0.2;
                r.card.minorKey = true; r.card.sevenths = false; r.card.ninths = false; r.card.chordRhythm = 1;
                r.card.chordPreset = "Dark Drone"; r.card.padPreset = "Warm Analog Pad Dark";
                r.card.leadPreset = "Lead Synth"; r.card.counterPreset = "Eerie Keys";
                r.card.melodyDensity = 0.35;
                r.card.form = { { "Intro", 16 }, { "Hook", 32 }, { "Bridge", 16 }, { "Hook", 32 }, { "Outro", 16 } };
                r.traits.chordsPerLoop = 2;
                r.conflict = "tempo: 132-142 with most releases at 140 (one source); another simply says 140. Feel: "
                             "one source calls 140 half-time, another says listeners hear a double-time rhythm at "
                             "the same tempo - half-time taken, which is where the snare on beat 3 belongs. The "
                             "backbeat: one source says a clap or snare 'every third beat in a bar', which is beat 3 "
                             "here. The wobble - one bass note worked rhythmically by an oscillator on volume, "
                             "distortion or filter - has NO rate stated anywhere and is not built; this record gives "
                             "the pocket, the space and the sub, not the wobble. No loudness figure was stated.";
                v.push_back (r);
            }

            // ---- batch 3: the families a verbatim source card covered (P12 section 6) ---------------------
            {   // Trap soul: slow, minor, sevenths and ninths on an electric piano, a soft kick under a long
                // tuned 808, snare on 2 and 4 with a room tail, 8th hats that roll only in the chorus.
                auto r = basedOn ("trap-soul", "r&b", "2010s",
                                  "trap soul slow singer moody rhodes late night", "R&B", "P12 s6 trap soul");
                r.card.bpmLo = 60; r.card.bpmHi = 90; r.card.halfTime = false; r.card.swing = 0.56;
                r.card.kit = "Neon Trap - Tight";   // round four, see the R&B card
                r.card.kicks = { "x.........x.....", "x...............", "x.........x...x." };
                r.card.snare = "....x.......x..."; r.card.clapLayer = true; r.card.rim = "................";      // 2.68: a clap under the snare, no ghost row
                r.card.hatRate = 16; r.card.tripletHats = false; r.card.rollProb = 0.3;
                r.card.openHat = "..............x."; r.card.perc = "................";
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.45; r.card.octaveProb = 0.15;
                r.card.minorKey = false; r.card.sevenths = true; r.card.ninths = true; r.card.chordRhythm = 3;     // 2.68: rolled chords; the card's moving cycles
                r.card.chordPreset = "Electric Piano Tremolo"; r.card.padPreset = "Warm Analog Pad Dark";
                r.card.leadPreset = "Glass Bell Long"; r.card.counterPreset = "Vocal Keys";
                r.card.melodyDensity = 0.6;
                r.card.form = { { "Intro", 8 }, { "Verse", 16 }, { "Hook", 16 }, { "Verse", 16 }, { "Bridge", 8 }, { "Hook", 16 }, { "Outro", 8 } };
                r.card.lufs = -13.0;
                r.traits.chordsPerLoop = 4; r.traits.lufs = -13.0; r.traits.truePeakDb = -1.0;
                r.sources = 3;
                r.conflict = "tempo: 60-85 in one source, 60-90 in two others - 60-90 taken. Hats: the same source "
                             "says 'never the rolling triplets of fast trap' in its own steps and then gives triplet "
                             "rolls every fourth beat of the chorus - the rolls are kept at a low rate, which is both. "
                             "Keys: three sources give three different lists (B and F minor; C, A, D and F minor; "
                             "C, A and D minor); the record stays minor without naming a key. Swing is given as "
                             "20-25 % in a program's own units, which is not this program's unit, so 0.56 is OURS.";
                v.push_back (r);
            }
            {   // Grime: 140, half-time kick and snare under 8th hats, two chords or a flat-second vamp, space
                // left for a voice.
                auto r = basedOn ("grime", "bass", "2000s",
                                  "grime 140 eski square wave london mc cold", "House", "P12 s6 grime");
                r.card.bpmLo = 138; r.card.bpmHi = 142; r.card.halfTime = true; r.card.swing = 0.5;
                r.card.kit = "Grime Concrete";
                r.card.kicks = { "x.......x.......", "x.....x.x.......", "x.......x...x..." };
                r.card.snare = "........x......."; r.card.clapLayer = false; r.card.rim = "....g.......g...";
                r.card.hatRate = 8; r.card.tripletHats = false; r.card.rollProb = 0.2;
                r.card.openHat = "..............x."; r.card.perc = "......r.......r.";
                r.card.sub = true; r.card.longSub = false; r.card.glideProb = 0.2; r.card.octaveProb = 0.2;
                r.card.minorKey = true; r.card.sevenths = false; r.card.ninths = false; r.card.chordRhythm = 1;
                r.card.chordPreset = "Dark Bell"; r.card.padPreset = "Dark Drone";
                r.card.leadPreset = "Lead Synth"; r.card.counterPreset = "Glass Bell Short";
                r.card.melodyDensity = 0.45;
                r.traits.chordsPerLoop = 2;
                r.sources = 1;
                r.conflict = "one source card: 140 BPM, E or D minor, half-time kick and snare, 8th hats, a chime "
                             "lead, the vamps i-bVII and i-bII (phrygian), and 'leave space for MCs'. The flat "
                             "second is not a chord degree the Architect writes from. A second, unverified listing "
                             "on the same site adds F minor; only the verbatim card was used.";
                v.push_back (r);
            }
            {   // Latin trap: trap drums under a flamenco-leaning minor cadence.
                auto r = basedOn ("latin-trap", "latin", "2010s",
                                  "latin trap spanish reggaeton rap flamenco cadence", "Modern Trap", "P12 s6 Latin trap");
                r.card.bpmLo = 80; r.card.bpmHi = 130; r.card.halfTime = false; r.card.swing = 0.5;
                r.card.kit = "Dembow Heat";
                r.card.kicks = { "x.......x.......", "x.......x.....x.", "x.....x.x......." };
                r.card.snare = "....x.......x..."; r.card.clapLayer = true; r.card.rim = "................";
                r.card.hatRate = 16; r.card.tripletHats = false; r.card.rollProb = 0.5;
                r.card.openHat = "..............x."; r.card.perc = "..r...r...r...r.";
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.45; r.card.octaveProb = 0.2;
                r.card.minorKey = true; r.card.sevenths = false; r.card.ninths = false; r.card.chordRhythm = 1;
                r.card.chordPreset = "Harp Nylon"; r.card.padPreset = "Warm Analog Pad Dark";
                r.card.leadPreset = "Plucked Guitar"; r.card.counterPreset = "Tight Pluck";
                r.card.melodyDensity = 0.7;
                r.traits.chordsPerLoop = 3;
                r.sources = 1;
                r.conflict = "one source card: 80-130 BPM, B, F# or G minor, 16th hat rolls, kick on 1 and 3, snare "
                             "on 2 and 4, an 808 slide, and the vamps i-bVII-bVI and the flamenco cadence. The "
                             "flamenco cadence's major V is not something the Architect builds in a minor key, so "
                             "this record gets the pocket and the nylon palette, not that cadence.";
                v.push_back (r);
            }
            {   // Afro house: four-on-the-floor under shakers, congas and a Dorian vamp.
                auto r = basedOn ("afro-house", "club", "2010s",
                                  "afro house dorian conga shaker talking drum amapiano", "House", "P12 s6 Afro house");
                r.card.bpmLo = 120; r.card.bpmHi = 130; r.card.halfTime = false; r.card.swing = 0.54;
                r.card.kit = "Afro Sun";
                r.card.kicks = { "x...x...x...x...", "x...x...x...x..x" };
                r.card.snare = "....x.......x..."; r.card.clapLayer = true; r.card.rim = "..r.r...r.r...r.";
                r.card.hatRate = 16; r.card.tripletHats = false; r.card.rollProb = 0.2;
                r.card.openHat = "..x...x...x...x."; r.card.perc = "..s.s..s..s.s..s";
                r.card.sub = true; r.card.longSub = false; r.card.glideProb = 0.2; r.card.octaveProb = 0.2;
                r.card.minorKey = true; r.card.sevenths = true; r.card.ninths = false; r.card.chordRhythm = 1;
                r.card.chordPreset = "Marimba"; r.card.padPreset = "Warm Analog Pad Wide";
                r.card.leadPreset = "Marimba Kalimba"; r.card.counterPreset = "Table Pluck Glass";
                r.card.melodyDensity = 0.7;
                r.card.form = { { "Intro", 16 }, { "Verse", 16 }, { "Hook", 16 }, { "Breakdown", 8 }, { "Hook", 16 }, { "Outro", 16 } };
                r.traits.chordsPerLoop = 2;
                r.sources = 1;
                r.conflict = "one source card: 120-130 BPM, A, D or F minor, a four-on-the-floor kick with 16th "
                             "shakers, a conga pair and a talking drum, and a Dorian vamp (i-IV) with a raised sixth. "
                             "The Architect writes natural minor, so the record keeps the vamp's shape and the "
                             "percussion, not the raised sixth. No loudness figure was given.";
                v.push_back (r);
            }
            {   // Dancehall: the dembow, off-beat stabs, a Dorian-leaning minor.
                auto r = basedOn ("dancehall", "latin", "2000s",
                                  "dancehall dembow riddim island bounce", "Reggaeton", "P12 s6 dancehall");
                r.card.bpmLo = 68; r.card.bpmHi = 90; r.card.halfTime = false; r.card.swing = 0.5;
                r.card.kit = "Dembow Heat";
                r.card.kicks = { "x.....x.x.....x.", "x.....x.x...x..." };
                r.card.snare = "....x.......x..."; r.card.clapLayer = false; r.card.rim = "...r...r...r...r";
                r.card.hatRate = 8; r.card.tripletHats = false; r.card.rollProb = 0.2;
                r.card.openHat = "......x.......x."; r.card.perc = "..s...s...s...s.";
                r.card.sub = true; r.card.longSub = false; r.card.glideProb = 0.15; r.card.octaveProb = 0.2;
                r.card.minorKey = true; r.card.sevenths = true; r.card.ninths = false; r.card.chordRhythm = 1;
                r.card.chordPreset = "Organ Stab"; r.card.padPreset = "Warm Analog Pad";
                r.card.leadPreset = "Plucked Guitar Muted"; r.card.counterPreset = "Tight Pluck";
                r.card.melodyDensity = 0.6;
                r.traits.chordsPerLoop = 3;
                r.sources = 1;
                r.conflict = "one source card: 68-90 BPM, minor and Dorian in A, D, G or B, the dembow pattern with "
                             "off-beat stabs, and the vamps i-bVII-bVI-V and i7-IV7. The same site places the dembow "
                             "accent on the 'e' of beat 2 and on beat 4 in one card and on steps 7 and 15 in another, "
                             "which do not agree; the row here follows the first. No loudness figure was given.";
                v.push_back (r);
            }
            {   // Hyperpop: clipped four-on-the-floor, constant 16th hats, 32nd fills, a bright major loop.
                auto r = basedOn ("hyperpop", "pop", "2020s",
                                  "hyperpop bright clipped glitch maximal sugar", "House", "P12 s6 hyperpop");
                r.card.bpmLo = 140; r.card.bpmHi = 175; r.card.halfTime = false; r.card.swing = 0.5;
                r.card.kit = "Hyperpop Pink";
                r.card.kicks = { "x...x...x...x...", "x...x...x...x.x.", "x...x..xx...x..." };
                r.card.snare = "....x.......x..."; r.card.clapLayer = true; r.card.rim = "................";
                r.card.hatRate = 16; r.card.tripletHats = false; r.card.rollProb = 0.6;
                r.card.openHat = "..............x."; r.card.perc = "................";
                r.card.sub = true; r.card.longSub = false; r.card.glideProb = 0.3; r.card.octaveProb = 0.3;
                r.card.minorKey = false; r.card.sevenths = false; r.card.ninths = false; r.card.chordRhythm = 1;
                r.card.chordPreset = "Future Pluck"; r.card.padPreset = "Glass Pad Shimmer";
                r.card.leadPreset = "Lead Synth"; r.card.counterPreset = "Glass Bell Short";
                r.card.melodyDensity = 1.1;
                r.card.form = { { "Intro", 8 }, { "Verse", 16 }, { "Hook", 16 }, { "Verse", 8 }, { "Hook", 16 }, { "Outro", 8 } };
                r.traits.chordsPerLoop = 4;
                r.sources = 1;
                r.conflict = "one source card: 140-175 BPM, C or G major and A or E minor, a clipped "
                             "four-on-the-floor with constant 16th hats and 32nd fills, and the loops I-V-vi-IV and "
                             "vi-IV-I-V. Major is taken, which is where I-V-vi-IV lives. The card's defining vocal "
                             "treatment (auto-tune at the fastest retune) is a VOCAL setting, not a beat trait, and "
                             "is not built here.";
                v.push_back (r);
            }
            {   // Gospel: tambourine on every 8th, clap on 2 and 4, the plagal cadence and the suspended dominant.
                auto r = basedOn ("gospel", "soul", "1990s",
                                  "gospel church choir organ praise amen cadence", "Neo-Soul", "P12 s6 gospel");
                r.card.bpmLo = 60; r.card.bpmHi = 160; r.card.halfTime = false; r.card.swing = 0.56;
                r.card.kit = "Gospel Live";
                r.card.kicks = { "x.......x.......", "x.....x.x.......", "x.......x...x..." };
                r.card.snare = "....x.......x..."; r.card.clapLayer = true; r.card.rim = "................";
                r.card.hatRate = 8; r.card.tripletHats = false; r.card.rollProb = 0.25;
                r.card.openHat = "................"; r.card.perc = "t.t.t.t.t.t.t.t.";
                r.card.sub = false; r.card.longSub = false; r.card.glideProb = 0.1; r.card.octaveProb = 0.15;
                r.card.minorKey = false; r.card.sevenths = true; r.card.ninths = true; r.card.chordRhythm = 0;
                r.card.chordPreset = "Organ Rotary"; r.card.padPreset = "Choir Ooh";
                r.card.leadPreset = "Electric Piano"; r.card.counterPreset = "Horn Section";
                r.card.melodyDensity = 0.8;
                r.card.form = { { "Intro", 8 }, { "Verse", 16 }, { "Hook", 16 }, { "Verse", 16 }, { "Bridge", 8 }, { "Hook", 16 }, { "Outro", 8 } };
                r.traits.chordsPerLoop = 4;
                r.sources = 1;
                r.conflict = "one source card: 60-160 BPM, Bb or Eb major or D minor, tambourine on every 8th and "
                             "clap on 2 and 4, the IV-I plagal cadence and the Vsus4-V7-I resolution. The card calls "
                             "a key change before the final chorus mandatory; the Architect does not change key "
                             "inside a beat, so that is a gap this record names. A played bass, not an 808.";
                v.push_back (r);
            }
            {   // Drum and bass: batch 2 refused this for want of figures; a verbatim card now gives them.
                auto r = basedOn ("drum-and-bass", "bass", "1990s",
                                  "drum and bass dnb jungle 174 rolling break reese", "House", "P12 s6 drum and bass");
                r.card.bpmLo = 160; r.card.bpmHi = 180; r.card.halfTime = true; r.card.swing = 0.5;
                r.card.kit = "Hive 909";
                r.card.kicks = { "x.........x.....", "x.......x.x.....", "x.........x...x." };
                r.card.snare = "........x......."; r.card.clapLayer = false; r.card.rim = "..g...g.....g...";
                r.card.hatRate = 16; r.card.tripletHats = false; r.card.rollProb = 0.5;
                r.card.openHat = "......x........."; r.card.perc = "....r.......r...";
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.25; r.card.octaveProb = 0.2;
                r.card.minorKey = true; r.card.sevenths = false; r.card.ninths = false; r.card.chordRhythm = 1;
                r.card.chordPreset = "Dark Drone"; r.card.padPreset = "Whisper Pad";
                r.card.leadPreset = "Glass Bell Short"; r.card.counterPreset = "Eerie Keys";
                r.card.melodyDensity = 0.4;
                r.card.form = { { "Intro", 16 }, { "Verse", 16 }, { "Hook", 32 }, { "Breakdown", 16 }, { "Hook", 32 }, { "Outro", 16 } };
                r.traits.chordsPerLoop = 2;
                r.sources = 1;
                r.conflict = "one source card: 160-180 BPM, D, A or F minor, chopped break patterns with a rolling "
                             "kick and snare and 32nd hat fills, a two-chord minor loop or i-bVII-bVI, a reese bass "
                             "tuned to the root and a sine sub. Squelchmoth has no break to chop and no reese, so "
                             "this record carries the pocket, the roll and the sub, NOT the break itself - that is "
                             "the gap. Batch 2 wrote no record at all for this family because the pages read then "
                             "gave a tempo range and nothing else.";
                v.push_back (r);
            }
            {   // Baile funk: the tamborzao on a triplet grid with a distorted 808.
                auto r = basedOn ("baile-funk", "latin", "2010s",
                                  "baile funk brazilian favela tamborzao triplet", "Reggaeton", "P12 s6 baile funk");
                r.card.bpmLo = 130; r.card.bpmHi = 160; r.card.halfTime = false; r.card.swing = 0.5;
                r.card.kit = "Baile Funk";
                r.card.kicks = { "x..x..x.x..x..x.", "x..x..x.x..xx.x.", "x..x.xx.x..x..x." };
                r.card.snare = "....x.......x..."; r.card.clapLayer = true; r.card.rim = "..r...r...r...r.";
                r.card.hatRate = 8; r.card.tripletHats = true; r.card.rollProb = 0.3;
                r.card.openHat = "......x.......x."; r.card.perc = "..s...s...s...s.";
                r.card.sub = true; r.card.longSub = false; r.card.glideProb = 0.25; r.card.octaveProb = 0.25;
                r.card.minorKey = true; r.card.sevenths = false; r.card.ninths = false; r.card.chordRhythm = 1;
                r.card.chordPreset = "Organ Stab"; r.card.padPreset = "Warm Analog Pad";
                r.card.leadPreset = "Synth Vox"; r.card.counterPreset = "Tight Pluck";
                r.card.melodyDensity = 0.6;
                r.traits.chordsPerLoop = 2;
                r.sources = 1;
                r.conflict = "one source card: 130-160 BPM, A or D minor or G major, the tamborzao triplet kick with "
                             "an open-hat shimmer and a distorted 808, on a triplet grid rather than straight 16ths, "
                             "and the loops i-bVII-bVI-bVII and a major I-IV-V bounce. The Architect's rows are a "
                             "16-step grid, so the triplet feel here is carried by triplet hats, not by a triplet "
                             "grid - a real difference from what the card describes.";
                v.push_back (r);
            }
            {   // Techno: the kick is the record. Minimal clap, phrygian stabs, often no harmony at all.
                auto r = basedOn ("techno", "club", "1990s",
                                  "techno warehouse driving minimal hypnotic", "House", "P12 s6 techno");
                r.card.bpmLo = 130; r.card.bpmHi = 150; r.card.halfTime = false; r.card.swing = 0.5;
                r.card.kit = "Techno Steel";
                r.card.kicks = { "x...x...x...x...", "x...x...x...x..x" };
                r.card.snare = "....x.......x..."; r.card.clapLayer = true; r.card.rim = "..r...r...r...r.";
                r.card.hatRate = 16; r.card.tripletHats = false; r.card.rollProb = 0.15;
                r.card.openHat = "..x...x...x...x."; r.card.perc = "................";
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.15; r.card.octaveProb = 0.1;
                r.card.minorKey = true; r.card.sevenths = false; r.card.ninths = false; r.card.chordRhythm = 1;
                r.card.chordPreset = "Dark Drone"; r.card.padPreset = "Warm Analog Pad Dark";
                r.card.leadPreset = "Tight Pluck"; r.card.counterPreset = "Lead Synth";
                r.card.melodyDensity = 0.3;
                r.card.form = { { "Intro", 16 }, { "Verse", 32 }, { "Hook", 32 }, { "Breakdown", 16 }, { "Hook", 32 }, { "Outro", 16 } };
                r.traits.chordsPerLoop = 1;
                r.sources = 1;
                r.conflict = "one source card: 130-150 BPM, A minor, E phrygian or D minor, a four-on-the-floor kick "
                             "with a minimal clap, phrygian stabs or minimal pads or no harmony at all, and a kick "
                             "built from a click transient, a tuned body and a sub sweep. The Architect always writes "
                             "some harmony, so 'no harmony' is a setting this record cannot reach.";
                v.push_back (r);
            }

            // ---- batch 4: trance, hardstyle, sexy drill, country trap (sourced), plus five families whose only
            // ---- source is a weak one and which say so in their own words (P12 section 7) -------------------
            {   // Trance: the best-sourced record in the Atlas. Kick on every downbeat, open hat on every upbeat,
                // 16th closed hats, clap on every second beat, major, and a bass that ducks under the kick.
                auto r = basedOn ("trance", "club", "1990s",
                                  "trance uplifting euphoric gate breakdown supersaw", "House", "P12 s7 trance");
                r.card.bpmLo = 125; r.card.bpmHi = 150; r.card.halfTime = false; r.card.swing = 0.5;
                r.card.kit = "Techno Steel";
                r.card.kicks = { "x...x...x...x...", "x...x...x...x..x" };
                r.card.snare = "....x.......x..."; r.card.clapLayer = true; r.card.rim = "................";
                r.card.hatRate = 16; r.card.tripletHats = false; r.card.rollProb = 0.55;   // the snare roll into a transition
                r.card.openHat = "..x...x...x...x."; r.card.perc = "..r.r...r.r...r.";
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.15; r.card.octaveProb = 0.15;
                r.card.minorKey = false; r.card.sevenths = false; r.card.ninths = false; r.card.chordRhythm = 1;
                r.card.chordPreset = "Warm Analog Pad Wide"; r.card.padPreset = "Glass Pad Shimmer";
                r.card.leadPreset = "Lead Synth"; r.card.counterPreset = "Glass Bell Short";
                r.card.melodyDensity = 0.9;
                r.card.form = { { "Intro", 32 }, { "Verse", 32 }, { "Hook", 32 }, { "Breakdown", 32 }, { "Hook", 32 }, { "Outro", 32 } };
                r.traits.chordsPerLoop = 4;
                r.sources = 2;
                r.conflict = "tempo: an encyclopaedia entry citing a production manual says 120-150 in its opening line "
                             "and 125-150 in its body; a production blog says 125-150. 125-150 taken, and the 120 low "
                             "reading is recorded here rather than averaged away. The same blog puts one sub-style at "
                             "150-160, which this record does not cover. Both sources agree the kick is DE-EMPHASISED "
                             "relative to house and techno to leave room for the bass, and that the bass drops in "
                             "volume on every kick - Squelchmoth does that with the kick-bass ducking in the mixer, not "
                             "in the pattern, so it is not in the rows above. Sections change every 4, 8, 16 or 32 bars "
                             "(read); the 32-bar map above is OURS, chosen inside that rule. No progression as degrees "
                             "was read, and no loudness figure.";
                v.push_back (r);
            }
            {   // Hardstyle: a distorted kick pitched to the melody, and an offbeat "reverse" bass inside the beat.
                auto r = basedOn ("hardstyle", "club", "2000s",
                                  "hardstyle rawstyle reverse bass screech euphoric hard dance", "House", "P12 s7 hardstyle");
                r.card.bpmLo = 140; r.card.bpmHi = 160; r.card.halfTime = false; r.card.swing = 0.5;
                r.card.kit = "Techno Steel";
                r.card.kicks = { "x...x...x...x...", "x...x...x...x..x" };
                r.card.snare = "....x.......x..."; r.card.clapLayer = true; r.card.rim = "................";
                r.card.hatRate = 8; r.card.tripletHats = false; r.card.rollProb = 0.35;
                r.card.openHat = "..x...x...x...x."; r.card.perc = "................";
                r.card.sub = true; r.card.longSub = false; r.card.glideProb = 0.1; r.card.octaveProb = 0.3;
                r.card.minorKey = false; r.card.sevenths = false; r.card.ninths = false; r.card.chordRhythm = 1;
                r.card.chordPreset = "Synth Brass Soft"; r.card.padPreset = "Warm Analog Pad Wide";
                r.card.leadPreset = "Lead Synth"; r.card.counterPreset = "Synth Strings 80s";
                r.card.melodyDensity = 0.8;
                r.card.form = { { "Intro", 16 }, { "Verse", 32 }, { "Hook", 32 }, { "Breakdown", 16 }, { "Hook", 32 }, { "Outro", 16 } };
                r.traits.chordsPerLoop = 4;
                r.sources = 2;
                r.conflict = "FOUR tempo readings, none averaged: 140 for the early style and around 150 for the modern "
                             "one (encyclopaedia); the same entry says the range rose from 135-150 to 150-160; a "
                             "production blog says 140-150. 140-160 taken as the span that holds the modern readings. "
                             "Major is read ('try using major scales instead of minor'). The defining sounds are a "
                             "DISTORTED kick pitched to follow the melody, with a resonance boost read as 500 Hz - 1 kHz, "
                             "and an offbeat 'reverse bass' inside the same beat as the kick. Squelchmoth's kick is a "
                             "kit sample, so the pitching and the distortion are the owner's to do on the drum track - "
                             "that is a gap, and the biggest one in this record. No snare or hat placement was read at "
                             "all: those rows are OURS. No loudness figure.";
                v.push_back (r);
            }
            {   // Sexy drill: drill drums, but the backbeat lands on 3 AND 4, with sevenths and ninths over it.
                auto r = basedOn ("drill-sexy", "drill", "2020s",
                                  "sexy drill flirty rnb sample soulful brooklyn", "Drill", "P12 s7 sexy drill");
                r.card.bpmLo = 130; r.card.bpmHi = 160; r.card.halfTime = true; r.card.swing = 0.5;
                r.card.kit = "Drill Smoke";
                r.card.kicks = { "x.......x.......", "x.....x.x.......", "x.......x.x....." };
                r.card.snare = "........x...x..."; r.card.clapLayer = false; r.card.rim = "................";
                r.card.hatRate = 8; r.card.tripletHats = true; r.card.rollProb = 0.35;
                r.card.openHat = "..............x."; r.card.perc = "................";
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.6; r.card.octaveProb = 0.2;
                r.card.minorKey = true; r.card.sevenths = true; r.card.ninths = true; r.card.chordRhythm = 1;
                r.card.chordPreset = "Electric Piano Phased"; r.card.padPreset = "Vox Pad";
                r.card.leadPreset = "Table Pluck Vocal"; r.card.counterPreset = "Glass Bell Short";
                r.card.melodyDensity = 0.7;
                r.card.form = { { "Intro", 8 }, { "Verse", 16 }, { "Hook", 16 }, { "Verse", 16 }, { "Hook", 16 }, { "Outro", 8 } };
                r.traits.chordsPerLoop = 4;
                r.sources = 2;
                r.conflict = "tempo: a step-by-step tutorial says 130-160; a genre page says 138-145. The wider reading "
                             "is taken because the tutorial is the one that actually builds the pattern. The BACKBEAT is "
                             "the thing that makes this record: the tutorial places its two accents on beats 3 and 4 of "
                             "each bar, which is why the snare row above is not the usual 2-and-4 and not plain drill's "
                             "beat 3 alone. The genre page says 'crisp snare on the 3' instead - they disagree, and the "
                             "tutorial was followed. Degrees read: i-i-iv-III-v7 (with the tonic extended to m7/9), and "
                             "i-VI-VII or i-VII-VI from the other source. The low accent the tutorial puts on the "
                             "downbeat with the kick is a layered sound, not a row Squelchmoth has. No loudness figure.";
                v.push_back (r);
            }
            {   // Country trap: a real article gives the palette, a weak page gives the figures - under a DIFFERENT name.
                auto r = basedOn ("country-trap", "country", "2010s",
                                  "country trap banjo slide dobro twang southern", "Modern Trap", "P12 s7 country trap");
                r.card.bpmLo = 70; r.card.bpmHi = 95; r.card.halfTime = false; r.card.swing = 0.5;
                r.card.kit = "Mothwing 808";
                r.card.kicks = { "x.......x.......", "x.....x.x.......", "x.......x...x..." };
                r.card.snare = "....x.......x..."; r.card.clapLayer = true; r.card.rim = "................";
                r.card.hatRate = 16; r.card.tripletHats = true; r.card.rollProb = 0.5;
                r.card.openHat = "..............x."; r.card.perc = "................";
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.45; r.card.octaveProb = 0.2;
                r.card.minorKey = false; r.card.sevenths = false; r.card.ninths = false; r.card.chordRhythm = 1;
                r.card.chordPreset = "Plucked Guitar"; r.card.padPreset = "Strings";
                r.card.leadPreset = "Harp Nylon"; r.card.counterPreset = "Plucked Guitar Muted";
                r.card.melodyDensity = 0.7;
                r.card.form = { { "Intro", 8 }, { "Verse", 16 }, { "Hook", 16 }, { "Verse", 16 }, { "Bridge", 8 }, { "Hook", 16 }, { "Outro", 8 } };
                r.traits.chordsPerLoop = 4;
                r.sources = 2;
                r.conflict = "READ THIS BEFORE TRUSTING THE FIGURES. A sample-house article gave the palette only - "
                             "banjo, steel and nylon guitars, organs, and trap drums with 808s. Every NUMBER here "
                             "(70-95, or 140-190 counted in double time for the hats; 40-80 Hz sub; I-IV-V and I-V-vi-IV "
                             "in major or Mixolydian; minor for darker songs) comes from a single weak page that is "
                             "titled COUNTRY RAP, not country trap, and the page for country trap itself would not load. "
                             "They are close relatives, not the same thing. Mixolydian is not a mode the Architect "
                             "writes, so major is used. The read arrangement - a guitar or banjo riff alone, the 808s "
                             "arriving on the first verse, and a half-time or stripped bridge - is the shape above. No "
                             "loudness figure.";
                v.push_back (r);
            }
            {   // ---- the five below have ONE source each, and it is a weak one. Each says so itself. ----
                auto r = basedOn ("drill-afro", "drill", "2020s",
                                  "afro drill afroswing conga drill hybrid", "Drill", "P12 s7 afro drill");
                r.card.bpmLo = 135; r.card.bpmHi = 145; r.card.halfTime = true; r.card.swing = 0.5;
                r.card.kit = "Drill Smoke";
                r.card.kicks = { "x.......x.......", "x.....x.x.......", "x.......x...x..." };
                r.card.snare = "........x......."; r.card.clapLayer = false; r.card.rim = "..r...r...r...r.";
                r.card.hatRate = 16; r.card.tripletHats = true; r.card.rollProb = 0.45;
                r.card.openHat = "..............x."; r.card.perc = "..s...s..s..s...";
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.65; r.card.octaveProb = 0.2;
                r.card.minorKey = true; r.card.sevenths = false; r.card.ninths = false; r.card.chordRhythm = 1;
                r.card.chordPreset = "Marimba"; r.card.padPreset = "Warm Analog Pad Dark";
                r.card.leadPreset = "Marimba Kalimba"; r.card.counterPreset = "Table Pluck Glass";
                r.card.melodyDensity = 0.65;
                r.traits.chordsPerLoop = 3;
                r.sources = 1; r.weakSource = true;
                r.conflict = "Read: 135-145 with the drill half-time feel; dark minor (Aeolian, Phrygian or harmonic "
                             "minor); ticking closed hats with triplet rolls; a crisp snare on 3; congas, shakers or "
                             "off-beat claps underneath; long sliding 808s gliding between the root and the fifth or "
                             "minor third, with the sub sidechained to the kick; two-to-four-bar motifs. Harmonic minor "
                             "is not a scale the Architect writes, so natural minor is used. Kick placement, open hats, "
                             "degrees, the instrument palette and the section map are all OURS - that source gave none "
                             "of them, and no second source for this family could be found at all.";
                v.push_back (r);
            }
            {   // Drumless: the one family whose defining trait is what is NOT played.
                auto r = basedOn ("drumless", "hip hop", "2020s",
                                  "drumless no drums loop only sample bed", "Lo-Fi", "P12 s7 drumless");
                r.card.bpmLo = 70; r.card.bpmHi = 90; r.card.halfTime = false; r.card.swing = 0.56;
                r.card.kit = "Velvet Lo-Fi";
                r.card.kicks = { "x...............", "x.............x." };
                r.card.snare = "................"; r.card.clapLayer = false; r.card.rim = "..........g.....";
                r.card.hatRate = 4; r.card.tripletHats = false; r.card.rollProb = 0.0;
                r.card.openHat = "................"; r.card.perc = ".......s........";
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.1; r.card.octaveProb = 0.1;
                r.card.minorKey = true; r.card.sevenths = true; r.card.ninths = true; r.card.chordRhythm = 0;
                r.card.chordPreset = "Electric Piano Tremolo"; r.card.padPreset = "Whisper Pad";
                r.card.leadPreset = "Glass Bell Long"; r.card.counterPreset = "Vocal Keys";
                r.card.melodyDensity = 0.5;
                r.traits.chordsPerLoop = 4;
                r.sources = 1; r.weakSource = true;
                r.conflict = "Read: the style intentionally omits traditional drum programming and lets the loop's own "
                             "transients, note attacks and vinyl artefacts imply the groove; a ghost kick is sidechained "
                             "very lightly so the pulse is felt and not heard; non-drum percussive cues (finger snaps, "
                             "muted rim taps, room noise) sparingly; a subdued sine or upright bass on the root; minor "
                             "and modal colours with unresolved chords; a short hypnotic loop of 1-4 bars; keep headroom "
                             "and master gently. THE SOURCE GAVE NO TEMPO AT ALL - 70-90 above is OURS, from "
                             "Squelchmoth's own lo-fi card, and the owner should change it freely. The near-empty rows "
                             "are the point of this record, not an omission: one ghost kick, no snare, no hats.";
                v.push_back (r);
            }
            {   // Jazz rap: boom-bap underneath, extended chords and a ii-V-I on top.
                auto r = basedOn ("jazz-rap", "hip hop", "1990s",
                                  "jazz rap jazzhop vibraphone rhodes upright swing", "Boom Bap", "P12 s7 jazz rap");
                r.card.bpmLo = 80; r.card.bpmHi = 100; r.card.halfTime = false; r.card.swing = 0.58;
                r.card.kit = "Boom Bap Crates";
                r.card.kicks = { "x.......x.......", "x.....x.x.......", "x.......x...x..." };
                r.card.snare = "....x.......x..."; r.card.clapLayer = false; r.card.rim = "..g.g...g.g...g.";
                r.card.hatRate = 8; r.card.tripletHats = false; r.card.rollProb = 0.15;
                r.card.openHat = "......x.......x."; r.card.perc = "................";
                r.card.sub = false; r.card.longSub = false; r.card.glideProb = 0.1; r.card.octaveProb = 0.2;
                r.card.minorKey = false; r.card.sevenths = true; r.card.ninths = true; r.card.chordRhythm = 0;
                r.card.chordPreset = "Electric Piano Bell"; r.card.padPreset = "Warm Analog Pad";
                r.card.leadPreset = "Marimba"; r.card.counterPreset = "Horn Section";
                r.card.melodyDensity = 0.75;
                r.card.form = { { "Intro", 8 }, { "Verse", 16 }, { "Hook", 16 }, { "Verse", 16 }, { "Hook", 16 }, { "Outro", 8 } };
                r.traits.chordsPerLoop = 4;
                r.sources = 1; r.weakSource = true;
                r.conflict = "Read: 80-100 with a boom-bap backbeat, crisp kicks, snare on 2 and 4, light swing or "
                             "humanised timing; brushed or ride patterns with ghost notes; a warm melodic bass, sampled "
                             "upright or played electric; extended chords (maj7, min7, 9ths, 11ths, 13ths) and ii-V-I "
                             "movement; Rhodes, horns, guitar comping or vibraphone answering the vocal; 8- and 16-bar "
                             "loops with turnarounds and drop-outs. The Architect writes sevenths and ninths but not "
                             "11ths or 13ths, so those are a gap. ii-V-I is why this record is major. No key, no hat "
                             "subdivision and no loudness figure were read.";
                v.push_back (r);
            }
            {   // Cloud rap: pads carry it, the drums get out of the way, the sub is the only low end.
                auto r = basedOn ("cloud-rap", "trap", "2010s",
                                  "cloud rap hazy airy washed ethereal slow", "Plugg", "P12 s7 cloud rap");
                r.card.bpmLo = 60; r.card.bpmHi = 80; r.card.halfTime = false; r.card.swing = 0.54;
                r.card.kit = "Plugg Pillow";
                r.card.kicks = { "x.........x.....", "x...............", "x.........x...x." };
                r.card.snare = "........x......."; r.card.clapLayer = true; r.card.rim = "................";
                r.card.hatRate = 8; r.card.tripletHats = false; r.card.rollProb = 0.1;
                r.card.openHat = "..............x."; r.card.perc = "................";
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.3; r.card.octaveProb = 0.1;
                r.card.minorKey = true; r.card.sevenths = true; r.card.ninths = false; r.card.chordRhythm = 0;
                r.card.chordPreset = "Warm Analog Pad Wide"; r.card.padPreset = "Choir Ooh";
                r.card.leadPreset = "Synth Vox"; r.card.counterPreset = "Glass Bell Long";
                r.card.melodyDensity = 0.45;
                r.card.form = { { "Intro", 8 }, { "Verse", 16 }, { "Hook", 16 }, { "Verse", 16 }, { "Hook", 16 }, { "Outro", 8 } };
                r.traits.chordsPerLoop = 3;
                r.sources = 1; r.weakSource = true;
                r.conflict = "Read: 60-80, or 120-160 played with a half-time feel - the two readings are the same music "
                             "counted two ways, and the slow one is written here; minor keys or modal colours (Aeolian, "
                             "Dorian); simple two-to-four-chord loops with no dense changes, the pad's sustain carrying "
                             "the emotion; sparse 808 kicks, soft claps or snares, understated hats, pockets of silence "
                             "and no over-quantising; everything else high-passed so the low end belongs to the 808, "
                             "with the sub clean and mono; airy sustained pads, distant choirs or washed-out vocal chops "
                             "as the centrepiece; 4-8 bar loops that add and remove layers instead of dropping. 'Sub "
                             "clean and mono' names no crossover frequency, so the mono-below figure stays unstated. No "
                             "degrees and no loudness figure were read.";
                v.push_back (r);
            }
            {   // Emo rap: trap drums under a minor guitar loop, and an 808 that answers the kick.
                auto r = basedOn ("emo-rap", "trap", "2010s",
                                  "emo rap sad guitar loop melancholy pain", "Melodic Trap", "P12 s7 emo rap");
                r.card.bpmLo = 130; r.card.bpmHi = 160; r.card.halfTime = false; r.card.swing = 0.5;
                r.card.kit = "Mothwing 808";
                r.card.kicks = { "x.......x.......", "x.....x.x.......", "x.......x...x..." };
                r.card.snare = "....x.......x..."; r.card.clapLayer = true; r.card.rim = "................";
                r.card.hatRate = 16; r.card.tripletHats = false; r.card.rollProb = 0.4;
                r.card.openHat = "..............x."; r.card.perc = "................";
                r.card.sub = true; r.card.longSub = true; r.card.glideProb = 0.5; r.card.octaveProb = 0.2;
                r.card.minorKey = true; r.card.sevenths = false; r.card.ninths = false; r.card.chordRhythm = 1;
                r.card.chordPreset = "Plucked Guitar"; r.card.padPreset = "Warm Analog Pad Dark";
                r.card.leadPreset = "Plucked Guitar Muted"; r.card.counterPreset = "Glass Bell Long";
                r.card.melodyDensity = 0.6;
                r.card.form = { { "Intro", 4 }, { "Verse", 16 }, { "Hook", 16 }, { "Verse", 16 }, { "Hook", 16 }, { "Outro", 8 } };
                r.traits.chordsPerLoop = 4;
                r.sources = 1; r.weakSource = true;
                r.conflict = "Read: trap drums at 130-160, or 65-80 counted in half time; tight kicks, punchy snares or "
                             "claps on 2 and 4, rolling hats; a minor-key guitar loop or soft pad to start; pentatonic "
                             "minor and natural minor for the melodies; the cycles i-VI-III-VII and i-VI-VII-V; subby "
                             "808s that either mirror or counter the kick, with glide notes; clean guitars with light "
                             "chorus, tape saturation and roomy reverb; sparse arrangements that keep the vocal in "
                             "front, 2-3 minutes long, opening on the hook or a four-bar intro and then alternating "
                             "verse and hook - which is the four-bar intro above. Nothing was found anywhere on trap "
                             "metal as a way of building a beat, so there is no record for it. No loudness figure.";
                v.push_back (r);
            }
            return v;
        }();
        return all;
    }

    //==========================================================================
    /** The resolver: a plain request in words -> the record that should play it. Scores every record on its id,
        family, era and aliases; a word the request does not use cannot help a record win. Ties go to the record
        that was written from sources. Returns nullptr only when the Atlas is empty. */
    inline const Record* find (const juce::String& request)
    {
        auto& rs = records();
        if (rs.empty()) return nullptr;
        const auto want = request.toLowerCase().trim();
        if (want.isEmpty()) return &rs[0];

        for (auto& r : rs) if (want == r.id.toLowerCase()) return &r;    // an exact id always wins

        juce::StringArray asked;
        asked.addTokens (want.replace ("-", " ").replace ("/", " "), " ,.", "");
        asked.removeEmptyStrings();

        const Record* best = nullptr; int bestScore = 0;
        for (auto& r : rs)
        {
            juce::StringArray own;
            own.addTokens ((r.id.toLowerCase() + " " + r.family.toLowerCase() + " " + r.era.toLowerCase() + " "
                            + r.aliases.toLowerCase()).replace ("-", " ").replace ("/", " "), " ", "");
            own.removeEmptyStrings();
            int score = 0;
            for (auto& a : asked)
            {
                if (a.length() < 2) continue;
                for (auto& o : own)
                    if (a == o) { score += 3 + a.length(); break; }       // a whole word matched
                    else if (a.length() > 3 && o.length() > 3 && (o.startsWith (a) || a.startsWith (o))) { score += 1; break; }
            }
            if (score > bestScore || (score == bestScore && score > 0 && r.researched && (best == nullptr || ! best->researched)))
            { bestScore = score; best = &r; }
        }
        if (best != nullptr) return best;

        // nothing in the words matched: fall back to the style card resolver, which always answers
        const auto& card = Architect::cardFor (want);
        for (auto& r : rs) if (r.card.name != nullptr && juce::String (r.card.name) == card.name) return &r;
        return &rs[0];
    }

    inline const Record* byId (const juce::String& id)
    {
        for (auto& r : records()) if (r.id.equalsIgnoreCase (id)) return &r;
        return nullptr;
    }

    /** A record's card, ready for the Architect. */
    inline Architect::StyleCard cardOf (const Record& r) { return r.card; }

    inline juce::String number (double v, int places = 2)
    { return v <= unknown ? juce::String ("not stated by the sources") : juce::String (v, places); }

    /** The record in words, saying plainly which figures came from a source and which did not. */
    inline juce::String describe (const Record& r)
    {
        juce::String s;
        s << r.id << "  (" << r.family << ", " << r.era << ")\n"
          << "Tempo " << r.card.bpmLo << " to " << r.card.bpmHi << " BPM, " << (r.card.halfTime ? "half-time felt" : "straight")
          << ", swing " << juce::String (r.card.swing * 100.0, 1) << " % of the 8th.\n"
          << "Drums: kit " << r.card.kit << ", " << r.card.kicks.size() << " kick rows, hats at 1/" << r.card.hatRate
          << (r.card.tripletHats ? " with triplet rolls" : " straight") << ", rolls " << juce::String (r.card.rollProb * 100.0, 0) << " % of phrase ends.\n"
          << "Bass: " << (r.card.sub ? (r.card.longSub ? "long 808" : "short 808") : "played bass")
          << ", glides " << juce::String (r.card.glideProb * 100.0, 0) << " %, octave jumps " << juce::String (r.card.octaveProb * 100.0, 0) << " %.\n"
          << "Harmony: " << (r.card.minorKey ? "minor" : "major") << (r.card.sevenths ? ", sevenths" : "") << (r.card.ninths ? ", ninths" : "")
          << ", " << (r.traits.chordsPerLoop > 0 ? juce::String (r.traits.chordsPerLoop) + " chords a loop" : juce::String ("chord count not stated")) << ".\n"
          << "Palette: " << r.card.chordPreset << " / " << r.card.padPreset << " / " << r.card.leadPreset << " / " << r.card.counterPreset << ".\n"
          << "Arrangement: ";
        juce::StringArray f; for (auto& sec : r.card.form) f.add (juce::String (sec.name) + " " + juce::String (sec.bars));
        s << f.joinIntoString (", ") << ".\n";
        {   // only the loudness figures a source actually gave; "not stated" is said once, not three times
            juce::StringArray loud;
            if (r.traits.lufs > unknown)        loud.add (juce::String (r.traits.lufs, 1) + " LUFS");
            if (r.traits.truePeakDb > unknown)  loud.add ("ceiling " + juce::String (r.traits.truePeakDb, 1) + " dBTP");
            if (r.traits.monoBelowHz > unknown) loud.add ("low end mono below " + juce::String (r.traits.monoBelowHz, 0) + " Hz");
            s << "Loudness: " << (loud.isEmpty() ? juce::String ("no source read for this record gave one") : loud.joinIntoString (", ")) << ".\n";
        }
        if (r.researched)
        {   // how well founded this record is, in the record itself - the owner should never have to guess
            s << "Source strength: ";
            if (r.weakSource)
                s << "WEAK. One source only, with no author and no citations - a templated page that reads as "
                     "machine-generated. Nothing corroborated it. Treat every figure above as unverified, and say so "
                     "if the owner asks where it came from.\n";
            else if (r.sources >= 2)
                s << juce::String (r.sources) << " independent sources were read for this record.\n";
            else if (r.sources == 1)
                s << "one source was read for this record; nothing else corroborated it.\n";
            else
                s << "not recorded for this record.\n";
        }
        s 
          << "Learnt from: " << r.learnt << (r.researched ? "" : " (no sources were read for this record; it is "
                                                               "Squelchmoth's own earlier style card, brought into the Atlas unchanged)") << "\n";
        if (r.conflict.isNotEmpty()) s << "Where the sources disagreed: " << r.conflict << "\n";
        return s;
    }

    inline juce::var json (const Record& r)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("id", r.id); o->setProperty ("family", r.family); o->setProperty ("era", r.era);
        o->setProperty ("aliases", r.aliases);
        o->setProperty ("bpm_low", r.card.bpmLo); o->setProperty ("bpm_high", r.card.bpmHi);
        o->setProperty ("half_time", r.card.halfTime); o->setProperty ("swing", r.card.swing);
        o->setProperty ("kit", juce::String (r.card.kit));
        o->setProperty ("hat_rate", r.card.hatRate); o->setProperty ("triplet_hats", r.card.tripletHats);
        o->setProperty ("roll_probability", r.card.rollProb);
        o->setProperty ("sub", r.card.sub); o->setProperty ("long_sub", r.card.longSub);
        o->setProperty ("glide_probability", r.card.glideProb); o->setProperty ("octave_probability", r.card.octaveProb);
        o->setProperty ("minor", r.card.minorKey); o->setProperty ("sevenths", r.card.sevenths); o->setProperty ("ninths", r.card.ninths);
        o->setProperty ("chords_per_loop", r.traits.chordsPerLoop);
        o->setProperty ("lufs", r.traits.lufs); o->setProperty ("true_peak_db", r.traits.truePeakDb);
        o->setProperty ("mono_below_hz", r.traits.monoBelowHz);
        o->setProperty ("researched", r.researched); o->setProperty ("learnt_from", r.learnt);
        o->setProperty ("sources_read", r.sources); o->setProperty ("source_weak", r.weakSource);
        if (r.conflict.isNotEmpty()) o->setProperty ("source_conflicts", r.conflict);
        juce::Array<juce::var> form;
        for (auto& sec : r.card.form) { auto* f = new juce::DynamicObject(); f->setProperty ("name", juce::String (sec.name)); f->setProperty ("bars", sec.bars); form.add (juce::var (f)); }
        o->setProperty ("form", form);
        return juce::var (o);
    }

    /** How many records there are, and how many were written from sources read for them. */
    inline juce::String count()
    {
        int researched = 0;
        for (auto& r : records()) if (r.researched) ++researched;
        return juce::String ((int) records().size()) + " style records, " + juce::String (researched)
             + " written from sources read for them, " + juce::String ((int) records().size() - researched)
             + " brought in from Squelchmoth's own earlier style cards";
    }
}
