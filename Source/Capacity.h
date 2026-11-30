#pragma once
// Squelchmoth 1.75 - the track capacity test: how much of this computer a standard channel costs, how many of them it
// should carry, and what the open session's own plug-ins add up to. Every figure is MEASURED here, on this machine, by
// running each plug-in over a second and a half of a sung vocal in a scratch session (the open session is
// not touched), at 48 kHz in blocks of 256. The track count is then ARITHMETIC from those measurements, and says so.

#include <JuceHeader.h>
#include <map>

namespace Capacity
{
    /** One built-in plug-in's cost: seconds of processor time per second of audio, as % of one core. -1: it could not be made (not owned / missing). */
    inline double measure (te::Edit& scratch, te::AudioTrack& track, const Signature::Entry& e, double seconds = 1.5)
    {
        auto p = Signature::create (scratch, e);
        if (p == nullptr || dynamic_cast<SqLockedPlugin*> (p.get()) != nullptr) return -1.0;
        track.pluginList.insertPlugin (p, 0, nullptr);
        if (! e.presets.empty()) Signature::applyPreset (*p, e.presets.front());
        p->baseClassInitialise ({ te::TimePosition(), 48000.0, 256 });
        static std::vector<float> vl, vr; if (vl.empty()) Eng::TestSignals::vocal (vl, vr, 48000.0, 4.0);
        const bool synth = juce::String (e.category) == "Instruments"; juce::AudioBuffer<float> buf (2, 256);
        auto block = [&] (size_t q, bool first)
        {
            te::MidiMessageArray midi; if (synth && first) for (int note : { 48, 55, 60, 64, 67 }) midi.addMidiMessage (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0.0, {});
            if (synth) buf.clear(); else { const size_t at = q % (vl.size() - 256); buf.copyFrom (0, 0, vl.data() + at, 256); buf.copyFrom (1, 0, vr.data() + at, 256); }
            te::PluginRenderContext fc (&buf, 0, 256, &midi, 0.0, te::TimeRange (te::TimePosition::fromSeconds (q / 48000.0), te::TimePosition::fromSeconds ((q + 256) / 48000.0)), true, false, true, false);
            juce::ScopedNoDenormals nd; p->applyToBuffer (fc);
        };
        const size_t warm = 24000, run = (size_t) (juce::jlimit (0.25, 10.0, seconds) * 48000.0);
        for (size_t q = 0; q < warm; q += 256) block (q, q == 0);
        const auto t0 = juce::Time::getHighResolutionTicks(); size_t q = warm;
        for (; q < warm + run; q += 256) block (q, false);
        const double secs = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
        p->baseClassDeinitialise(); p->deleteFromParent();
        return 100.0 * secs / ((double) run / 48000.0);
    }

    /** The arithmetic, apart so it can be checked: how many channels fit when each costs stripPct of a core, on cores cores, keeping headroom (0.3 = 30 %) free. */
    inline int tracksFor (double stripPct, int cores, double headroom = 0.3)
    { return stripPct > 0.0 ? (int) std::floor ((1.0 - juce::jlimit (0.0, 0.9, headroom)) * 100.0 * juce::jmax (1, cores) / stripPct) : 0; }

    struct Result { double stripPct = -1, sessionPct = 0; int cores = 1, tracks = 0, builtIn = 0, thirdParty = 0, unmeasured = 0; std::vector<std::pair<juce::String, double>> heaviest; juce::String text; };

    /** Runs the test. open: the session to add up (may be null). */
    inline Result run (te::Engine& engine, te::Edit* open, double secondsEach = 1.5)
    {
        Result r; r.cores = Prefs::hostProcessors();
        auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sqm_capacity_scratch.tracktionedit");
        auto scratch = te::createEmptyEdit (engine, f);
        if (scratch == nullptr) { r.text = "Error: a scratch session could not be made"; return r; }
        scratch->ensureNumberOfAudioTracks (1); auto* track = te::getAudioTracks (*scratch)[0];
        std::map<juce::String, double> cost;
        auto costOf = [&] (const Signature::Entry& e) { auto it = cost.find (e.name); if (it != cost.end()) return it->second; const double c = measure (*scratch, *track, e, secondsEach); cost[e.name] = c; return c; };

        // the standard channel: one equaliser and one compressor
        const Signature::Entry* eq = nullptr; const Signature::Entry* dyn = nullptr;
        for (auto& e : Signature::entries()) { if (juce::String (e.name) == "Prism EQ") eq = &e; if (juce::String (e.name) == "Apex Dynamics") dyn = &e; }
        double strip = 0.0; juce::StringArray stripParts;
        for (auto* e : { eq, dyn }) if (e != nullptr) { const double c = costOf (*e); if (c >= 0) { strip += c; stripParts.add (juce::String (e->name) + " " + juce::String (c, 2) + " %"); } }
        if (strip > 0.0) { r.stripPct = strip; r.tracks = tracksFor (strip, r.cores); }

        // the open session's own inserts
        if (open != nullptr)
            for (auto t : te::getAudioTracks (*open))
                for (auto p : t->pluginList.getPlugins())
                {
                    if (dynamic_cast<te::ExternalPlugin*> (p) != nullptr) { ++r.thirdParty; continue; }
                    auto e = Signature::findForPlugin (*p); if (e == nullptr || ! p->isEnabled()) continue;
                    const double c = costOf (*e);
                    if (c < 0) { ++r.unmeasured; continue; }
                    ++r.builtIn; r.sessionPct += c;
                    bool found = false; for (auto& h : r.heaviest) if (h.first == e->name) { found = true; break; }
                    if (! found) r.heaviest.push_back ({ e->name, c });
                }
        std::sort (r.heaviest.begin(), r.heaviest.end(), [] (auto& a, auto& b) { return a.second > b.second; });
        if (r.heaviest.size() > 5) r.heaviest.resize (5);
        f.deleteFile();

        juce::String s;
        if (r.stripPct > 0)
            s << "A standard channel (" << stripParts.joinIntoString (" + ") << ") costs " << juce::String (r.stripPct, 2) << " % of one core on this computer.\n"
              << "With " << r.cores << " core(s) for audio and 30 % kept free, the plug-ins alone would allow about " << r.tracks << " such channels (a ceiling - see below).\n";
        else s << "The standard channel's plug-ins are not available in this edition, so no channel count can be worked out.\n";
        if (open != nullptr)
        {
            s << "\nThis session: " << r.builtIn << " built-in plug-in(s) switched on add up to " << juce::String (r.sessionPct, 1) << " % of one core ("
              << juce::String (r.sessionPct / juce::jmax (1, r.cores), 1) << " % of the " << r.cores << " core(s)).";
            if (! r.heaviest.empty()) { s << "\nHeaviest kinds in it: "; juce::StringArray h; for (auto& x : r.heaviest) h.add (x.first + " " + juce::String (x.second, 1) + " %"); s << h.joinIntoString (", ") << "."; }
            if (r.thirdParty > 0) s << "\n" << r.thirdParty << " third-party plug-in(s) are NOT in these figures (they are not measured here; System Usage shows their load while the session plays).";
            if (r.unmeasured > 0) s << "\n" << r.unmeasured << " plug-in(s) could not be measured.";
        }
        s << "\n\nMeasured: each plug-in alone, first preset, " << juce::String (secondsEach, 1) << " s of a sung vocal, 48 kHz, blocks of 256 samples."
          << "\nWorked out, not measured: the channel count (it assumes tracks spread evenly over the cores and nothing else running). It counts the plug-ins only: the engine's own work on each track (reading audio from disk, faders, meters, sends) is not in it, so the real number is lower. Smaller buffers, higher sample rates and instruments lower it further. Treat it as a ceiling, and System Usage while the session plays as the truth.";
        r.text = s; return r;
    }
}
