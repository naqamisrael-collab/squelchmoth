#pragma once
// Squelchmoth 2.3 - VoiceCheck: measure the singer and the room BEFORE the session, not after it.
//
// Two hours of takes get thrown away because the hook sat two semitones above where the voice stops being easy, or
// because there was a 60 Hz hum under everything, or because the mic was a foot from a bare wall. All three are
// measurable in twenty seconds of someone singing up and down their range. This measures them and says which keys
// put the hook where the voice is strong - which is a different question from which keys the singer can reach.
//
// What it will not do is tell anyone what they can sing. The range it reports is the range it HEARD, in this room,
// on this day; a singer warmed up has more, and a tired one has less.

#include <JuceHeader.h>
#include "SqVoiceCore.h"

namespace VoiceCheck
{
    struct Result
    {
        bool ok = false;
        double seconds = 0, voicedSeconds = 0;
        double lowMidi = 0, highMidi = 0;          // the lowest and highest the tracker was confident about
        double strongLowMidi = 0, strongHighMidi = 0;   // where the voice was loudest and steadiest
        double medianHnrDb = 0;
        double noiseFloorDb = -120;
        double humHz = 0, humDb = -120;            // mains hum, 50 or 60 Hz, if it is there
        double roomDb = -120;                      // how far the gaps between notes fall below the singing, in dB
        int plosives = 0;                          // bursts under 120 Hz with no pitch: pops on P and B
        double sibilantShare = 0;
        int clippedSamples = 0;
        double proximityDb = 0;                    // low end against the mids: how close the mic was
        juce::StringArray minorKeys, majorKeys;    // best first
        juce::StringArray advice;
    };

    inline juce::String noteName (double midi)
    {
        static const char* n[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const int m = (int) std::lround (midi);
        return juce::String (n[((m % 12) + 12) % 12]) + juce::String (m / 12 - 1);
    }

    inline Result analyse (const float* mono, int n, double sr)
    {
        Result r;
        if (mono == nullptr || n < (int) (sr * 2.0) || sr <= 0) return r;
        r.ok = true; r.seconds = n / sr;

        SqVoiceCore::Core core; core.prepare (sr, 512);
        struct Fr { double t = 0, hz = 0, rms = -120, hnr = 0; bool voiced = false, sib = false; };
        std::vector<Fr> fr; juce::int64 last = -1;
        for (int i = 0; i < n; i += 256)
        {
            core.analyse (mono + i, juce::jmin (256, n - i));
            const auto s = core.latest();
            if (s.position != last) { last = s.position; fr.push_back ({ (double) s.position / sr, s.hz, s.rmsDb, s.hnrDb, s.voiced, s.sibilant }); }
        }
        if (fr.empty()) { r.ok = false; return r; }

        auto median = [] (std::vector<double> v) { if (v.empty()) return 0.0; std::sort (v.begin(), v.end()); return v[v.size() / 2]; };

        // Mains hum first, because the tracker will happily call it a note: 60 Hz is B1, and a hum under a take
        // dragged the measured range a full octave below anything that was sung. Anything within a tone of the hum
        // or its octave is thrown out of the range below.
        {
            double sum2 = 0; for (int i = 0; i < n; ++i) sum2 += (double) mono[i] * mono[i];
            const double rms = std::sqrt (sum2 / n) + 1e-12;
            auto toneDb = [&] (double hz)
            {
                double re = 0, im = 0;
                const int len = juce::jmin (n, (int) (sr * 4.0));
                for (int i = 0; i < len; ++i) { const double w = 2.0 * juce::MathConstants<double>::pi * hz * i / sr; re += mono[i] * std::cos (w); im += mono[i] * std::sin (w); }
                return 20.0 * std::log10 (2.0 * std::sqrt (re * re + im * im) / juce::jmax (1, len) / rms + 1e-12);
            };
            const double h50 = toneDb (50.0), h60 = toneDb (60.0);
            if (juce::jmax (h50, h60) > -40.0) { r.humHz = h50 > h60 ? 50.0 : 60.0; r.humDb = juce::jmax (h50, h60); }
        }
        const double humMidi = r.humHz > 0 ? 69.0 + 12.0 * std::log2 (r.humHz / 440.0) : -1000.0;
        auto isHum = [&] (double midi) { return r.humHz > 0 && (std::abs (midi - humMidi) < 2.0 || std::abs (midi - humMidi - 12.0) < 2.0); };

        std::vector<double> notes, hnrs, quiet, voicedRms;
        int sib = 0, voiced = 0;
        for (auto& f : fr)
        {
            if (f.voiced && f.hz > 0)
            {
                const double midi = 69.0 + 12.0 * std::log2 (f.hz / 440.0);
                if (isHum (midi)) continue;                   // that is the mains, not the singer
                ++voiced; if (f.sib) ++sib;
                notes.push_back (midi);
                hnrs.push_back (f.hnr); voicedRms.push_back (f.rms);
            }
            else quiet.push_back (f.rms);
        }
        if (notes.size() < 20) { r.ok = false; return r; }
        r.voicedSeconds = (double) voiced / (double) fr.size() * r.seconds;
        r.medianHnrDb = median (hnrs);
        r.noiseFloorDb = quiet.empty() ? -120.0 : median (quiet);
        r.sibilantShare = voiced > 0 ? (double) sib / (double) voiced : 0.0;

        // the range, from the 2nd to the 98th percentile - one cracked note at the top is not a range
        {
            auto sorted = notes; std::sort (sorted.begin(), sorted.end());
            r.lowMidi = sorted[(size_t) (sorted.size() * 2 / 100)];
            r.highMidi = sorted[(size_t) juce::jmin ((int) sorted.size() - 1, (int) (sorted.size() * 98 / 100))];
            // the strong zone: the semitone band where the voice was loudest, widened to where it stays within 4 dB
            std::map<int, std::vector<double>> byNote;
            for (size_t i = 0; i < notes.size(); ++i) byNote[(int) std::lround (notes[i])].push_back (voicedRms[i]);
            double best = -1e9; int bestNote = (int) std::lround (notes[0]);
            std::map<int, double> levelOf;
            for (auto& kv : byNote) { const double lv = median (kv.second); levelOf[kv.first] = lv; if (kv.second.size() >= 5 && lv > best) { best = lv; bestNote = kv.first; } }
            int lo = bestNote, hi = bestNote;
            while (levelOf.count (lo - 1) && levelOf[lo - 1] > best - 4.0) --lo;
            while (levelOf.count (hi + 1) && levelOf[hi + 1] > best - 4.0) ++hi;
            r.strongLowMidi = lo; r.strongHighMidi = hi;
        }

        // peak, clipping, hum, room and proximity straight from the samples
        {
            float peak = 0; double sum2 = 0;
            for (int i = 0; i < n; ++i) { const float a = std::abs (mono[i]); peak = juce::jmax (peak, a); sum2 += (double) mono[i] * mono[i]; if (a >= 0.999f) ++r.clippedSamples; }
            const double rms = std::sqrt (sum2 / n) + 1e-12;
            juce::ignoreUnused (peak);

            // the room, measured as what it does to the GAPS. Three attempts failed first, each for its own
            // measured reason: reflections after an onset read +13 dB on a dry take (a held note is louder than any
            // reflection); time-to-floor after the voice stops found nothing in a live room (the tail is still
            // pitched, so the tracker never reports a stop); and fitting the decay slope read the DRY take as
            // ringier than the wet one, because the fit ran along the silence floor. What separates the two cleanly
            // is simpler - a dry room drops to its noise floor between notes, a live one does not.
            {
                juce::IIRFilter hp; hp.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, 500.0));
                const int w = (int) (sr * 0.005);
                std::vector<double> env;
                {
                    std::vector<float> band ((size_t) n);
                    for (int i = 0; i < n; ++i) band[(size_t) i] = hp.processSingleSampleRaw (mono[i]);
                    for (int i = 0; i + w <= n; i += w)
                    { double s2 = 0; for (int k = i; k < i + w; ++k) s2 += (double) band[(size_t) k] * band[(size_t) k]; env.push_back (std::sqrt (s2 / w)); }
                }
                if (env.size() > 40)
                {
                    auto sorted = env; std::sort (sorted.begin(), sorted.end());
                    const double quiet = sorted[(size_t) (sorted.size() * 15 / 100)];   // the gaps between notes
                    const double loud  = sorted[(size_t) (sorted.size() * 85 / 100)];   // the singing
                    r.roomDb = 20.0 * std::log10 ((quiet + 1e-12) / (loud + 1e-12));    // how far the gaps fall below it
                }
            }
            // plosives: energy under 120 Hz with no voice above it. Comparing a low band against its own past
            // counted nothing, because the window either straddled the burst or the whole-file RMS was set by the
            // singing; a plosive is defined by the ABSENCE of mid energy under it, so that is what is measured.
            {
                juce::IIRFilter lp, hp1, hp2;
                lp.setCoefficients (juce::IIRCoefficients::makeLowPass (sr, 120.0));
                hp1.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, 300.0));
                hp2.setCoefficients (juce::IIRCoefficients::makeLowPass (sr, 3000.0));
                const int w = (int) (sr * 0.02);
                std::vector<double> low, mid;
                for (int i = 0; i + w <= n; i += w)
                {
                    double a = 0, b = 0;
                    for (int k = i; k < i + w; ++k)
                    {
                        const float l = lp.processSingleSampleRaw (mono[k]);
                        const float m = hp2.processSingleSampleRaw (hp1.processSingleSampleRaw (mono[k]));
                        a += (double) l * l; b += (double) m * m;
                    }
                    low.push_back (std::sqrt (a / w)); mid.push_back (std::sqrt (b / w));
                }
                if (low.size() > 8)
                {
                    const double typicalLow = median (low);
                    for (size_t i = 1; i < low.size(); ++i)
                        if (low[i] > juce::jmax (typicalLow * 4.0, 1.0e-4) && low[i] > mid[i] * 1.5) ++r.plosives;
                }
            }
            // proximity: below 200 Hz against 200 Hz - 2 kHz. A close mic on a voice lifts the bottom.
            {
                juce::IIRFilter lo, hi1, hi2;
                lo.setCoefficients (juce::IIRCoefficients::makeLowPass (sr, 200.0));
                hi1.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, 200.0));
                hi2.setCoefficients (juce::IIRCoefficients::makeLowPass (sr, 2000.0));
                double a = 0, b = 0;
                for (int i = 0; i < n; ++i) { const float l = lo.processSingleSampleRaw (mono[i]); const float m = hi2.processSingleSampleRaw (hi1.processSingleSampleRaw (mono[i])); a += (double) l * l; b += (double) m * m; }
                r.proximityDb = 10.0 * std::log10 ((a + 1e-12) / (b + 1e-12));
            }
        }

        // the keys. A hook usually peaks a fifth to an octave above the tonic, so the tonic that puts THAT inside
        // the strong zone is the one to write in - not the one that merely fits inside the range.
        {
            struct Scored { double score; int pc; bool minor; };
            std::vector<Scored> all;
            for (int pc = 0; pc < 12; ++pc)
                for (int minor = 0; minor < 2; ++minor)
                {
                    double best = -1e9;
                    for (int oct = 1; oct <= 6; ++oct)
                    {
                        const double tonic = pc + 12.0 * oct;
                        const double peak = tonic + (minor ? 10.0 : 9.0);      // where a hook tends to sit
                        if (tonic < r.lowMidi - 0.5 || peak > r.highMidi + 0.5) continue;
                        double sc = 0;
                        sc += (peak >= r.strongLowMidi && peak <= r.strongHighMidi) ? 10.0 : -std::min (10.0, std::min (std::abs (peak - r.strongHighMidi), std::abs (peak - r.strongLowMidi)));
                        sc -= juce::jmax (0.0, 2.0 - (r.highMidi - peak)) * 3.0;        // do not park the hook on the ceiling
                        sc += (tonic >= r.lowMidi && tonic <= r.strongHighMidi) ? 2.0 : 0.0;
                        best = juce::jmax (best, sc);
                    }
                    if (best > -1e8) all.push_back ({ best, pc, minor != 0 });
                }
            std::sort (all.begin(), all.end(), [] (const Scored& x, const Scored& y) { return x.score > y.score; });
            for (auto& s : all)
            {
                auto name = noteName (60 + s.pc).dropLastCharacters (1) + (s.minor ? " minor" : " major");
                auto& list = s.minor ? r.minorKeys : r.majorKeys;
                if (list.size() < 3 && ! list.contains (name)) list.add (name);
            }
        }

        // the advice, only where a measurement earned it
        if (r.humDb > -40.0) r.advice.add ("There is " + juce::String (r.humHz, 0) + " Hz hum in this signal at "
                                            + juce::String (r.humDb, 0) + " dB under the voice. Before you record: try another socket, "
                                              "move the laptop's power supply away from the mic cable, and if it is a single-coil "
                                              "guitar or a cheap interface, turn the gain down and get closer instead.");
        if (r.roomDb > -18.0) r.advice.add ("The room rings: between notes the sound only falls " + juce::String (-r.roomDb, 0)
                                             + " dB below the singing, so the tail is filling every gap and it will be in every "
                                               "take. Move the mic off the flat wall, put something soft behind the singer, and "
                                               "sing across the mic rather than into the room.");
        if (r.plosives >= 3) r.advice.add (juce::String (r.plosives) + " plosive bursts under 120 Hz. A pop filter, or sing "
                                            "slightly off-axis so the P and B blasts pass the capsule rather than hit it.");
        if (r.clippedSamples > 0) r.advice.add ("This take already clipped. Drop the preamp gain until the loudest line peaks "
                                                 "around -6 dBFS - there is nothing to gain from a hotter recording.");
        if (r.proximityDb > 6.0) r.advice.add ("Very close to the mic: the bottom is "+ juce::String (r.proximityDb, 0)
                                                + " dB above the mids. That can be the sound you want, but it will fight the 808 - "
                                                  "back off a hand's width, or expect to high-pass it later.");
        if (r.sibilantShare > 0.25) r.advice.add ("A lot of sibilance (" + juce::String (r.sibilantShare * 100.0, 0)
                                                   + " % of the singing). Angle the mic slightly off the mouth before reaching for a de-esser.");
        if (r.noiseFloorDb > -45.0) r.advice.add ("The room between phrases sits at " + juce::String (r.noiseFloorDb, 0)
                                                   + " dBFS. That noise will come up with every compressor in the chain.");
        return r;
    }

    inline juce::String describe (const Result& r)
    {
        if (! r.ok) return "Not enough singing to measure - give it twenty seconds of someone going up and down their range.";
        juce::String s;
        s << "The voice, as heard in this room today:\n"
          << "  range      " << noteName (r.lowMidi) << " to " << noteName (r.highMidi)
          << "  (" << juce::String ((int) std::lround (r.highMidi - r.lowMidi)) << " semitones)\n"
          << "  strongest  " << noteName (r.strongLowMidi) << " to " << noteName (r.strongHighMidi)
          << "  - loudest and steadiest here\n"
          << "  tone       harmonic to noise " << juce::String (r.medianHnrDb, 1) << " dB, sibilance "
          << juce::String (r.sibilantShare * 100.0, 0) << " % of the singing\n"
          << "  room       noise floor " << juce::String (r.noiseFloorDb, 0) << " dBFS";
        if (r.roomDb > -119.0) s << ", the gaps between notes fall " << juce::String (-r.roomDb, 0) << " dB below the singing";
        if (r.humDb > -60.0)  s << ", " << juce::String (r.humHz, 0) << " Hz hum at " << juce::String (r.humDb, 0) << " dB";
        s << "\n\n";
        if (! r.minorKeys.isEmpty() || ! r.majorKeys.isEmpty())
        {
            s << "Keys that put the hook where this voice is strong:\n";
            if (! r.minorKeys.isEmpty()) s << "  minor: " << r.minorKeys.joinIntoString (", ") << "\n";
            if (! r.majorKeys.isEmpty()) s << "  major: " << r.majorKeys.joinIntoString (", ") << "\n";
            s << "  (not the keys this voice can reach - the keys where the big note lands in the strong part of it, "
                 "with room above so the last chorus can still go up)\n\n";
        }
        if (! r.advice.isEmpty())
        {
            s << "Before you record:\n";
            for (auto& a : r.advice) s << "  - " << a << "\n";
            s << "\n";
        }
        else s << "Nothing in the signal needs fixing before you record: no hum, no clipping, no plosives, a quiet room.\n\n";
        s << "This is the range it HEARD, in this room, on this day. Warmed up it is wider, tired it is narrower, and a "
             "singer who wants the higher key usually knows something these numbers do not.\n";
        return s;
    }
}
