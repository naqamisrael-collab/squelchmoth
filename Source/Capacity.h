#pragma once
// Squelchmoth 1.75 - the track capacity test: how much of this computer a standard channel costs, how many of them it
// should carry, and what the open session's own plug-ins add up to. Every figure is MEASURED here, on this machine, by
// running each plug-in over a second and a half of a sung vocal in a scratch session (the open session is
// not touched), at 48 kHz in blocks of 256. The track count is then ARITHMETIC from those measurements, and says so.

#include <JuceHeader.h>
#include <map>
#include <ctime>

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

    /** 1.95: the processor time used by EVERY thread of this program, in seconds, or -1 where the system will not say.
        A render can hand work to other threads; the clock on the wall cannot see that, this can. */
    inline double processCpuSeconds()
    {
       #if JUCE_WINDOWS
        FILETIME creation, exit, kernel, user;
        if (GetProcessTimes (GetCurrentProcess(), &creation, &exit, &kernel, &user) == 0) return -1.0;
        auto toSeconds = [] (const FILETIME& f) { ULARGE_INTEGER u; u.LowPart = f.dwLowDateTime; u.HighPart = f.dwHighDateTime; return (double) u.QuadPart * 1.0e-7; };
        return toSeconds (kernel) + toSeconds (user);
       #elif defined (CLOCK_PROCESS_CPUTIME_ID)
        timespec ts;
        if (clock_gettime (CLOCK_PROCESS_CPUTIME_ID, &ts) != 0) return -1.0;
        return (double) ts.tv_sec + (double) ts.tv_nsec * 1.0e-9;
       #else
        return -1.0;
       #endif
    }

    /** 1.81: the same standard channel, N of them, played through the ENGINE (clips read from disk, faders, the mix bus)
        in an offline render of a scratch session. What comes back is the time the whole thing took. The render works
        on one thread, so time / length / channels is the cost of one channel in % of a core, engine's own work included. */
    struct EngineRun { int channels = 0; double seconds = 0, took = -1, tookHalf = -1, perChannelPct = -1; bool byProcessorTime = false; juce::String error; };
    inline EngineRun engineRender (te::Engine& engine, int channels, double seconds)
    {
        EngineRun r; r.channels = juce::jlimit (1, 256, channels); r.seconds = juce::jlimit (1.0, 60.0, seconds);
        for (auto& stale : juce::File::getSpecialLocation (juce::File::tempDirectory).findChildFiles (juce::File::findDirectories, false, "sqm_capacity_engine_*"))    // left by a run that was cut short
            if ((juce::Time::getCurrentTime() - stale.getLastModificationTime()).inMinutes() >= 10.0) stale.deleteRecursively();
        auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sqm_capacity_engine_" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()).substring (0, 8)); dir.deleteRecursively(); dir.createDirectory();   // a fresh name each run: the engine remembers what it knew about a file path, and a path reused after deletion is remembered as unreadable
        const auto src = dir.getChildFile ("voice.wav"), out = dir.getChildFile ("mix.wav");
        {
            std::vector<float> vl, vr; Eng::TestSignals::vocal (vl, vr, 48000.0, 4.0);
            juce::WavAudioFormat wav; auto os = src.createOutputStream(); juce::AudioFormatWriter* w = os != nullptr ? wav.createWriterFor (os.get(), 48000.0, 2, 24, {}, 0) : nullptr;
            if (w == nullptr) { r.error = "Error: the test sound could not be written"; return r; }
            os.release(); std::unique_ptr<juce::AudioFormatWriter> writer (w);
            juce::AudioBuffer<float> b (2, (int) vl.size()); b.copyFrom (0, 0, vl.data(), (int) vl.size()); b.copyFrom (1, 0, vr.data(), (int) vr.size());
            for (double done = 0; done < r.seconds; done += 4.0) writer->writeFromAudioSampleBuffer (b, 0, juce::jmin (b.getNumSamples(), (int) ((r.seconds - done) * 48000.0)));
        }
        auto scratch = te::createEmptyEdit (engine, dir.getChildFile ("scratch.tracktionedit"));
        if (scratch == nullptr) { r.error = "Error: a scratch session could not be made"; dir.deleteRecursively(); return r; }
        { const auto editFile = dir.getChildFile ("scratch.tracktionedit"); scratch->editFileRetriever = [editFile] { return editFile; }; }   // without it a clip cannot find its file (as Session does for its own edit)
        scratch->ensureNumberOfAudioTracks (r.channels);
        const Signature::Entry* eq = nullptr; const Signature::Entry* dyn = nullptr;
        for (auto& e : Signature::entries()) { if (juce::String (e.name) == "Prism EQ") eq = &e; if (juce::String (e.name) == "Apex Dynamics") dyn = &e; }
        int index = 0;
        for (auto* t : te::getAudioTracks (*scratch))
        {
            if (index >= r.channels) break;
            if (auto c = t->insertWaveClip ("voice", src, { { te::TimePosition(), te::TimeDuration::fromSeconds (r.seconds) }, {} }, false))
                c->getSourceFileReference().setToFile (src, te::SourceFileReference::PathStyle::alwaysAbsolute, false);     // by its full path: a scratch session has no saved file for a relative one to hang on
            for (auto* e : { dyn, eq }) if (e != nullptr) if (auto p = Signature::create (*scratch, *e)) if (dynamic_cast<SqLockedPlugin*> (p.get()) == nullptr) { t->pluginList.insertPlugin (p, 0, nullptr); if (! e->presets.empty()) Signature::applyPreset (*p, e->presets.front()); }
            t->getVolumePlugin()->setVolumeDb (-20.0f);                         // many voices summed: kept well under full scale
            ++index;
        }
        const double cpu0 = processCpuSeconds();
        const auto t0 = juce::Time::getHighResolutionTicks();
        te::Renderer::Parameters p (*scratch);
        p.destFile = out; p.audioFormat = engine.getAudioFileFormatManager().getWavFormat(); p.bitDepth = 24; p.sampleRateForAudio = 48000.0; p.blockSizeForAudio = 256;
        p.time = { te::TimePosition(), te::TimePosition::fromSeconds (r.seconds) }; p.usePlugins = true; p.useMasterPlugins = true; p.canRenderInMono = false;
        p.tracksToDo = te::toBitSet (te::getAllTracks (*scratch));           // only tracks that exist
        juce::String engineSaid; bool ok = false;
        {
            const te::Edit::ScopedRenderStatus rendering (*scratch, true);
            if (auto task = te::render_utils::createRenderTask (p, "Capacity test", nullptr, nullptr))
            {
                while (task->runJob() == juce::ThreadPoolJob::jobNeedsRunningAgain) {}
                engineSaid = task->errorMessage; ok = out.existsAsFile() && engineSaid.isEmpty();
            }
            else engineSaid = "no render task could be made";
        }
        const double cpu1 = processCpuSeconds();
        r.byProcessorTime = cpu0 >= 0.0 && cpu1 >= 0.0;
        const double took = r.byProcessorTime ? cpu1 - cpu0                                        // every thread the render used, not just this one
                                              : juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
        int clips = 0, withDevice = 0, noFile = 0;
        for (auto* t : te::getAudioTracks (*scratch))
        {
            clips += t->getClips().size(); if (auto* d = t->getOutput().getOutputDevice (false)) if (d->isEnabled()) ++withDevice;
            for (auto* c : t->getClips()) if (auto* ac = dynamic_cast<te::AudioClipBase*> (c)) if (ac->getPlaybackFile().isNull()) ++noFile;
        }
        juce::String why;
        if (! ok || out.getSize() < 1024) r.error = "Error: the engine could not render the test session (" + juce::String (clips) + " clips placed, " + juce::String (withDevice) + " tracks with an output, " + juce::String (noFile) + " clips with no playable file, file " + juce::String (out.getSize()) + " bytes" + (engineSaid.isNotEmpty() ? "; the engine said: " + engineSaid : juce::String()) + why + ")";
        else r.took = took;
        scratch.reset(); dir.deleteRecursively();
        return r;
    }
    /** Two renders, of half the channels and of all of them: starting a render costs the same fixed time whatever is in
        it (about half a second here), so what one channel costs is the DIFFERENCE between the two, per added channel. */
    inline EngineRun engineRun (te::Engine& engine, int channels = 32, double seconds = 8.0)
    {
        channels = juce::jlimit (2, 256, channels & ~1);
        const auto half = engineRender (engine, channels / 2, seconds); auto all = engineRender (engine, channels, seconds);
        if (half.error.isNotEmpty()) { all.error = half.error; return all; }
        if (all.error.isNotEmpty()) return all;
        all.tookHalf = half.took;
        if (all.took <= half.took) { all.error = "Error: the two runs were too close to tell a channel's cost (" + juce::String (half.took, 2) + " s and " + juce::String (all.took, 2) + " s); try again with nothing else running"; return all; }
        all.perChannelPct = 100.0 * (all.took - half.took) / (all.seconds * (channels / 2));
        return all;
    }

    struct Result { double stripPct = -1, sessionPct = 0, secondsEach = 1.5; juce::StringArray stripParts; EngineRun engine; int engineTracks = 0; int cores = 1, tracks = 0, builtIn = 0, thirdParty = 0, unmeasured = 0; std::vector<std::pair<juce::String, double>> heaviest; juce::String text; };

    /** The report in words. Separate from run() so a test can check the wording against figures it chose itself. */
    inline juce::String describe (const Result& r, te::Edit* open)
    {
        juce::String s;
        if (r.stripPct > 0)
            s << "A standard channel (" << r.stripParts.joinIntoString (" + ") << ") costs " << juce::String (r.stripPct, 2) << " % of one core on this computer.\n"
              << "With " << r.cores << " core(s) for audio and 30 % kept free, the plug-ins alone would allow about " << r.tracks << " such channels (a ceiling - see below).\n";
        else s << "The standard channel's plug-ins are not available in this edition, so no channel count can be worked out.\n";
        if (r.engine.perChannelPct > 0)
        {
            s << "\nThrough the engine: " << r.engine.channels / 2 << " and then " << r.engine.channels << " such channels, each playing a clip from disk, " << juce::String (r.engine.seconds, 0) << " s rendered in "
              << juce::String (r.engine.tookHalf, 2) << " s and " << juce::String (r.engine.took, 2) << " s - each added channel costs about " << juce::String (r.engine.perChannelPct, 2) << " % of one core";
            if (r.stripPct > 0) s << " (" << juce::String (juce::jmax (0.0, r.engine.perChannelPct - r.stripPct), 2) << " % of it the engine's own work: reading, fader, mixing)";
            s << ".\nBy that measure, with 30 % kept free: about " << r.engineTracks << " channels.\n";
            if (r.stripPct > 0 && r.engine.perChannelPct < r.stripPct)
                s << "That cannot be true: a channel played through the engine cannot cost LESS than its own plug-ins do. "
                  << (r.engine.byProcessorTime ? "The render spread its work over threads this test did not separate, so the difference between the two runs is not what one channel costs."
                                               : "This computer would not say how much processor time the program used, so the two runs were timed by the clock on the wall, which cannot see work done on other threads.")
                  << " Go by System Usage while the session plays, not by either figure here.\n";
            else
                s << "Both figures are ceilings from a short offline render on an otherwise quiet machine"
                  << (r.engine.byProcessorTime ? ", timed by the processor time the whole program used" : ", timed by the clock on the wall, which cannot see work done on other threads")
                  << "; expect them to move by a fifth or so from one test to the next. System Usage while the session plays is the truth.\n";
        }
        else if (r.engine.error.isNotEmpty()) s << "\nThe run through the engine did not work (" << r.engine.error << ").\n";
        if (open != nullptr)
        {
            s << "\nThis session: " << r.builtIn << " built-in plug-in(s) switched on add up to " << juce::String (r.sessionPct, 1) << " % of one core ("
              << juce::String (r.sessionPct / juce::jmax (1, r.cores), 1) << " % of the " << r.cores << " core(s)).";
            if (! r.heaviest.empty()) { s << "\nHeaviest kinds in it: "; juce::StringArray h; for (auto& x : r.heaviest) h.add (x.first + " " + juce::String (x.second, 1) + " %"); s << h.joinIntoString (", ") << "."; }
            if (r.thirdParty > 0) s << "\n" << r.thirdParty << " third-party plug-in(s) are NOT in these figures (they are not measured here; System Usage shows their load while the session plays).";
            if (r.unmeasured > 0) s << "\n" << r.unmeasured << " plug-in(s) could not be measured.";
        }
        s << "\n\nMeasured: each plug-in alone, first preset, " << juce::String (r.secondsEach, 1) << " s of a sung vocal, 48 kHz, blocks of 256 samples."
          << "\nWorked out, not measured: the channel count (it assumes tracks spread evenly over the cores and nothing else running). It counts the plug-ins only: the engine's own work on each track (reading audio from disk, faders, meters, sends) is not in it, so the real number is lower. Smaller buffers, higher sample rates and instruments lower it further. Treat it as a ceiling, and System Usage while the session plays as the truth.";
        return s;
    }

    /** Runs the test. open: the session to add up (may be null). */
    inline Result run (te::Engine& engine, te::Edit* open, double secondsEach = 1.5, int engineChannels = 32, double engineSeconds = 8.0)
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
        if (engineChannels > 0) { r.engine = engineRun (engine, engineChannels, engineSeconds); if (r.engine.perChannelPct > 0) r.engineTracks = tracksFor (r.engine.perChannelPct, r.cores); }
        std::sort (r.heaviest.begin(), r.heaviest.end(), [] (auto& a, auto& b) { return a.second > b.second; });
        if (r.heaviest.size() > 5) r.heaviest.resize (5);
        f.deleteFile();

        r.stripParts = stripParts; r.secondsEach = secondsEach;
        r.text = describe (r, open); return r;
    }
}
