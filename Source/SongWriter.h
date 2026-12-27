#pragma once
// Squelchmoth - the Song Writer (2.70.4).
//
// The four pain rap ballads in SongbookSongs.h are pieces written by hand: asking for the style PLAYS one. That is a
// library, not a writer. This file writes a NEW piece for every seed, by the method those pieces were written with
// (the method, not their notes): a harmonic plan, the right hand voiced chord by chord for the smoothest hand
// movement, each chord struck and left to die away, a pickup into the next bar out of the chord just played, an
// eight-bar tune made of one motif - asked, answered, repeated on the next chord, lifted to a peak in bars five to
// seven and brought home - with rests in it, a second instrument answering only in the gaps, an 808 on the kicks
// holding the roots, drums from the style's own kick grammar.
//
// What comes out is a Song in the Songbook's notation, so everything downstream (arranging, the band, the balance,
// the finish) is the same as for a written piece. Nothing here is taken from a record or from the hand-written pieces.

namespace Songbook
{
    struct Written { std::deque<std::string> text; Song song {}; juce::String summary; int plan = 0; juce::uint32 seed = 0;
                     int tuneTop = 0; double tuneMean = 0.0, tuneOpening = 0.0; };      // 2.70.5: where the tune lies on the keyboard (MIDI notes): its top note, its middle, the middle of its first four bars

    namespace writer
    {
        struct Rng
        {
            juce::Random r; explicit Rng (juce::int64 s) : r (s) {}
            int upTo (int n) { return n <= 1 ? 0 : r.nextInt (n); }
            bool chance (double p) { return r.nextDouble() < p; }
        };

        /** Semitones from the tonic as a written scale step ("b3", "5,", "2'"). */
        inline juce::String step (int semis)
        {
            static const char* const names[] = { "1", "b2", "2", "b3", "3", "4", "b5", "5", "b6", "6", "b7", "7" };
            int oct = 0; while (semis < 0) { semis += 12; --oct; } while (semis > 11) { semis -= 12; ++oct; }
            juce::String s (names[semis]); for (int i = 0; i < oct; ++i) s << "'"; for (int i = 0; i > oct; --i) s << ","; return s;
        }

        struct Cell { int len; bool rest; };

        /** The right hand for a chord: three notes, the root left to the left hand when the chord has four or more,
            placed for the least movement from the chord before (the first chord with its colour note on top). */
        inline std::vector<int> voice (const detail::Chd& c, const std::vector<int>& prev)
        {
            std::vector<int> pcs;
            for (int iv : c.iv) { if (iv % 12 == 0 && c.iv.size() >= 4) continue; pcs.push_back ((c.root + iv) % 12); }
            while (pcs.size() > 3) { bool dropped = false; for (size_t i = 0; i < pcs.size(); ++i) if (pcs[i] == (c.root + 7) % 12) { pcs.erase (pcs.begin() + (long) i); dropped = true; break; } if (! dropped) pcs.erase (pcs.begin()); }
            std::vector<int> best; double bestScore = 1e9;
            std::vector<std::vector<int>> spots (pcs.size());
            for (size_t i = 0; i < pcs.size(); ++i) for (int p = pcs[i] - 12; p <= 15; p += 12) if (p >= -1) spots[i].push_back (p);
            std::vector<size_t> at (pcs.size(), 0);
            for (;;)
            {
                std::vector<int> v; for (size_t i = 0; i < pcs.size(); ++i) v.push_back (spots[i][at[i]]);
                std::sort (v.begin(), v.end());
                bool fine = v.back() - v.front() <= 12; for (size_t i = 0; i + 1 < v.size(); ++i) if (v[i] == v[i + 1]) fine = false;
                if (fine)
                {
                    double score = 0.0;
                    if (prev.size() == v.size()) for (size_t i = 0; i < v.size(); ++i) score += std::abs (v[i] - prev[i]); else score += std::abs (v.back() - 12) * 1.5;
                    for (size_t i = 0; i + 1 < v.size(); ++i) { const int gap = v[i + 1] - v[i]; if (gap == 1) score += 6.0; else if (gap == 2 && i == 0) score += 1.5; }
                    score += 0.4 * std::abs ((v.front() + v.back()) * 0.5 - 7.0);
                    if (score < bestScore) { bestScore = score; best = v; }
                }
                size_t k = 0; while (k < at.size() && ++at[k] >= spots[k].size()) { at[k] = 0; ++k; }
                if (k >= at.size()) break;
            }
            if (best.empty()) for (int pc : pcs) best.push_back (pc);
            return best;
        }

        /** The scale a tune moves on under a chord: natural minor, the leading note raised over a major chord on the fifth. */
        inline std::vector<int> scaleUnder (const detail::Chd& c)
        {
            std::vector<int> out; const bool dominant = c.root == 7 && ! c.minor;
            for (int oct = -24; oct <= 24; oct += 12) for (int s : { 0, 2, 3, 5, 7, 8, dominant ? 11 : 10 }) out.push_back (oct + s);
            return out;
        }
        inline bool chordTone (const detail::Chd& c, int semis) { const int pc = ((semis % 12) + 12) % 12; for (int iv : c.iv) if ((c.root + iv) % 12 == pc) return true; return false; }
        inline int indexNear (const std::vector<int>& scale, int semis) { int best = 0; for (int i = 1; i < (int) scale.size(); ++i) if (std::abs (scale[(size_t) i] - semis) < std::abs (scale[(size_t) best] - semis)) best = i; return best; }
        /** The chord note nearest a height, inside the tune's compass. */
        inline int toneNear (const detail::Chd& c, int want, int lo, int hi)
        {
            int best = want; double bestD = 1e9;
            for (int p = lo; p <= hi; ++p) if (chordTone (c, p)) { const double d = std::abs (p - want) + (p == want ? 0.0 : 0.01 * (p > want ? 1 : 2)); if (d < bestD) { bestD = d; best = p; } }
            return best;
        }
    }

    /** A new pain rap ballad for this seed, or nothing when the style has no writer yet. Kept for the life of the app. */
    inline const Written* compose (const juce::String& style, juce::uint32 seed)
    {
        using namespace writer; using detail::Chd;
        if (! style.equalsIgnoreCase ("pain rap")) return nullptr;
        static std::deque<Written> made;
        for (auto& w : made) if (w.seed == seed && w.song.manner > 0) return &w;

        static const char* const plans[][8] = {
            { "iadd9", "bVImaj7", "iv7", "V7sus4 V7", "i7", "bVImaj7", "iv7", "V7" },
            { "bVImaj7", "bVIIadd9", "i7", "iadd9", "bVImaj7", "bVIIadd9", "v7", "isus2 i" },
            { "isus2", "i", "iv7", "bVII", "bVImaj7", "bVImaj7", "V7sus4", "V7" },
            { "i7", "bIIImaj7", "bVImaj7", "V7sus4 V7", "i7", "bIIImaj7", "iv7", "bVII" },
            { "i7", "v7", "bVImaj7", "bVIIadd9", "i7", "v7", "iv7", "V7sus4 V7" },
            { "iadd9", "bVIIadd9", "bVImaj7", "V7", "iadd9", "bVIIadd9", "iv7", "V7sus4 V7" },
            { "iv7", "bVIIadd9", "bIIImaj7", "bVImaj7", "iv7", "V7sus4 V7", "i7", "iadd9" },
            { "i7", "iv7", "bVIIadd9", "bIIImaj7", "bVImaj7", "iv7", "V7sus4", "V7" } };
        static const char* const kicks[][4] = {
            { "x.........x.....", "x.......x.x.....", "x.........x.....", "x.....x...x...x." },
            { "x..x..x.........", "x..x..x...x.....", "x..x..x.........", "x..x..x.....x.x." },
            { "x.........x.....", "x.....x...x.....", "x.........x.....", "x.....x...x..x.." },
            { "x.....x...x.....", "x..x......x.....", "x.....x...x.....", "x..x......x..x.." },
            { "x.......x.x.....", "x.....x.....x...", "x.......x.x.....", "x..x..x...x...x." },
            { "x......x..x.....", "x.........x..x..", "x......x..x.....", "x...x.....x.x..." } };
        static const std::vector<std::vector<Cell>> ask { { { 4, true }, { 2, false }, { 2, false }, { 4, false }, { 2, false }, { 2, false } },
                                                         { { 4, true }, { 2, false }, { 2, false }, { 3, false }, { 3, false }, { 2, false } },
                                                         { { 4, true }, { 2, false }, { 2, false }, { 4, false }, { 4, false } },
                                                         { { 2, true }, { 4, false }, { 2, false }, { 4, false }, { 4, false } },
                                                         { { 4, true }, { 2, false }, { 2, false }, { 2, false }, { 6, false } } };
        static const std::vector<std::vector<Cell>> reply { { { 6, false }, { 2, false }, { 4, false }, { 4, false } }, { { 6, false }, { 2, false }, { 8, false } },
                                                           { { 4, false }, { 2, false }, { 2, false }, { 8, true } }, { { 6, false }, { 2, false }, { 6, false }, { 2, false } },
                                                           { { 4, false }, { 4, false }, { 8, true } } };
        static const std::vector<std::vector<Cell>> crest { { { 4, false }, { 2, false }, { 2, false }, { 4, false }, { 2, false }, { 2, false } },
                                                           { { 6, false }, { 2, false }, { 4, false }, { 2, false }, { 2, false } }, { { 6, false }, { 2, false }, { 4, false }, { 4, false } } };
        static const std::vector<std::vector<Cell>> home { { { 4, false }, { 4, false }, { 8, false } }, { { 10, false }, { 6, true } }, { { 6, false }, { 2, false }, { 8, false } } };

        for (int attempt = 0; attempt < 60; ++attempt)      // the last twelve tries take any sound piece, so a seed never comes back empty
        {
            Rng rng ((juce::int64) seed * 7919 + attempt * 104729 + 13);
            const int planNo = (int) ((seed - 1 + (juce::uint32) attempt / 8u) % 8u), kickNo = rng.upTo (6);
            // ---- the harmony, two chords a bar, and the hand
            std::vector<Chd> half; juce::StringArray chordBars;
            for (int b = 0; b < 8; ++b)
            {
                juce::StringArray syms; syms.addTokens (juce::String (plans[planNo][b]), " ", ""); syms.removeEmptyStrings(); chordBars.add (plans[planNo][b]);
                for (int k = 0; k < 2; ++k) half.push_back (detail::parseChord (syms[juce::jmin (k, syms.size() - 1)]));
            }
            auto twoChords = [&] (int b) { return juce::String (plans[planNo][b]).containsChar (' '); };
            std::vector<std::vector<int>> hand (16); std::vector<int> prev;
            for (int pass = 0; pass < 2; ++pass)      // twice round, so the first bar is voiced as it will be met coming out of the eighth
                for (int s = 0; s < 16; ++s) { if (s % 2 == 1 && ! twoChords (s / 2)) { hand[(size_t) s] = hand[(size_t) s - 1]; continue; } hand[(size_t) s] = voice (half[(size_t) s], pass == 0 && s == 0 ? std::vector<int>() : prev); prev = hand[(size_t) s]; }
            juce::StringArray handBars, compBars, pickBars;
            for (int b = 0; b < 8; ++b)
            {
                auto text = [&] (const std::vector<int>& v) { juce::StringArray t; for (int n : v) t.add (step (n)); return t.joinIntoString (" "); };
                handBars.add (twoChords (b) ? text (hand[(size_t) b * 2]) + " ; " + text (hand[(size_t) b * 2 + 1]) : text (hand[(size_t) b * 2]));
                compBars.add (twoChords (b) ? "X-------x-------" : (b == 7 || (b == 3 && rng.chance (0.3))) ? "X-----------...." : "X--------.......");
                // the pickup: two or three notes of the chord just struck, on the last beats, into the next bar
                const auto& cur = hand[(size_t) b * 2 + 1];
                if (b == 7 && half[15].root == 7 && ! half[15].minor && rng.chance (0.65)) pickBars.add ("-/8 5,/2 7,/2 2/2 4/2");      // the dominant climbing into the turn
                else if (twoChords (b) || cur.size() < 3 || rng.chance (0.22)) pickBars.add ("-/16");
                else
                {
                    const int n = rng.chance (0.4) ? 3 : 2, shape = rng.upTo (3); std::vector<int> p;
                    if (shape == 0) p = n == 2 ? std::vector<int> { cur[0], cur[1] } : std::vector<int> { cur[0], cur[1], cur[2] };
                    else if (shape == 1) p = n == 2 ? std::vector<int> { cur[2], cur[1] } : std::vector<int> { cur[2], cur[1], cur[0] };
                    else p = n == 2 ? std::vector<int> { cur[1], cur[0] } : std::vector<int> { cur[1], cur[2], cur[1] };
                    juce::String s = n == 2 ? "-/12" : "-/10"; for (int q : p) s << " " << step (q) << "/2"; pickBars.add (s);
                }
            }

            // ---- the tune: one motif, asked and answered
            const int lo = -5, hi = 8; const auto& askCell = ask[(size_t) rng.upTo ((int) ask.size())];
            const auto& replyA = reply[(size_t) rng.upTo ((int) reply.size())]; const auto& replyB = reply[(size_t) (2 + 2 * rng.upTo (2))];      // the second answer leaves a rest
            const auto& peak = crest[(size_t) rng.upTo ((int) crest.size())]; const auto& last = home[(size_t) rng.upTo ((int) home.size())];
            const bool repeated = rng.chance (0.25), fromBelow = rng.chance (0.7);
            static const int heights[] = { 2, -2, 3, 0, 3, 8, 3, 0 };
            std::vector<int> motif;            // bar one, as scale steps away from its goal note
            struct Tone { int semis, len; bool rest; };
            std::vector<std::vector<Tone>> bars (8); int lastPitch = 0;
            for (int b = 0; b < 8; ++b)
            {
                const auto& cells = b == 7 ? last : b == 5 ? peak : (b == 0 || b == 2 || b == 4) ? askCell : b == 3 ? replyB : b == 6 ? (rng.chance (0.5) ? replyA : askCell) : replyA;
                const bool asks = &cells == &askCell; const Chd& c1 = half[(size_t) b * 2]; const Chd& c2 = half[(size_t) b * 2 + 1];
                const int top = b == 5 ? hi + 2 : hi;
                int want = heights[b] + rng.upTo (3) - 1; if (b == 7) want = c2.root == 7 ? -5 : 0;
                int goalAt = -1, pos = 0, longest = 0; std::vector<int> starts;
                for (size_t i = 0; i < cells.size(); ++i) { starts.push_back (pos); if (! cells[i].rest && cells[i].len > longest) { longest = cells[i].len; goalAt = (int) i; } pos += cells[i].len; }
                if (b == 7) for (size_t i = 0; i < cells.size(); ++i) if (! cells[i].rest) goalAt = (int) i;      // the piece comes home on its last note
                const Chd& goalChord = starts[(size_t) goalAt] >= 8 ? c2 : c1;
                const int goal = toneNear (goalChord, want, lo, top);
                const auto scale = scaleUnder (goalChord); const int gi = indexNear (scale, goal);
                std::vector<int> offs (cells.size(), 0);
                if (asks && b > 0 && ! motif.empty() && motif.size() == cells.size()) offs = motif;
                else
                {
                    const int dir = asks ? (fromBelow ? -1 : 1) : 1;      // an asking bar climbs to its goal; an answer starts high and comes down
                    int before = 0; for (int i = goalAt - 1; i >= 0; --i) { if (cells[(size_t) i].rest) continue; ++before; offs[(size_t) i] = asks && repeated ? dir * 2 : dir * before + (before == 2 && rng.chance (0.3) ? dir : 0); }
                    int after = 0; const int fall = b == 5 ? -1 : (rng.chance (0.75) ? -1 : 1);
                    for (int i = goalAt + 1; i < (int) cells.size(); ++i) { if (cells[(size_t) i].rest) continue; ++after; offs[(size_t) i] = fall * after; if (after == 3 && rng.chance (0.5)) offs[(size_t) i] = fall; }
                    if (asks && b == 0) motif = offs;
                }
                if (asks && b == 4) for (int i = (int) cells.size() - 1; i > goalAt; --i) if (! cells[(size_t) i].rest) { offs[(size_t) i] = 1; break; }      // the third asking lifts at its end, a step over its goal, toward the peak (never a leap: a jump of a tritone was the first fault found in its drafts)
                for (size_t i = 0; i < cells.size(); ++i)
                {
                    if (cells[i].rest) { bars[(size_t) b].push_back ({ 0, cells[i].len, true }); continue; }
                    const Chd& under = starts[i] >= 8 ? c2 : c1; const auto sc = scaleUnder (under);
                    int p = sc[(size_t) juce::jlimit (0, (int) sc.size() - 1, indexNear (sc, scale[(size_t) juce::jlimit (0, (int) scale.size() - 1, gi + offs[i])]))];
                    if ((int) i == goalAt) p = goal;
                    else if (cells[i].len >= 4 && ! chordTone (under, p)) p = toneNear (under, p, lo, top);      // a note that is leaned on belongs to the chord
                    for (int guard = 0; p > top && guard < 12; ++guard) p = sc[(size_t) juce::jmax (0, indexNear (sc, p) - 1)];      // out of compass: the nearest scale note inside it, not an octave leap
                    for (int guard = 0; p < lo && guard < 12; ++guard) p = sc[(size_t) juce::jmin ((int) sc.size() - 1, indexNear (sc, p) + 1)];
                    bars[(size_t) b].push_back ({ p, cells[i].len, false }); lastPitch = p;
                }
            }
            juce::ignoreUnused (lastPitch);
            // what the tune must be to pass: rests in it, a real compass, its peak late, no hammering on one note
            int rests = 0, low = 100, high = -100, peakBar = 0, run = 1, worstRun = 1, before = 1000, widest = 0;
            for (int b = 0; b < 8; ++b) for (auto& t : bars[(size_t) b])
            {
                if (t.rest) { rests += t.len; continue; }
                low = juce::jmin (low, t.semis); if (t.semis > high) { high = t.semis; peakBar = b; }
                run = t.semis == before ? run + 1 : 1; worstRun = juce::jmax (worstRun, run); if (before < 500) widest = juce::jmax (widest, std::abs (t.semis - before)); before = t.semis;
            }
            if (attempt < 48 && (rests < 12 || rests > 58 || high - low < 9 || high - low > 17 || peakBar < 4 || peakBar > 6 || worstRun > (repeated ? 4 : 3) || widest > 7)) continue;      // (no leap wider than a fifth: four of the first twelve drafts had one)
            // 2.70.5 where the tune lies: its middle over the whole eight bars and over the first four (what the intro plays), by length
            double lieSum = 0.0, lieSum4 = 0.0; int lieLen = 0, lieLen4 = 0;
            for (int b = 0; b < 8; ++b) for (auto& t : bars[(size_t) b]) if (! t.rest) { lieSum += (double) t.semis * t.len; lieLen += t.len; if (b < 4) { lieSum4 += (double) t.semis * t.len; lieLen4 += t.len; } }
            const double lieMean = lieLen > 0 ? lieSum / lieLen : 0.0, lieOpening = lieLen4 > 0 ? lieSum4 / lieLen4 : lieMean;
            juce::StringArray tuneBars, answerBars; int answers = 0;
            for (int b = 0; b < 8; ++b)
            {
                juce::StringArray t; int tail = 0, held = 0, lastSounding = 0;
                for (auto& n : bars[(size_t) b]) { t.add ((n.rest ? juce::String ("-") : step (n.semis)) + "/" + juce::String (n.len)); if (n.rest) tail += n.len; else { tail = 0; held = n.len; lastSounding = n.semis; } }
                tuneBars.add (t.joinIntoString (" "));
                // the answer: only where the tune has stopped or is holding, above it, two or three notes of the chord
                juce::String ans = "-/16";
                if (answers < 4 && b % 2 == 1 && (tail >= 6 || held >= 6))
                {
                    const Chd& c = half[(size_t) b * 2 + 1]; std::vector<int> up;
                    for (int p = lastSounding + 3; p <= juce::jmin (12, lastSounding + 10); ++p) if (chordTone (c, p)) up.push_back (p);
                    if (up.size() >= 2)
                    {
                        const bool three = up.size() >= 3 && tail >= 8 && rng.chance (0.6), down = rng.chance (0.5);
                        std::vector<int> p (up.begin(), up.begin() + (three ? 3 : 2)); if (down) std::reverse (p.begin(), p.end());
                        ans = three ? "-/10" : "-/12"; for (int q : p) ans << " " << step (q) << "/2"; ++answers;
                    }
                }
                answerBars.add (ans);
            }
            if (attempt < 48 && answers < 2) continue;

            // ---- the 808: on the kicks, each note held to the next, the root of the chord under it
            juce::StringArray subBars;
            for (int b = 0; b < 8; ++b)
            {
                const juce::String row (kicks[kickNo][b % 4]); std::vector<int> hits; for (int i = 0; i < 16; ++i) if (i == 0 || row[i] == 'x' || row[i] == 'X') hits.push_back (i);
                juce::StringArray t;
                for (size_t h = 0; h < hits.size(); ++h)
                {
                    const int from = hits[h], to = h + 1 < hits.size() ? hits[h + 1] : 16; int r = half[(size_t) b * 2 + (from >= 8 ? 1 : 0)].root; if (r > 5) r -= 12;
                    const bool glide = b == 7 && h + 1 == hits.size() && h > 0 && to - from >= 3 && rng.chance (0.5);
                    t.add ((glide ? "~" + step (r + 12) : step (r)) + "/" + juce::String (to - from));
                }
                subBars.add (t.joinIntoString (" "));
            }
            // ---- the drums
            static const char* const hatAny[] = { "X.x.X.x.X.xgX.x.", "X.x.X.x.X.x.Xrx.", "X.x.X.xrX.x.X.x.", "X.x.Xrx.X.x.X.x.", "X.x.X.x.Xrx.X.x." };
            static const char* const hatEnd[] = { "X.x.X.xrX.x.X.r.", "X.x.X.x.X.x.t.x.", "X.x.X.x.Xrx.X.xr", "X.x.Xrx.X.x.X.t." };
            static const char* const snareEnd[] = { "....x.......x...", "....x.......x..x", "....x.......x.x." };
            static const char* const opens[] = { "..............x.|................|..............x.|................", "..........x.....|................|..........x.....|................", "......x.........|................|......x.........|................", "" };
            const juce::String kick = juce::String (kicks[kickNo][0]) + "|" + kicks[kickNo][1] + "|" + kicks[kickNo][2] + "|" + kicks[kickNo][3];
            const juce::String snare = juce::String ("....x.......x...|....x.......x...|....x.......x...|") + snareEnd[rng.upTo (3)];
            const juce::String hat = juce::String ("X.x.X.x.X.x.X.x.|") + hatAny[rng.upTo (5)] + "|X.x.X.x.X.x.X.x.|" + hatEnd[rng.upTo (4)];
            const juce::String open (opens[rng.upTo (4)]);

            made.emplace_back(); auto& w = made.back();
            auto keep = [&w] (const juce::String& s) -> const char* { if (s.isEmpty()) return nullptr; w.text.push_back (s.toStdString()); return w.text.back().c_str(); };
            Song g {};
            g.style = "pain rap"; g.name = keep ("written " + juce::String ((int) seed)); g.minor = true; g.bpmLo = 84; g.bpmHi = 96; g.swing = 0.5; g.kit = "Chrome Trap";
            g.kick = keep (kick); g.snare = keep (snare); g.clap = "....x.......x..."; g.hat = keep (hat); g.open = keep (open); g.perc = nullptr; g.rim = nullptr; g.ride = nullptr;
            g.chords = keep (chordBars.joinIntoString (" | ")); g.comp = keep (compBars.joinIntoString ("|")); g.compStyle = 4;
            g.bass = keep (subBars.joinIntoString (" | ")); g.bass808 = true; g.melody = keep (tuneBars.joinIntoString (" | ")); g.counter = keep (answerBars.joinIntoString (" | "));
            g.chordSound = "Grand Piano"; g.padSound = "Ooh Choir Hum"; g.melodySound = "Grand Piano"; g.counterSound = "Music Box Celesta"; g.bassSound = "Classic 808";
            g.lufs = -9.5; g.keyRoot = 6 + (int) ((seed * 3u + (juce::uint32) attempt) % 4u);      // F# to A: in Bb and B the tune sat a third over the approved one and the music came out 5 dB brighter above 2 kHz
            // 2.70.5 the key follows the tune, not the other way round. The owner gave the first composed piece (G minor: top note
            // D6, middle 80.9, first four bars 78.9) a five and called the piano of the second (A minor: top E6, 81.3, 80.3) too
            // bright; the piece he first approved lies lower still (C6, 78.0, 77.7). A piano tune is as bright as it is high, so a
            // tune that would lie above the passed one is put in a lower key, a semitone at a time, down to E.
            while (g.keyRoot > 4 && (72 + g.keyRoot + high > 86 || 72.0 + g.keyRoot + lieMean > 81.0 || 72.0 + g.keyRoot + lieOpening > 79.0)) --g.keyRoot;
            g.hand = keep (handBars.joinIntoString (" | ")); g.pickup = keep (pickBars.joinIntoString (" | ")); g.manner = 1;
            if (check (g).isNotEmpty()) { made.pop_back(); continue; }
            w.song = g; w.plan = planNo + 1; w.seed = seed;
            w.tuneTop = 72 + g.keyRoot + high; w.tuneMean = 72.0 + g.keyRoot + lieMean; w.tuneOpening = 72.0 + g.keyRoot + lieOpening;
            w.summary = "harmonic plan " + juce::String (planNo + 1) + ": " + g.chords + "\n  hand: " + g.hand + "\n  pickups: " + g.pickup + "\n  tune: " + g.melody + "\n  answer: " + g.counter
                      + "\n  808: " + g.bass + "\n  kick: " + g.kick;
            return &w;
        }
        return nullptr;
    }
}
