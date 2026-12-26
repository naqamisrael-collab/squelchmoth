#pragma once
// Squelchmoth - the Songbook's written loops (see Songbook.h for the notation). Original writing, every bar.
// Each style has its own drums, its own bass habit, its own chord vocabulary and its own kind of tune:
//   pain rap         a sad piano broken into eighths over a West Coast bounce, the 808 following the roots
//                    2.70.3: four pieces written whole (Songbook.h, manner 1). The first is the beat the owner's ear passed,
//                    note for note; the other three are written the same way - voicings chosen by hand, a chord struck and
//                    left to die away, a pickup into the next bar, an eight-bar tune in phrases with rests, a music box
//                    answering in the gaps, an 808 written on the kicks.
//   laid back        major ninths on an electric piano, a cool vibraphone, nothing in a hurry
//   chill rap        a guitar or keys loop with jazz in it, drums with weight, room for a voice
//   dallas           soul strings and horns over half-time trap drums and a big 808
//   dark west coast  a low piano figure that leans on the flat second, hard claps, an 808 that slides
//   melodic trap     a guitar arpeggio, long 808 notes, fast hats with rolls, a tune that sighs
//   neo soul         a keyboard player's vamp with ninths and a sharp nine, a bass that talks back, drums that drag
//   90s r&b          the slow jam (bell-toned keys, snaps) and the swing-beat (stabs, busy synth bass)
//   jazz rap         a walking upright bass, a ride cymbal, a horn
//   soul sample      a chopped soul record that never existed: struck strings, a choir riff, hard drums
//   bay area         the drum machine, the funk bass riff, a high synth
//   g-funk           the legato low synth bass, the whine lead, ninths on the keys
//   quiet storm      rim click, shaker, congas, a saxophone taking its time

namespace Songbook
{
    inline const std::vector<Song>& songs()
    {
        static const std::vector<Song> all {
            // ------------------------------------------------------------------ pain rap
            { "pain rap", "pain 1", true, 86, 96, 0.5, "Mothwing 808",
              "x..x....x.x.....|x..x....x.x...x.", nullptr, "....x.......x...", "x.x.x.x.x.x.x.x.|x.x.x.x.x.x.xrx.", "................|..............x.", nullptr, nullptr, nullptr,
              "i | bVImaj7 | iv7 | v7", "x.x.x.x.x.x.x.x.", 2,
              "1/3 1/5 1/2 1/6 | b6,/3 b6,/5 b6,/2 b6,/6 | 4,/3 4,/5 4,/2 4,/6 | 5,/3 5,/5 5,/2 5,/2 ~b7,/4", true,
              "-/2 5/2 1'/2 b3'/4 2'/2 1'/4 | -/2 b3/2 5/2 1'/4 b7/2 5/4 | -/2 4/2 b6/2 1'/4 b7/2 b6/4 | -/2 5/2 b7/2 2'/4 1'/2 b7/2 5/2",
              "b3/8 2/8 | 1/8 b7,/8 | b6,/8 1/8 | b7,/8 2/8",
              "Grand Piano", nullptr, "Grand Piano", "String Section", nullptr, -9.5, 0, 0, 0, false },
            { "pain rap", "pain 2", true, 80, 90, 0.5, "Mothwing 808",
              "x.....x...x.....|x.....x..xx.....|x.....x...x.....|x.....x...x...x.", nullptr, "....x.......x...", "x.x.x.x.x.x.x.x.|x.x.x.xrx.x.x.x.", "......x.........|................", nullptr, nullptr, nullptr,
              "i | v7 | bVImaj7 | iv7", "x.x.x.xxx.x.x.x.", 2,
              "1/6 1/4 1/6 | 5,/6 5,/3 5,/1 5,/6 | b6,/6 b6,/4 b6,/6 | 4,/6 4,/4 4,/2 ~5,/4", true,
              "1'/3 b7/3 5/10 | -/4 4/2 5/2 b7/4 5/4 | 1'/3 2'/3 b3'/10 | -/4 b3'/2 1'/2 b6/4 5/4",
              nullptr,
              "Acoustic Guitar", "String Section", "Grand Piano", nullptr, nullptr, -9.5, 0, 0, 0, false },
            { "pain rap", "pain 3", true, 88, 98, 0.5, "Mothwing 808",
              "x.....x.x.......|x.....x.x.....x.", nullptr, "....x.......x...", "x.x.x.x.x.x.x.x.|x.x.x.x.xrx.x.xr", nullptr, nullptr, nullptr, nullptr,
              "i | bVI | bIII | bVII", "X-----x-..x---x-", 3,
              "1/6 1/2 1/8 | b6,/6 b6,/2 b6,/8 | b3/6 b3/2 b3/8 | b7,/6 b7,/2 b7,/4 ~1/4", true,
              "5/2 b3'/2 2'/2 b3'/2 5/2 b3'/2 2'/2 1'/2 | 5/2 b3'/2 2'/2 b3'/2 5/2 b3'/2 1'/4 | 5/2 b3'/2 2'/2 b3'/2 5/2 b7/2 2'/2 b7/2 | 4/2 2'/2 1'/2 2'/2 4/2 b7/2 2'/4",
              "1/16 | b6,/16 | b7,/16 | b7,/8 2/8",
              "Grand Piano", nullptr, "Music Box", "String Section", nullptr, -9.5, 0, 0, 0, false },

            // pieces written whole (these are the book of the style; the three loops above stay for the record). The backbeat is a
            // snare with a clap laid on it, as in the beat that passed: the clap is where its 2 to 6 kHz came from.
            { "pain rap", "ballad 1", true, 86, 96, 0.5, "Chrome Trap",
              "x.........x.....|x.......x.x.....|x.........x.....|x.....x...x...x.", "....x.......x...|....x.......x...|....x.......x...|....x.......x..x", "....x.......x...",
              "X.x.X.x.X.x.X.x.|X.x.X.x.X.xgX.x.|X.x.X.x.X.x.X.x.|X.x.X.xrX.x.X.r.", "..............x.|................|..............x.|................", nullptr, nullptr, nullptr,
              "iadd9 | bVImaj7 | iv7 | V7sus4 V7 | i7 | bVImaj7 | iv7 | V7",
              "X--------.......|X--------.......|X--------.......|X-------x-------|X--------.......|X--------.......|X--------.......|X-------........", 4,
              "1/10 1/6 | b6,/8 b6,/2 b6,/6 | 4/10 4/6 | 5,/6 5,/4 5,/2 ~5/4", true,
              "-/4 5,/2 b7,/2 1/4 b7,/2 5,/2 | 1/6 b7,/2 b6,/4 5,/4 | -/4 b6,/2 b7,/2 1/3 b3/3 1/2 | 2/6 1/2 7,/6 5,/2 | -/4 5,/2 b7,/2 1/4 b3/4 | b3/4 2/2 1/2 b7,/4 b6,/2 5,/2 | b6,/6 1/2 4/4 b3/2 1/2 | 2/4 7,/4 5,/8",
              "-/16 | -/12 b3/2 1/2 | -/16 | -/12 2/2 5/2 | -/16 | -/12 b3/2 b6/2 | -/16 | -/12 2/2 7,/2",
              "Grand Piano", "Ooh Choir Hum", "Grand Piano", "Music Box Celesta", "Classic 808", -9.5, 0, 0, 0, false, 0, 7,
              "b3 5 2' | 1 b3 5 | 1 b3 b6 | 1 2 4 ; 7, 2 4 | b3 5 b7 | 1 b3 5 | 1 b3 b6 | 7, 2 4",
              "-/12 2/2 b3/2 | -/12 b3/2 1/2 | -/10 1/2 b3/2 b6/2 | -/16 | -/12 5/2 b7/2 | -/10 5/2 b3/2 1/2 | -/12 b3/2 b6/2 | -/8 5,/2 7,/2 2/2 4/2", 1 },
            { "pain rap", "ballad 2", true, 86, 94, 0.5, "Chrome Trap",
              "x..x..x.........|x..x..x...x.....|x..x..x.........|x..x..x.....x.x.", "....x.......x...|....x.......x...|....x.......x...|....x.......x.x.", "....x.......x...",
              "X.x.X.x.X.x.X.x.|X.x.X.x.X.x.Xrx.|X.x.X.x.X.x.X.x.|X.x.Xrx.X.x.X.t.", "..........x.....|................|..........x.....|................", nullptr, nullptr, nullptr,
              "bVImaj7 | bVIIadd9 | i7 | iadd9 | bVImaj7 | bVIIadd9 | v7 | isus2 i",
              "X--------.......|X--------.......|X--------.......|X--------.......|X--------.......|X--------.......|X--------.......|X-------x-------", 4,
              "b6,/3 b6,/3 b6,/10 | b7,/3 b7,/3 b7,/4 b7,/6 | 1/3 1/3 1/10 | 1/3 1/3 1/6 b7,/4 | b6,/3 b6,/3 b6,/10 | b7,/3 b7,/3 b7,/4 b7,/6 | 5,/3 5,/3 5,/10 | 1/3 1/3 1/6 ~1'/4", true,
              "-/2 5/4 b3/2 1/4 b3/4 | 2/6 1/2 b7,/8 | -/2 5/4 b3/2 4/4 b3/4 | 2/4 1/4 -/8 | -/2 5/4 b3/2 1/4 b3/2 5/2 | b7/6 5/2 4/8 | b3/6 2/2 b7,/4 2/4 | 1/10 -/6",
              "-/16 | -/12 2/2 4/2 | -/16 | -/10 5/2 b3/2 2/2 | -/16 | -/12 b7,/2 2/2 | -/16 | -/10 5/2 b3/2 1/2",
              "Grand Piano", "Ooh Choir Hum", "Grand Piano", "Music Box Celesta", "Classic 808", -9.5, 0, 0, 0, false, 0, 7,
              "b3 5 1' | 2 4 1' | b3 5 b7 | b3 5 2' | b3 5 1' | 2 4 1' | 2 4 b7 | 2 5 1' ; b3 5 1'",
              "-/12 5/2 b3/2 | -/12 4/2 5/2 | -/10 b3/2 5/2 b7/2 | -/16 | -/12 b3/2 1/2 | -/10 2/2 4/2 b7/2 | -/12 b7/2 5/2 | -/16", 1 },
            { "pain rap", "ballad 3", true, 82, 92, 0.5, "Chrome Trap",
              "x.........x.....|x.....x...x.....|x.........x.....|x.....x...x..x..", "....x.......x...|....x.......x...|....x.......x...|....x.......x.x.", "....x.......x...",
              "X.x.X.x.X.x.X.x.|X.x.X.x.X.xrX.x.|X.x.X.x.X.x.X.x.|X.x.X.x.Xrx.X.xr", "......x.........|................|......x.........|................", nullptr, nullptr, nullptr,
              "isus2 | i | iv7 | bVII | bVImaj7 | bVImaj7 | V7sus4 | V7",
              "X--------.......|X--------.......|X--------.......|X--------.......|X--------.......|X--------.......|X--------.......|X-------........", 4,
              "1/10 1/6 | 1/6 1/4 1/6 | 4/10 4/6 | b7,/6 b7,/4 b7,/3 b7,/3 | b6,/10 b6,/6 | b6,/6 b6,/4 b6,/6 | 5,/10 5,/6 | 5,/6 5,/4 5,/3 ~5/3", true,
              "-/4 5,/2 5,/2 5,/2 b7,/6 | 1/4 b7,/2 5,/2 -/8 | -/4 4,/2 4,/2 4,/2 b6,/6 | b7,/4 b6,/2 4,/2 -/8 | -/4 1/2 1/2 1/2 b3/6 | 4/4 b3/2 1/2 b3/4 1/4 | 2/6 1/2 5,/4 1/4 | 7,/8 5,/8",
              "-/16 | -/8 b3/2 2/2 1/4 | -/16 | -/8 2/2 1/2 b7,/4 | -/16 | -/16 | -/16 | -/12 2/2 4/2",
              "Grand Piano", "Ooh Choir Hum", "Grand Piano", "Music Box Celesta", "Classic 808", -9.5, 0, 0, 0, false, 0, 9,
              "2 5 1' | b3 5 1' | b3 b6 1' | 2 4 b7 | b3 5 1' | 1 b3 5 | 1 2 4 | 7, 2 4",
              "-/12 1/2 2/2 | -/10 5/2 b3/2 1/2 | -/12 b6/2 4/2 | -/16 | -/12 5/2 b3/2 | -/10 1/2 b3/2 5/2 | -/16 | -/10 7,/2 2/2 4/2", 1 },
            { "pain rap", "ballad 4", true, 88, 98, 0.5, "Chrome Trap",
              "x.....x...x.....|x..x......x.....|x.....x...x.....|x..x......x..x..", "....x.......x...|....x.......x...|....x.......x...|....x.......x..x", "....x.......x...",
              "X.x.X.x.X.x.X.x.|X.x.X.x.Xrx.X.x.|X.x.X.x.X.x.X.x.|X.x.X.x.X.x.t.x.", "..............x.|................|................|................", nullptr, nullptr, nullptr,
              "i7 | bIIImaj7 | bVImaj7 | V7sus4 V7 | i7 | bIIImaj7 | iv7 | bVII",
              "X--------.......|X--------.......|X--------.......|X-------x-------|X--------.......|X--------.......|X--------.......|X-----------....", 4,
              "1/6 1/4 1/6 | b3/3 b3/7 b3/6 | b6,/6 b6,/4 b6,/6 | 5,/3 5,/7 5,/3 ~5/3 | 1/6 1/4 1/6 | b3/3 b3/7 b3/6 | 4/6 4/4 4/6 | b7,/3 b7,/7 b7,/3 b7,/3", true,
              "b3/6 2/2 1/2 b7,/6 | -/2 b7,/2 1/2 2/2 b3/8 | 5/6 b3/2 1/2 b3/6 | 2/8 7,/4 -/4 | b3/6 2/2 1/2 b7,/6 | -/2 b7,/2 1/2 b3/2 5/8 | b6/6 5/2 b3/4 4/4 | 2/6 b7,/2 -/8",
              "-/16 | -/16 | -/16 | -/12 4/2 2/2 | -/12 5/2 b3/2 | -/16 | -/16 | -/8 2/2 4/2 b7/4",
              "Grand Piano", "Ooh Choir Hum", "Grand Piano", "Music Box Celesta", "Classic 808", -9.5, 0, 0, 0, false, 0, 8,
              "b3 5 b7 | 5 b7 2' | 5 1' b3' | 4 1' 2' ; 4 7 2' | b3 5 b7 | 5 b7 2' | b6 1' b3' | 4 b7 2'",
              "-/12 5/2 b7/2 | -/10 2'/2 b7/2 5/2 | -/12 1'/2 5/2 | -/16 | -/12 b7/2 5/2 | -/12 5/2 b7/2 | -/10 b6/2 1'/2 b3'/2 | -/12 4/2 2/2", 1 },

            // ------------------------------------------------------------------ laid back
            { "laid back", "cruise 1", false, 90, 100, 0.54, "Neon Trap - Tight",
              "x.....x...x.....|x..x..x...x..x..", nullptr, "....x.......x...", "x.x.x.x.x.x.x.x.|x.x.x.x.x.xxx.x.", "..........x.....|................", nullptr, nullptr, nullptr,
              "IVmaj9 | iii7 | ii9 | V9sus4", "X---------x-----|X---------..x---", 1,
              "4,/6 4,/4 4,/6 | 3,/3 3,/3 3,/4 3,/3 3,/3 | 2,/6 2,/4 2,/6 | 5,/3 5,/3 5,/4 5,/3 5,/3", true,
              "-/4 3'/2 5'/2 3'/4 2'/4 | -/4 2'/2 5/2 7/8 | -/4 3'/2 5'/2 3'/4 1'/4 | -/4 2'/2 1'/2 6/4 5/4",
              "-/16 | -/8 3/1 5/1 6/2 5/2 3/2 | -/16 | -/8 6/1 1'/1 2'/2 1'/2 6/2",
              "Reed Electric Piano", "Warm Analog Pad", "Vibraphone", "Acoustic Guitar", nullptr, -10.0, 0, 0, 0, false },
            { "laid back", "cruise 2", true, 84, 92, 0.58, "Boom Bap Crates - Soft",
              "x.....x...x.....|x.....x.........|x.....x...x..x..|x.....x.........", "....x.......x...", nullptr, "x.xgx.x.x.xgx.x.", nullptr, nullptr, nullptr, nullptr,
              "i9 | IV13 | i9 | IV13", "x-----x---..x-..|x-----..x-----..", 1,
              "1/3 -/3 1/2 b7,/2 1/2 -/2 5,/2 | 4,/3 -/3 4,/2 6,/2 1/2 -/2 5,/2 | 1/3 -/3 1/2 b3/2 4/2 b3/2 1/2 | 4,/3 -/3 4,/2 6,/2 1/2 6,/2 5,/2", false,
              "5/6 b7/2 5/2 4/2 b3/4 | 4/6 5/2 6/8 | 5/6 b7/2 1'/2 b7/2 5/4 | 6/6 5/2 4/2 b3/2 2/4",
              nullptr,
              "Reed Electric Piano", "String Section", "Flute", nullptr, "Electric Bass", -11.0, 0, 0, 0, true },

            // ------------------------------------------------------------------ chill rap
            { "chill rap", "chill 1", true, 82, 92, 0.54, "Neon Trap - Tight",
              "x......x..x.....|x..x...x..x.....", nullptr, "....x.......x...", "x.x.x.xxx.x.x.x.|x.x.x.x.x.xxx.x.", nullptr, nullptr, nullptr, nullptr,
              "iv9 | bVII13 | bIIImaj9 | bVImaj7", "x.x.x.x.x.x.x.x.", 2,
              "4,/7 4,/3 4,/6 | b7,/3 b7,/4 b7,/3 b7,/6 | b3/7 b3/3 b3/6 | b6,/3 b6,/4 b6,/3 b6,/6", true,
              "-/2 1'/2 b3'/2 5'/2 4'/4 b3'/4 | -/2 2'/2 4'/2 2'/2 1'/4 b7/4 | -/2 b7/2 2'/2 4'/2 b3'/8 | -/2 1'/2 b3'/2 5'/2 4'/2 b3'/2 1'/4",
              nullptr,
              "Acoustic Guitar", nullptr, "Flute", nullptr, nullptr, -10.0, 0, 0, 0, false },
            { "chill rap", "chill 2", true, 86, 94, 0.58, "Boom Bap Crates",
              "x......x..x.....|x.....x...x..x..", "....x.......x...|....x..g....x...", nullptr, "x.x.x.x.x.x.x.x.", "................|..............x.", nullptr, nullptr, nullptr,
              "i9 | iv9 | bVII13 | bIIImaj7 V7#9", "x-----..x---x-..|x-----..x-----..|..x---..x-----..|x-----..x-----..", 1,
              "1/4 -/2 1/2 b3/2 4/2 #4/2 5/2 | 4/4 -/2 4/2 b6/2 b7/2 1'/2 b7/2 | b7,/4 -/2 b7,/2 2/2 4/2 b6/2 4/2 | b3/4 -/2 b3/2 5,/2 7,/2 2/2 5,/2", false,
              "-/4 5/2 b7/2 2'/3 1'/5 | -/4 b6/2 1'/2 b3'/3 1'/5 | -/4 4/2 b6/2 1'/3 b7/5 | 5/4 b7/2 5/2 -/2 5/2 7/2 2'/2",
              nullptr,
              "Reed Electric Piano", nullptr, "Trumpet", nullptr, "Upright Bass", -10.5, -1, 0, 0, false },

            // ------------------------------------------------------------------ dallas (soul over half-time trap drums)
            { "dallas", "dallas 1", false, 148, 160, 0.5, "Neon Trap",
              "x.......x.....x.|..x.......x.....|x.......x.....x.|..x...x...x.....", "........x.......", "........x.......", "x.x.x.x.x.x.x.x.|x.x.x.x.x.x.t.x.|x.x.x.x.x.x.x.x.|x.x.r.x.x.x.x.rr", "................|..............x.", nullptr, nullptr, nullptr,
              "Imaj7 | Imaj7 | iii7 | iii7 | vi7 | vi7 | IVmaj7 | V9sus4", "X---------------|..........x-----", 0,
              "1/8 1/6 1/2 | -/2 1/8 1/6 | 3,/8 3,/6 3,/2 | -/2 3,/4 3,/4 3,/6 | 6,/8 6,/6 6,/2 | -/2 6,/8 6,/6 | 4,/8 4,/6 4,/2 | -/2 5,/4 5,/4 ~7,/6", true,
              "3'/6 2'/2 1'/8 | -/8 5/4 6/4 | 7/6 6/2 5/8 | -/8 5/4 7/4 | 1'/6 7/2 6/8 | -/8 6/4 1'/4 | 6/6 5/2 4/4 6/4 | 5/8 2'/8",
              "-/16 | -/8 5/2 -/2 5/2 -/2 | -/16 | -/8 3/2 -/2 5/2 -/2 | -/16 | -/8 3/2 -/2 6/2 -/2 | -/16 | -/4 2/2 -/2 2/2 4/2 5/4",
              "String Section", nullptr, "Trumpet", "Grand Piano", nullptr, -8.5, -1, 0, 0, true },

            // ------------------------------------------------------------------ dark west coast
            { "dark west coast", "dark west 1", true, 94, 104, 0.5, "Neon Trap - Hard",
              "x..x..x...x.x...|x..x..x.....x.x.", nullptr, "....x.......x...", "x.x.x.x.x.x.x.x.|x.x.xrx.x.x.x.xr", "..x.......x.....", nullptr, nullptr, nullptr,
              "i | i | i | bII", "x---------------", 0,
              "1/3 1/3 1/4 1/2 1/4 | 1/3 1/3 1/6 1/2 ~b2/2 | 1/3 1/3 1/4 1/2 1/4 | b2/3 b2/3 b2/4 b2/2 ~1/4", true,
              "1/3 b3/3 2/2 1/2 -/2 b6,/2 5,/2 | 1/3 b3/3 2/2 1/2 -/2 b2/2 1/2 | 1/3 b3/3 2/2 1/2 -/2 b6,/2 5,/2 | 1/3 b3/3 4/2 b3/2 -/2 b2/2 1/2",
              "-/8 5/2 -/2 5/2 -/2 | -/16 | -/8 b6/2 -/2 5/2 -/2 | -/16",
              "Strings Dark", nullptr, "Grand Piano", "Dark Bell", nullptr, -8.5, -1, 1, 0, true },
            { "dark west coast", "dark west 2", true, 90, 100, 0.5, "Neon Trap - Hard",
              "x.....x..x..x...|x..x..x.....x...", nullptr, "....x.......x...", "x.x.x.x.x.x.x.x.|x.x.x.x.xrx.x.x.", nullptr, nullptr, nullptr, nullptr,
              "i | bVI | iv | V", "x---------------", 0,
              "1/6 1/3 1/3 1/4 | b6,/3 b6,/3 b6,/6 b6,/4 | 4,/6 4,/3 4,/3 4,/4 | 5,/3 5,/3 5,/6 ~7,/4", true,
              "5/4 b6/4 5/4 b3/4 | 1/4 b3/4 1/4 b6,/4 | 4/4 b6/4 4/4 1/4 | 5/4 7/4 2'/4 7/4",
              "1'/16 | 1'/16 | 1'/16 | 7/16",
              "Cinematic Strings Low", nullptr, "Tubular Church", "Ahh Choir Mens", nullptr, -8.5, 0, 0, 1, true },

            // ------------------------------------------------------------------ melodic trap
            { "melodic trap", "melodic 1", true, 138, 150, 0.5, "Neon Trap",
              "x.........x.....|......x.........|x.........x.....|......x...x.....", "........x.......", "........x.......", "x.x.x.x.x.x.x.x.|x.x.x.x.x.x.t.x.|x.x.x.x.x.x.x.x.|x.x.r.x.x.x.x.rr", "................|..............x.|................|................", nullptr, nullptr, nullptr,
              "i | i | bVImaj7 | bVImaj7 | bIII | bIII | v7 | v7", "x.x.x.x.x.x.x.x.", 2,
              "1/10 1/6 | -/6 1/10 | b6,/10 b6,/6 | -/6 b6,/4 b6,/6 | b3/10 b3/6 | -/6 b3/10 | 5,/10 5,/6 | -/6 5,/4 ~b7,/6", true,
              "-/4 5/4 1'/4 b3'/4 | 2'/6 1'/2 b7/8 | -/4 b6/4 1'/4 b3'/4 | 2'/6 b3'/2 1'/8 | -/4 b7/4 2'/4 4'/4 | b3'/6 2'/2 b7/8 | -/4 5/4 b7/4 2'/4 | 1'/6 b7/2 5/8",
              nullptr,
              "Acoustic Guitar", nullptr, "Flute", nullptr, nullptr, -8.5, 0, 0, 0, false },
            { "melodic trap", "melodic 2", true, 140, 156, 0.5, "Neon Trap",
              "x.....x.........|..x.......x.....|x.....x.........|..x.....x.x.....", "........x.......", "........x.......", "x.x.x.x.x.x.x.x.|x.x.x.r.x.x.x.x.|x.x.x.x.x.x.x.x.|x.x.x.x.x.t.x.rr", "..............x.|................", nullptr, nullptr, nullptr,
              "bVImaj7 | bVImaj7 | bVII | bVII | i7 | i7 | i7 | v7", "X-------x-----x-|..x-----x-------", 3,
              "b6,/6 b6,/10 | -/2 b6,/8 b6,/6 | b7,/6 b7,/10 | -/2 b7,/8 b7,/6 | 1/6 1/10 | -/2 1/8 1/6 | 1/6 1/10 | -/2 5,/6 5,/2 ~b7,/6", true,
              "b3'/4 2'/4 1'/8 | -/8 1'/2 2'/2 b3'/4 | 2'/4 1'/4 b7/8 | -/8 b7/2 1'/2 2'/4 | 1'/4 b7/4 5/8 | -/8 5/2 b7/2 1'/4 | b3'/4 2'/4 1'/8 | 2'/8 b7/8",
              nullptr,
              "Grand Piano", nullptr, "Kalimba", nullptr, nullptr, -8.5, 0, 0, 0, false },

            // ------------------------------------------------------------------ neo soul
            { "neo soul", "neo 1", true, 76, 88, 0.64, "Neo-Soul Dust",
              "x......x..x.....|x.....x...x..x..", "....x.......x...", nullptr, "X.x.X.x.X.x.X.x.", "................|..............x.", nullptr, "..g....g.g....g.", nullptr,
              "i9 | iv9 bVII13 | bIIImaj9 bVImaj9 | iim7b5 V7#9", "x-----..x-..x---|x-----..x-----..|x-----..x-----.>|x-----..x---x-..", 1,
              "1/3 -/1 1/2 b7,/2 1/3 -/1 5,/2 b7,/2 | 4,/3 -/1 4,/2 1/2 b7,/3 -/1 b7,/2 2/2 | b3/3 -/1 b3/2 5/2 b6,/3 -/1 b6,/2 1/2 | 2/3 -/1 2/2 b6,/2 5,/3 -/1 5,/2 7,/2", false,
              "-/8 5/1 b7/1 1'/2 b3'/2 1'/2 | -/10 b7/2 5/2 4/2 | -/8 b7/1 1'/1 2'/2 4'/2 b3'/2 | 2'/4 -/4 4/2 5/2 7/4",
              nullptr,
              "Reed Electric Piano", "Organ Rotary", "Acoustic Guitar", nullptr, "Electric Bass", -11.5, 0, 0, 0, true },
            { "neo soul", "neo 2", false, 82, 94, 0.62, "Neo-Soul Dust",
              "x..x....x.x.....|x..x......x..x..", "....x.......x...", nullptr, "x.xxx.x.x.xxx.x.", nullptr, nullptr, "..g......g......", nullptr,
              "IVmaj9 | iii7 VI7#9 | ii9 | V13", "x-----..x-..x---|x-----..x-----..|x-----..x-..x---|x-----..x---..>.", 1,
              "4,/3 -/1 4,/2 6,/2 1/3 -/1 4,/1 5,/1 6,/2 | 3,/3 -/1 3,/2 5,/2 6,/3 -/1 6,/2 #1/2 | 2/3 -/1 2/2 4/2 6/3 -/1 2/2 1/2 | 5,/3 -/1 5,/2 7,/2 2/3 -/1 5,/2 #4,/2", false,
              "3'/3 2'/3 1'/2 6/8 | 5/3 7/3 2'/2 3'/4 #1'/4 | 2'/3 1'/3 6/2 4/8 | 3'/3 2'/3 7/2 6/4 5/4",
              nullptr,
              "Reed Electric Piano", "Organ Rotary", "Vibraphone", nullptr, "Electric Bass", -11.5, 0, 0, 0, true },

            // ------------------------------------------------------------------ 90s r&b
            { "90s r&b", "slow jam 1", false, 60, 70, 0.56, "R&B Velvet",
              "x.......x.x.....|x.....x.x.x.....", "....x.......x...", "....x.......x...", "X.xxX.xxX.xxX.xx", nullptr, nullptr, ".......x......x.", nullptr,
              "Imaj9 | vi9 | IVmaj9 | V9sus4 V7#5", "x-------x---x---|x-------..x-----|x-------x---x---|x-----..x-----..", 1,
              "1/6 1/2 -/2 5,/2 6,/2 1/2 | 6,/6 6,/2 -/2 3,/2 5,/2 6,/2 | 4,/6 4,/2 -/2 1/2 6,/2 4,/2 | 5,/6 5,/2 -/2 5,/2 6,/2 7,/2", false,
              "-/8 5/1 7/1 2'/1 3'/1 5'/4 | -/8 3'/2 2'/2 7/4 | -/8 3/1 5/1 6/1 1'/1 3'/4 | -/8 2'/2 4'/2 7/4",
              nullptr,
              "FM Electric Piano", "String Section", "Glockenspiel", nullptr, "Electric Bass", -11.0, 0, 0, 0, true },
            { "90s r&b", "swing beat 1", true, 100, 110, 0.62, "Hive 909",
              "x..x....x.x..x..|x..x....x.x...x.", "....x.......x...", "....x.......x...", "XxxxXxxxXxxxXxxx", "..............x.|................", "..x...x...x...x.", nullptr, nullptr,
              "i7 | i7 | iv7 | V7#9", "..x..x....x.x...|..x..x......x.x.", 0,
              "1/2 -/1 1/1 -/2 1/1 b7,/1 1/2 -/2 5,/1 b7,/1 1/2 | 1/2 -/1 1/1 -/2 1/1 b7,/1 1/2 -/2 b3/1 2/1 1/2 | 4,/2 -/1 4,/1 -/2 4,/1 b3,/1 4,/2 -/2 1/1 b3/1 4/2 | 5,/2 -/1 5,/1 -/2 5,/1 4,/1 5,/2 -/2 5,/1 b7,/1 7,/2", false,
              "-/2 5/2 b7/1 1'/3 -/2 b7/2 5/2 4/2 | -/2 5/2 b7/1 1'/3 -/2 b3'/2 1'/4 | -/2 b6/2 1'/1 b3'/3 -/2 1'/2 b6/2 4/2 | -/2 5/2 b7/1 2'/3 -/2 2'/2 7/4",
              nullptr,
              "FM Electric Piano", "Synth Strings 80s", "Synth Brass", nullptr, "Mothsynth 2: Classic 3-Osc Bass", -9.5, 0, 0, 0, false, 1 },

            // ------------------------------------------------------------------ jazz rap
            { "jazz rap", "jazz 1", false, 84, 96, 0.6, "Boom Bap Crates",
              "x.........x.....|x......x..x.....", "....x.......x...|....x..g....x.g.", nullptr, "....g.......g...", nullptr, nullptr, nullptr, "x...x..xx...x..x",
              "ii9 | V13 | Imaj9 | VI7#9", "x-----x---......|..x---....x-----|x-----x---......|..x---..x---....", 0,
              "2/4 4/4 6/3 6/1 b6/4 | 5,/4 7,/4 2/4 b2/4 | 1/4 3/4 5/3 5/1 b7/4 | 6,/4 #1/4 3/4 b3/4", false,
              "-/2 6/2 1'/2 3'/3 2'/3 1'/4 | 7/3 6/3 5/2 -/2 4/2 3/4 | -/2 3/2 5/2 7/3 6/3 5/4 | #1'/3 1'/3 6/2 -/2 5/2 3/4",
              nullptr,
              "Grand Piano", nullptr, "Tenor Saxophone", nullptr, "Upright Bass", -11.0, -1, 0, 0, true },
            { "jazz rap", "jazz 2", true, 86, 96, 0.6, "Boom Bap Crates - Dusty",
              "x......x..x.....|x.....x...x.....", "....x.......x...|....x.....g.x...", nullptr, "....g.......g...", nullptr, nullptr, nullptr, "x...x..xx...x..x",
              "i9 | bVImaj9 | iim7b5 | V7#9", "x-----..x-..x---|x-----..x-----..|x-----..x-..x---|..x---..x-----..", 1,
              "1/4 b3/4 5/3 5/1 b7/4 | b6,/4 1/4 b3/3 b3/1 b6/4 | 2/4 4/4 b6/3 b6/1 4/4 | 5,/4 7,/4 2/4 b2/4", false,
              "5/6 b7/2 1'/3 b3'/5 | 2'/6 1'/2 b7/3 5/5 | 4/6 b6/2 1'/3 2'/5 | 7/4 2'/4 4'/3 2'/5",
              nullptr,
              "Reed Electric Piano", nullptr, "Trumpet", nullptr, "Upright Bass", -11.0, -1, 0, 0, true },

            // ------------------------------------------------------------------ soul sample
            { "soul sample", "soul 1", false, 86, 96, 0.56, "Boom Bap Crates",
              "x.....x...x.....|x......x.xx.....", "....x.......x...", nullptr, "x.x.x.x.x.x.x.x.", "................|..............x.", nullptr, nullptr, nullptr,
              "Imaj7 | iii7 | IVmaj7 | iv6 V7sus4", "x---x-x-..x-x---", 3,
              "1/4 -/2 1/2 5,/4 1/2 2/2 | 3/4 -/2 3/2 7,/4 2/2 3/2 | 4/4 -/2 4/2 1/4 4/2 4/2 | 4/4 -/2 4/2 5/4 5,/2 7,/2", false,
              "3'/3 3'/1 2'/2 1'/2 -/2 5/2 6/2 1'/2 | 7/3 7/1 6/2 5/2 -/2 5/2 6/2 7/2 | 1'/3 1'/1 6/2 1'/2 -/2 6/2 1'/2 2'/2 | b6/3 b6/1 5/2 4/2 5/4 -/4",
              "-/16 | -/12 5/2 6/2 | -/16 | -/8 5/2 -/2 5/1 6/1 1'/2",
              "Grand Piano", "String Section", "Trumpet", "Tenor Saxophone", "Electric Bass", -9.5, -1, 0, 0, true },
            { "soul sample", "soul 2", true, 88, 98, 0.56, "Boom Bap Crates",
              "x......x..x.....|x.....x...x...x.", "....x.......x...", nullptr, "x.x.x.x.x.x.x.x.", nullptr, nullptr, nullptr, nullptr,
              "i7 | bVImaj7 | iv7 | bVII7sus4 bVII", "x-----x-x---..x-", 3,
              "1/6 1/2 -/2 5,/2 b7,/2 1/2 | b6,/6 b6,/2 -/2 b6,/2 1/2 b3/2 | 4,/6 4,/2 -/2 4,/2 b6,/2 1/2 | b7,/6 b7,/2 -/2 b7,/2 2/2 5,/2", false,
              "5/4 b7/2 1'/2 b3'/6 1'/2 | 1'/4 b7/2 5/2 b3/8 | 4/4 b6/2 1'/2 b3'/6 1'/2 | 2'/6 1'/2 b7/4 2'/4",
              "-/12 1'/2 b3'/2 | -/16 | -/12 1'/2 4'/2 | -/8 b7/2 -/2 b7/2 2'/2",
              "Grand Piano", "String Section", "Flute", "Trumpet", "Electric Bass", -9.5, 0, 0, 0, true },

            // ------------------------------------------------------------------ bay area (mobb)
            { "bay area", "mobb 1", true, 88, 98, 0.52, "Mothwing 808",
              "x..x....x.x.....|x..x....x.x...x.", "....x.......x...", "....x.......x...", "x.x.x.x.x.x.x.x.", "..x...x...x...x.", nullptr, nullptr, nullptr,
              "i7 | i7 | bVImaj7 | bVII", "..x...x.....x...", 0,
              "1/2 -/1 1/1 b7,/2 1/2 -/2 b3/2 4/2 b3/1 1/1 | 1/2 -/1 1/1 b7,/2 1/2 -/2 5,/2 b7,/2 1/2 | b6,/2 -/1 b6,/1 5,/2 b6,/2 -/2 1/2 b3/2 1/1 b6,/1 | b7,/2 -/1 b7,/1 b6,/2 b7,/2 -/2 2/2 4/2 2/1 b7,/1", false,
              "5/8 b7/4 5/4 | 4/8 b3/8 | b3/8 4/4 5/4 | 4/6 2/2 1/8",
              nullptr,
              "FM Electric Piano", "Synth Strings 80s", "Mini Moth: Sine Whistle", nullptr, "Mothsynth 2: Classic 3-Osc Bass", -9.0, 0, 0, 0, true, 1 },
            { "bay area", "mobb 2", true, 94, 104, 0.5, "Mothwing 808",
              "x.....x.x.......|x.....x.x..x....", nullptr, "....x.......x...", "x.x.x.x.x.x.x.x.|x.x.x.x.x.x.x.xx", nullptr, "......x......x..", nullptr, nullptr,
              "i7 | i7 | iv7 | i7", "..x.......x.....", 0,
              "1/3 1/1 -/2 b7,/1 1/1 -/2 b3/1 -/1 4/1 #4/1 5/2 | 1/3 1/1 -/2 b7,/1 1/1 -/4 5,/2 b7,/2 | 4/3 4/1 -/2 b3/1 4/1 -/2 b6/1 -/1 b7/1 7/1 1'/2 | 1/3 1/1 -/2 b7,/1 1/1 -/4 5,/2 b7,/2", false,
              "-/8 5/2 b7/2 1'/4 | -/16 | -/8 1'/2 b7/2 5/4 | -/16",
              nullptr,
              "Organ Percussive", nullptr, "Mini Moth: Sine Whistle", nullptr, "Mothsynth 2: Classic 3-Osc Bass", -9.0, 0, 0, 0, true, 1 },

            // ------------------------------------------------------------------ g-funk
            { "g-funk", "g-funk 1", true, 88, 96, 0.56, "Mothwing 808",
              "x..x....x.x.....|x..x....x.x..x..", "....x.......x...", "....x.......x...", "x.x.x.xxx.x.x.xx", "..............x.", nullptr, nullptr, nullptr,
              "i9 | i9 | iv9 | bVII13", "x-----..x-..x---|..x---..x-----..|x-----..x-..x---|x-----..x-----..", 1,
              "1/6 1/2 -/2 b7,/2 1/2 b3/2 | 1/6 1/2 -/2 5,/2 b7,/2 1/2 | 4,/6 4,/2 -/2 b6,/2 4,/2 1/2 | b7,/6 b7,/2 -/2 b7,/2 2/2 5,/2", false,
              "-/8 5/4 b7/4 | 1'/10 b7/2 5/4 | -/8 b6/4 1'/4 | b7/6 2'/2 1'/2 b7/2 5/4",
              nullptr,
              "FM Electric Piano", "Synth Strings 80s", "Mini Moth: Sine Whistle", nullptr, "Mothsynth 2: Classic 3-Osc Bass", -9.5, 0, 0, 0, true, 1 },
            { "g-funk", "g-funk 2", false, 90, 98, 0.56, "Mothwing 808",
              "x..x....x.x.....|x.x.....x.x..x..", "....x.......x...", "....x.......x...", "x.xxx.x.x.xxx.x.", "......x.........|..............x.", nullptr, nullptr, nullptr,
              "IVmaj9 | iii7 | ii9 | iii7", "x-----..x-..x---|x-----..x-----..", 1,
              "4,/6 4,/2 -/2 4,/2 5,/2 6,/2 | 3,/6 3,/2 -/2 3,/2 5,/2 3,/2 | 2/6 2/2 -/2 2/2 1/2 6,/2 | 3,/6 3,/2 -/2 3,/2 5,/2 #4,/2", false,
              "-/8 3'/4 5'/4 | 2'/10 7/2 5/4 | -/8 1'/4 3'/4 | 2'/6 5/2 7/2 2'/2 3'/4",
              nullptr,
              "Reed Electric Piano", "Synth Strings 80s", "Mini Moth: Sine Whistle", nullptr, "Mothsynth 2: Classic 3-Osc Bass", -9.5, 0, 0, 0, true, 1 },

            // ------------------------------------------------------------------ quiet storm
            { "quiet storm", "storm 1", true, 84, 96, 0.54, "R&B Velvet",
              "x.....x.x.......|x.....x.x.....x.", nullptr, nullptr, "x.xxx.xxx.xxx.xx", nullptr, "..x..x....x..x..", "....x.......x...", nullptr,
              "i9 | iv9 | bVImaj9 | bVII9sus4", "x-----------x---|x-----------..x-", 1,
              "1/4 -/2 1/2 5,/2 -/2 b7,/2 1/2 | 4,/4 -/2 4,/2 1/2 -/2 b3/2 4/2 | b6,/4 -/2 b6,/2 b3/2 -/2 1/2 b6,/2 | b7,/4 -/2 b7,/2 4/2 -/2 2/2 b7,/2", false,
              "5/6 b7/2 1'/8 | b6/6 5/2 4/8 | b3/6 4/2 5/8 | 4/6 2/2 4/4 5/4",
              nullptr,
              "FM Electric Piano", "String Section", "Tenor Saxophone", nullptr, "Electric Bass", -12.0, -1, 0, 0, true },
        };
        return all;
    }
}
