// Squelchmoth 2.68 - the Ear: Squelchmoth listening to its own work.
//
// A built beat used to be balanced by one number per part (average level) and never heard again. The owner's
// listening rounds showed what that misses: "the piano is over bearing", "way too cluttered", "the volume and balance
// of it is off" - all of it measurable, none of it measured. The Ear renders every part alone and the whole mix,
// measures each the way a listener takes it in (loudness as the ear weights it, how much of the time it sounds, where
// its energy sits), compares that with the beats that passed the owner's ear at 5 out of 5 (trap in 2.66, drill in
// 2.67), says in plain words what is wrong, and gives the fader move that puts it right.
//
// What it hears: level, balance between parts, tone, parts sitting on top of each other, too many parts at once,
// headroom. What it does not: whether a tune is good, or whether a beat sounds like a hit. Those stay with a person.
#pragma once
#include "SqLoudness.h"
#include "SqHearing.h"

namespace SqEar
{
    /** What the ear takes from one sound. */
    struct Heard
    {
        juce::String name, role;
        double loud = -200.0;      // loudness as the ear weights it (K-weighted, gated: the BS.1770 measure), LUFS
        double on = 0.0;           // share of the time it is sounding, 0-1
        double peakDb = -200.0;
        double faderDb = 0.0;
        SqHear::BarkSpectrum spec;
        bool silent() const { return loud < -90.0; }
        /** Share of its own energy under 200 Hz, 200-510, 510-3150 and above, in dB against the whole. */
        double region (int which) const
        {
            static const int first[] = { 0, 2, 5, 16 }, last[] = { 1, 4, 15, 23 };
            return spec.regionDb (first[which], last[which]) - spec.regionDb (0, 23);
        }
    };

    inline Heard hear (const juce::AudioBuffer<float>& b, double fs)
    {
        Heard h; const int n = b.getNumSamples(), chans = juce::jmin (2, b.getNumChannels());
        if (n <= 0 || chans <= 0 || fs <= 0) return h;
        h.peakDb = juce::Decibels::gainToDecibels ((double) b.getMagnitude (0, n), -200.0);
        SqLoudness::Biquad shelf, hp; SqLoudness::kWeighting (fs, shelf, hp);
        const int block = juce::jmax (1, (int) (0.4 * fs)), hop = juce::jmax (1, block / 4);
        std::vector<std::vector<double>> sq ((size_t) chans);
        for (int c = 0; c < chans; ++c)
        {
            auto& out = sq[(size_t) c]; out.resize ((size_t) n);
            const float* x = b.getReadPointer (c);
            double a1 = 0, a2 = 0, c1 = 0, c2 = 0, y1 = 0, y2 = 0, z1 = 0, z2 = 0;
            for (int i = 0; i < n; ++i)
            {
                const double in = x[i];
                const double y = shelf.b0 * in + shelf.b1 * a1 + shelf.b2 * a2 - shelf.a1 * y1 - shelf.a2 * y2; a2 = a1; a1 = in; y2 = y1; y1 = y;
                const double z = hp.b0 * y + hp.b1 * c1 + hp.b2 * c2 - hp.a1 * z1 - hp.a2 * z2; c2 = c1; c1 = y; z2 = z1; z1 = z;
                out[(size_t) i] = z * z;
            }
        }
        std::vector<double> energy;
        for (int s = 0; s + block <= n; s += hop)
        {
            double e = 0;
            for (int c = 0; c < chans; ++c) { double sum = 0; const auto& v = sq[(size_t) c]; for (int i = s; i < s + block; ++i) sum += v[(size_t) i]; e += sum / block; }
            if (chans == 1) e *= 2.0;      // a mono file plays from both speakers
            energy.push_back (e);
        }
        if (energy.empty()) return h;
        double sum = 0; int count = 0;
        for (double e : energy) if (SqLoudness::toLufs (e) > -70.0) { sum += e; ++count; }
        if (count == 0) return h;
        const double gate = SqLoudness::toLufs (sum / count) - 10.0;
        double sum2 = 0; int count2 = 0;
        for (double e : energy) if (SqLoudness::toLufs (e) > -70.0 && SqLoudness::toLufs (e) > gate) { sum2 += e; ++count2; }
        if (count2 == 0) return h;
        h.loud = SqLoudness::toLufs (sum2 / count2);
        h.on = (double) count2 / (double) energy.size();
        h.spec = SqHear::barkSpectrum (b.getReadPointer (0), chans > 1 ? b.getReadPointer (1) : nullptr, n, fs);
        return h;
    }

    /** A role from a track's name, for sessions the beat builder did not write. */
    inline juce::String roleFromName (const juce::String& name)
    {
        const auto n = name.toLowerCase();
        auto any = [&n] (std::initializer_list<const char*> words) { for (auto* w : words) if (n.contains (w)) return true; return false; };
        if (any ({ "drum", "kit", "kick", "snare", "hat", "perc", "clap", "beat" })) return "drums";
        if (any ({ "808", "sub", "bass" })) return "bass";
        if (any ({ "chord", "keys", "piano", "rhodes", "organ", "guitar" })) return "chords";
        if (any ({ "answer" })) return "answer";
        if (any ({ "pad", "string", "choir", "atmos" })) return "pad";
        if (any ({ "melody", "lead", "bell", "pluck", "flute", "vocal", "vox" })) return "melody";
        return "other";
    }

    /** Where a part sits against the drums in the beats that passed, in loudness units under them.
        Measured on the trap and drill beats the owner scored 5: the 808 5.2 to 5.8 under the drums; a chord bed that
        never stops 9.0 to 11.2 under; a tune that never stops 7.1 to 9.7 under; a part that plays most of the time
        but breathes (the drill piano, on 76 %) 1.0 under; stabs that sound a tenth of the time 3.8 to 5.2 ABOVE.
        Round four of R&B had its electric piano level with the drums and sounding all the time: "over bearing". */
    struct Place { double under = 0.0, tolerance = 2.0; };
    inline Place placeFor (const juce::String& role, double on, const juce::String& style)
    {
        const bool soft = style.containsIgnoreCase ("r&b") || style.containsIgnoreCase ("rnb") || style.containsIgnoreCase ("soul") || style.containsIgnoreCase ("lo-fi") || style.containsIgnoreCase ("lofi");
        if (role == "drums") return { 0.0, 0.0 };
        if (role == "sub" || role == "bass" || role == "808") return { 5.5, 1.5 };
        // 2.70.3 the answer of a written piece (a music box in the gaps of the tune): it plays a tenth of the time, so it was
        // taken for stabs and stood 3 dB over the drums; put under the tune by hand, the beat passed the owner's ear
        // (2.70.4: 14, not 10. On a composed piece 10 left the music 2.8 dB brighter above 2 kHz than the reference beats and 5 dB
        // brighter than the piece that passed; with the answer 4 dB lower it measured within a decibel of the references)
        if (role == "answer") return { 14.0, 3.0 };
        if (on < 0.2) return { -3.0, 3.5 };                                   // stabs and hits: loud while they sound, silent the rest
        if (role == "chords") return { on > 0.6 ? (soft ? 9.0 : 10.0) : 5.0, 2.0 };
        if (role == "pad") return { 13.0, 2.5 };
        if (role == "melody") return { on > 0.85 ? 8.0 : 5.0, 2.5 };
        return { on > 0.85 ? 9.0 : 5.0, 3.0 };
    }

    struct Finding { juce::String text; int part = -1; double moveDb = 0.0; };
    struct Verdict
    {
        std::vector<Finding> findings;
        juce::StringArray heard;       // one line a part: what was measured
        bool clean() const { return findings.empty(); }
    };

    /** The mix as a whole in the beats that passed: share of the energy under 200 Hz, 200-510, 510-3150 and above
        (dB against the whole; the mean of three trap and two drill mixes that scored 5 - the low middle ran from -7.7 to -11.5). */
    inline const double* passedTone()     { static const double t[] = { -1.5, -9.5, -9.1, -13.1 }; return t; }

    inline Verdict judge (const std::vector<Heard>& parts, const Heard* mix, const juce::String& style)
    {
        Verdict v;
        int drums = -1; for (int i = 0; i < (int) parts.size(); ++i) if (parts[(size_t) i].role == "drums" && ! parts[(size_t) i].silent()) { if (drums < 0 || parts[(size_t) i].loud > parts[(size_t) drums].loud) drums = i; }
        const double ref = drums >= 0 ? parts[(size_t) drums].loud : -200.0;
        int always = 0; juce::StringArray alwaysNames;
        for (int i = 0; i < (int) parts.size(); ++i)
        {
            const auto& p = parts[(size_t) i];
            if (p.silent()) { v.heard.add (p.name + ": silent here"); continue; }
            juce::String line = p.name + ": " + juce::String (p.loud, 1) + " LUFS, sounding " + juce::String (juce::roundToInt (p.on * 100.0)) + " % of the time";
            if (drums >= 0 && i != drums && p.role != "drums")
            {
                const auto place = placeFor (p.role, p.on, style);
                const double under = ref - p.loud, off = under - place.under;      // + = quieter than its place
                line << ", " << juce::String (std::abs (under), 1) << (under >= 0 ? " under" : " above") << " the drums (its place: " << juce::String (std::abs (place.under), 1) << (place.under >= 0 ? " under" : " above") << ")";
                if (std::abs (off) > place.tolerance)
                {
                    Finding f; f.part = i; f.moveDb = off;
                    f.text = p.name + (off < 0 ? " is too loud: " : " is too quiet: ") + juce::String (std::abs (off), 1) + " dB " + (off < 0 ? "over" : "under") + " where "
                           + (p.on < 0.2 ? "stabs" : p.role == "chords" ? "a chord part" : p.role == "pad" ? "a pad" : p.role == "melody" ? "a tune" : (p.role == "bass" || p.role == "sub" || p.role == "808") ? "the bass" : "a part like it")
                           + " sits against the drums in the beats that passed";
                    v.findings.push_back (f);
                }
                if (p.on > 0.6 && p.role != "bass" && p.role != "sub" && p.role != "808") { ++always; alwaysNames.add (p.name); }
            }
            v.heard.add (line);
        }
        if (drums < 0 && ! parts.empty()) v.findings.push_back ({ "No drums found to balance against: levels are reported, not judged", -1, 0.0 });
        if (always > 3) v.findings.push_back ({ juce::String (always) + " parts besides the drums and bass sound nearly all the time (" + alwaysNames.joinIntoString (", ") + "): cluttered. The beats that passed keep two or three going and let the rest come and go", -1, 0.0 });
        // parts on top of each other
        for (int i = 0; i < (int) parts.size(); ++i)
            for (int j = i + 1; j < (int) parts.size(); ++j)
            {
                const auto& a = parts[(size_t) i]; const auto& b = parts[(size_t) j];
                if (a.silent() || b.silent() || a.role == "drums" || b.role == "drums" || a.on < 0.5 || b.on < 0.5) continue;
                const auto o = SqHear::findOverlap (a.spec, b.spec);
                if (! o.found || std::abs (o.levelA - o.levelB) > 4.0 || std::abs (a.loud - b.loud) > 6.0) continue;
                v.findings.push_back ({ a.name + " and " + b.name + " sit on top of each other around " + juce::String (juce::roundToInt (o.centreHz)) + " Hz at nearly the same level: neither is clear. Move one an octave, thin it there with an EQ (unmask does it), or let them take turns", -1, 0.0 });
            }
        if (mix != nullptr && ! mix->silent())
        {
            static const char* names[] = { "the low end (under 200 Hz)", "the low middle (200 to 500 Hz)", "the middle (500 Hz to 3 kHz)", "the top (above 3 kHz)" };
            juce::String tone = "Whole mix: " + juce::String (mix->loud, 1) + " LUFS, peak " + juce::String (mix->peakDb, 1) + " dBFS; low end " + juce::String (mix->region (0), 1) + ", low middle " + juce::String (mix->region (1), 1) + ", middle " + juce::String (mix->region (2), 1) + ", top " + juce::String (mix->region (3), 1) + " dB of the whole";
            v.heard.add (tone);
            for (int r = 1; r < 4; ++r)
            {
                const double off = mix->region (r) - passedTone()[r];
                if (off > 4.5)
                {
                    int worst = -1; double most = -1e9;
                    for (int i = 0; i < (int) parts.size(); ++i) { const auto& p = parts[(size_t) i]; if (p.silent() || p.role == "drums") continue; const double e = p.loud + p.region (r); if (e > most) { most = e; worst = i; } }
                    v.findings.push_back ({ juce::String (r == 1 ? "Muddy: " : r == 2 ? "Boxy and crowded: " : "Harsh: ") + names[r] + " carries " + juce::String (off, 1) + " dB more of the mix than in the beats that passed"
                                            + (worst >= 0 ? " - most of it is " + parts[(size_t) worst].name : juce::String()), -1, 0.0 });
                }
                else if (off < -6.0 && r == 3) v.findings.push_back ({ "Dull: " + juce::String (names[r]) + " carries " + juce::String (-off, 1) + " dB less of the mix than in the beats that passed - the hats and the air are missing", -1, 0.0 });
            }
            if (mix->peakDb > -0.3) v.findings.push_back ({ "No headroom: the mix peaks at " + juce::String (mix->peakDb, 1) + " dBFS", -1, 0.0 });
        }
        return v;
    }

    inline juce::String report (const Verdict& v, const juce::StringArray& moved)
    {
        juce::String s = "LISTENED\n";
        for (auto& h : v.heard) s << "  " << h << "\n";
        if (v.clean()) s << "  Nothing out of place against the beats that passed.\n";
        else { s << "  Heard wrong:\n"; for (auto& f : v.findings) s << "   - " << f.text << "\n"; }
        if (! moved.isEmpty()) s << "  Put right: " << moved.joinIntoString (", ") << "\n";
        s << "  (The Ear hears level, balance, tone, clutter and headroom. Whether the tune and the rhythm are good is still a person's call.)";
        return s;
    }
}
