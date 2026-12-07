#pragma once
// Squelchmoth 2.1 - TakeRank: what separates one vocal take from another, measured rather than guessed.
//
// A singer records a part five times. Which one is best, and which half-line from take 3 belongs inside take 1?
// Listening back costs an hour and the ear drifts. This measures each take on the things that actually decide it -
// how close the pitch sits to the note, how steady it holds, whether the take is clipped, how quiet the room is
// between phrases, how even the level is, how much sibilance there is to tame - and then proposes a comp phrase by
// phrase. Every figure is reported: the ranking is a suggestion, the numbers are the evidence, and the owner's ear
// is still the judge. Nothing here edits anything.
//
// Deliberately NOT scored: "emotion", "vibe", "energy". They decide the take and they cannot be measured, so the
// report says which takes are close enough on the numbers that the choice belongs to the ear.

#include <JuceHeader.h>
#include "SqVoiceCore.h"

namespace TakeRank
{
    struct Phrase
    {
        double start = 0, end = 0;          // seconds within the take
        double centsOff = 0;                // median absolute distance to the nearest semitone, voiced frames
        double wobbleCents = 0;             // median frame-to-frame movement while holding a note
        double rmsDb = -120;                // the phrase's own level
        double hnrDb = 0;                   // harmonic to noise: breathiness and room
        bool clipped = false;
        double score = 0;                   // higher is better; built from the figures above
    };

    struct Report
    {
        juce::String name;
        bool ok = false;
        double seconds = 0;
        double voicedShare = 0;             // how much of the take is actually singing
        double centsOff = 0;                // median |cents| from the nearest semitone over the whole take
        double inTuneShare = 0;             // share of voiced time within 25 cents
        double wobbleCents = 0;
        double peakDb = -120, rmsDb = -120;
        int clippedSamples = 0;
        double noiseFloorDb = -120;         // level between phrases - the room, the preamp, the headphone bleed
        double hnrDb = 0;
        double sibilantShare = 0;
        double levelSpreadDb = 0;           // loudest phrase minus quietest: how even the performance is
        double timingMs = 0;                // median |phrase start - nearest grid line|, -1 when no grid was given
        double score = 0;
        double timelineOffset = 0;   // where this take sits on the timeline, so a comp can be applied to it
        juce::Array<Phrase> phrases;
    };

    /** One take, analysed. `grid` may be empty; when it holds beat times the timing figure is measured against it. */
    inline Report analyse (const float* mono, int n, double sr, const juce::String& name,
                           const juce::Array<double>& grid = {})
    {
        Report r; r.name = name;
        if (mono == nullptr || n < (int) (sr * 0.25) || sr <= 0) return r;
        r.ok = true; r.seconds = n / sr;

        SqVoiceCore::Core core;
        core.prepare (sr, 512);

        struct Fr { double t = 0, hz = 0, rms = -120, hnr = 0; bool voiced = false, sib = false; };
        std::vector<Fr> fr;
        fr.reserve ((size_t) (r.seconds * 200));
        juce::int64 lastPos = -1;
        for (int i = 0; i < n; i += 256)
        {
            const int len = juce::jmin (256, n - i);
            core.analyse (mono + i, len);
            const auto s = core.latest();
            if (s.position != lastPos)
            {
                lastPos = s.position;
                fr.push_back ({ (double) s.position / sr, s.hz, s.rmsDb, s.hnrDb, s.voiced, s.sibilant });
            }
        }
        if (fr.empty()) { r.ok = false; return r; }

        // peak, clipping and the overall level, straight from the samples
        double sum2 = 0; float peak = 0;
        for (int i = 0; i < n; ++i) { const float a = std::abs (mono[i]); peak = juce::jmax (peak, a); sum2 += (double) mono[i] * mono[i]; if (a >= 0.999f) ++r.clippedSamples; }
        r.peakDb = juce::Decibels::gainToDecibels (peak, -120.0f);
        r.rmsDb = juce::Decibels::gainToDecibels ((float) std::sqrt (sum2 / juce::jmax (1, n)), -120.0f);

        auto median = [] (std::vector<double> v) { if (v.empty()) return 0.0; std::sort (v.begin(), v.end()); return v[v.size() / 2]; };

        // tuning and steadiness, over voiced frames only
        std::vector<double> cents, wobble, hnrs, voicedRms;
        int voiced = 0, sib = 0;
        for (size_t i = 0; i < fr.size(); ++i)
        {
            if (! fr[i].voiced || fr[i].hz <= 0) continue;
            ++voiced; if (fr[i].sib) ++sib;
            const double midi = 69.0 + 12.0 * std::log2 (fr[i].hz / 440.0);
            cents.push_back (std::abs (midi - std::round (midi)) * 100.0);
            hnrs.push_back (fr[i].hnr);
            voicedRms.push_back (fr[i].rms);
            if (i > 0 && fr[i - 1].voiced && fr[i - 1].hz > 0)
            {
                const double prev = 69.0 + 12.0 * std::log2 (fr[i - 1].hz / 440.0);
                const double d = std::abs (midi - prev) * 100.0;
                if (d < 150.0) wobble.push_back (d);          // over a semitone and a half is a note change, not wobble
            }
        }
        for (auto& f : fr) if (f.sib) { }                      // sibilance counted above, over voiced frames
        r.voicedShare = (double) voiced / (double) fr.size();
        r.centsOff = median (cents);
        r.wobbleCents = median (wobble);
        r.hnrDb = median (hnrs);
        r.sibilantShare = voiced > 0 ? (double) sib / (double) voiced : 0.0;
        { int inTune = 0; for (auto c : cents) if (c <= 25.0) ++inTune; r.inTuneShare = cents.empty() ? 0.0 : (double) inTune / (double) cents.size(); }

        // phrases: runs of voiced frames, separated by a gap of 350 ms or more
        const double gap = 0.35;
        for (size_t i = 0; i < fr.size(); ++i)
        {
            if (! fr[i].voiced) continue;
            size_t j = i; double lastVoiced = fr[i].t;
            for (size_t k = i; k < fr.size(); ++k)
            {
                if (fr[k].voiced) { lastVoiced = fr[k].t; j = k; }
                else if (fr[k].t - lastVoiced > gap) break;
            }
            Phrase p; p.start = fr[i].t; p.end = lastVoiced;
            std::vector<double> pc, pw, ph; double ps2 = 0; int pn = 0;
            for (size_t k = i; k <= j; ++k)
            {
                if (! fr[k].voiced || fr[k].hz <= 0) continue;
                const double midi = 69.0 + 12.0 * std::log2 (fr[k].hz / 440.0);
                pc.push_back (std::abs (midi - std::round (midi)) * 100.0);
                ph.push_back (fr[k].hnr);
                ps2 += std::pow (juce::Decibels::decibelsToGain (fr[k].rms), 2.0); ++pn;
                if (k > i && fr[k - 1].voiced && fr[k - 1].hz > 0)
                {
                    const double prev = 69.0 + 12.0 * std::log2 (fr[k - 1].hz / 440.0);
                    const double d = std::abs (midi - prev) * 100.0;
                    if (d < 150.0) pw.push_back (d);
                }
            }
            p.centsOff = median (pc); p.wobbleCents = median (pw); p.hnrDb = median (ph);
            p.rmsDb = pn > 0 ? juce::Decibels::gainToDecibels ((float) std::sqrt (ps2 / pn), -120.0f) : -120.0;
            const int s0 = juce::jlimit (0, n - 1, (int) (p.start * sr)), s1 = juce::jlimit (0, n - 1, (int) (p.end * sr));
            for (int k = s0; k <= s1; ++k) if (std::abs (mono[k]) >= 0.999f) { p.clipped = true; break; }
            // a phrase is good when it is in tune, steady, clean and not clipped
            p.score = 100.0 - juce::jmin (60.0, p.centsOff * 1.2) - juce::jmin (25.0, p.wobbleCents * 0.6)
                            - (p.clipped ? 40.0 : 0.0) + juce::jlimit (-10.0, 10.0, (p.hnrDb - 10.0) * 0.5);
            r.phrases.add (p);
            i = j;
        }

        // the room between phrases, and how even the phrases are
        {
            std::vector<double> quiet;
            for (auto& f : fr) if (! f.voiced) quiet.push_back (f.rms);
            r.noiseFloorDb = quiet.empty() ? -120.0 : median (quiet);
            if (r.phrases.size() >= 2)
            {
                double lo = 1e9, hi = -1e9;
                for (auto& p : r.phrases) { lo = juce::jmin (lo, p.rmsDb); hi = juce::jmax (hi, p.rmsDb); }
                r.levelSpreadDb = hi - lo;
            }
        }

        // timing, when a grid was given: how far each phrase starts from the nearest beat
        r.timingMs = -1.0;
        if (! grid.isEmpty() && ! r.phrases.isEmpty())
        {
            std::vector<double> d;
            for (auto& p : r.phrases)
            {
                double best = 1e9;
                for (auto g : grid) best = juce::jmin (best, std::abs (p.start - g));
                d.push_back (best * 1000.0);
            }
            r.timingMs = median (d);
        }

        // the take's own score. Tuning and clipping dominate because they are the two a listener cannot forgive.
        r.score = 100.0
                - juce::jmin (50.0, r.centsOff * 1.2)
                - juce::jmin (20.0, r.wobbleCents * 0.5)
                - (r.clippedSamples > 0 ? 35.0 : 0.0)
                - juce::jmin (15.0, juce::jmax (0.0, (r.noiseFloorDb + 60.0) * 0.5))      // a loud room costs
                - juce::jmin (10.0, juce::jmax (0.0, r.levelSpreadDb - 6.0))              // uneven phrases cost
                + juce::jlimit (-10.0, 10.0, (r.hnrDb - 10.0) * 0.5);
        return r;
    }

    /** The comp: for each phrase position, which take sang it best. Takes are matched by phrase order. */
    struct CompChoice { int phrase = 0; double start = 0, end = 0; int take = 0; double score = 0, runnerUp = -1e9; };

    inline juce::Array<CompChoice> comp (const juce::Array<Report>& takes)
    {
        juce::Array<CompChoice> out;
        int most = 0;
        for (auto& t : takes) most = juce::jmax (most, t.phrases.size());
        for (int p = 0; p < most; ++p)
        {
            CompChoice c; c.phrase = p; c.take = -1; c.score = -1e9;
            for (int i = 0; i < takes.size(); ++i)
            {
                // getReference, never takes[i]: juce::Array::operator[] hands back a COPY, so a reference taken
                // into it dangles the moment the expression ends - which read the score correctly and then took the
                // phrase's start and end out of freed memory.
                const auto& take = takes.getReference (i);
                if (p >= take.phrases.size()) continue;
                const auto& ph = take.phrases.getReference (p);
                if (ph.score > c.score) { c.runnerUp = c.score; c.take = i; c.score = ph.score; c.start = ph.start; c.end = ph.end; }
                else if (ph.score > c.runnerUp) c.runnerUp = ph.score;
            }
            if (c.take >= 0) out.add (c);
        }
        return out;
    }
}
