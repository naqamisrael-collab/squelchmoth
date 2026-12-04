#pragma once
// Squelchmoth 1.82 - the diagnostic report: one text file that says what a support question needs - the computer, the
// audio set-up, the engine's load and overload counts, every track with every plug-in on it (whose it is, its format,
// whether it loaded, what it costs right now, how many controls it shows), and every scanned plug-in with the ones the
// scan refused. Help > Save Diagnostic Report... puts it on the Desktop; the assistant reads it with support_report.
//
// What is NOT in it: audio, file paths of the user's recordings, licence keys, chat text. Session, track and plug-in
// names are (they are what a plug-in question is about).

#include <JuceHeader.h>
#include "Guardian.h"
#include <map>

namespace SupportReport
{
    struct Counts { int tracks = 0, plugins = 0, thirdParty = 0, notLoaded = 0, scanned = 0, refused = 0; };

    /** One plug-in's line. */
    inline juce::String pluginLine (te::Plugin& p, Counts& n)
    {
        ++n.plugins;
        juce::String s = "      - " + Signature::displayName (p);
        if (auto* ext = dynamic_cast<te::ExternalPlugin*> (&p))
        {
            ++n.thirdParty;
            const auto& d = ext->desc; auto* inst = ext->getAudioPluginInstance();
            s << "  [third-party " << (d.pluginFormatName.isNotEmpty() ? d.pluginFormatName : juce::String ("format unknown")) << (d.manufacturerName.isNotEmpty() ? ", " + d.manufacturerName : juce::String())
              << (d.version.isNotEmpty() ? ", v" + d.version : juce::String()) << "]";
            if (inst == nullptr)
            {
                ++n.notLoaded;
                s << "  DID NOT LOAD" << (ext->getLoadError().isNotEmpty() ? ": " + ext->getLoadError() : juce::String()) << (ext->isMissing() ? " (not found on this computer)" : "");
            }
            else
                s << "  loaded; own window: " << (inst->hasEditor() ? "yes" : "NO") << "; controls it offers: " << inst->getParameters().size() << ", reachable by the assistant: " << p.getAutomatableParameters().size()
                  << "; delay " << inst->getLatencySamples() << " samples";
        }
        else s << "  [built-in]  controls: " << p.getAutomatableParameters().size();
        s << (p.isEnabled() ? "" : "  (bypassed)") << "  load now: " << juce::String (100.0 * p.getCpuUsage(), 1) << " %" << (p.getWorstBlockShare() > 0.0 ? ", worst single block " + juce::String (juce::roundToInt (100.0 * p.getWorstBlockShare())) + " %" : juce::String());
        return s;
    }

    /** The whole report. perf: the System Usage counters as the tool gives them (may be void); capacity: the capacity test's text (may be empty). */
    inline juce::String text (Session& session, const juce::var& perf, const juce::String& capacity, Counts* countsOut = nullptr)
    {
        Counts n; juce::String s; auto& engine = session.getEngine();
        s << "Squelchmoth " << JUCE_APPLICATION_VERSION_STRING << " diagnostic report, " << juce::Time::getCurrentTime().toString (true, true) << "\n"
          << "In this file: the computer, the audio set-up, engine load, every track's plug-ins and every scanned plug-in. Not in it: audio, the paths of your recordings, licence keys, chat text.\n\n";

        s << "COMPUTER\n  " << juce::SystemStats::getOperatingSystemName() << (juce::SystemStats::isOperatingSystem64Bit() ? " (64-bit)" : "") << "\n  Processor: " << juce::SystemStats::getCpuModel().trim() << ", "
          << juce::SystemStats::getNumPhysicalCpus() << " cores (" << juce::SystemStats::getNumCpus() << " threads), " << juce::SystemStats::getCpuSpeedInMegahertz() << " MHz\n  Memory: "
          << juce::String (juce::SystemStats::getMemorySizeInMegabytes() / 1024.0, 1) << " GB; this app is using " << juce::roundToInt (Perf::processMemoryMB()) << " MB\n\n";

        s << "AUDIO\n";
        if (auto* dev = engine.getDeviceManager().deviceManager.getCurrentAudioDevice())
            s << "  Device: " << dev->getName() << " (" << dev->getTypeName() << ")\n  " << juce::String (dev->getCurrentSampleRate(), 0) << " Hz, buffer " << dev->getCurrentBufferSizeSamples() << " samples ("
              << juce::String (1000.0 * dev->getCurrentBufferSizeSamples() / juce::jmax (1.0, dev->getCurrentSampleRate()), 1) << " ms), outputs " << dev->getActiveOutputChannels().countNumberOfSetBits()
              << ", inputs " << dev->getActiveInputChannels().countNumberOfSetBits() << ", reported output delay " << dev->getOutputLatencyInSamples() << " samples\n";
        else s << "  No audio device is open.\n";
        s << "  Safety Net: " << Guard::net().describe().replaceCharacters ("\n", " ") << "\n";
        s << "  Threads given to audio: " << Prefs::hostProcessors() << (Prefs::hostProcessorsAutomatic() ? " (automatic)" : " (chosen)") << " of " << Prefs::numCpus() << " (" << Prefs::numPhysicalCpus() << " real cores)" << "; CPU limit " << Prefs::cpuUsageLimitPercent() << " %; dynamic plug-in processing " << (Prefs::dynamicPluginProcessing() ? "on" : "off") << "\n\n";

        s << "ENGINE LOAD (System Usage)\n";
        if (auto* o = perf.getDynamicObject()) for (auto& kv : o->getProperties())
        {
            if (auto* arr = kv.value.getArray()) { s << "  " << kv.name.toString().replaceCharacter ('_', ' ') << " (" << arr->size() << "):\n"; for (auto& v : *arr) s << "    " << v.toString() << "\n"; }
            else s << "  " << kv.name.toString().replaceCharacter ('_', ' ') << ": " << kv.value.toString() << "\n";
        }
        else s << "  (counters not available)\n";
        s << "\n";

        s << "SESSION";
        if (session.edit == nullptr) s << "\n  No session is open.\n";
        else
        {
            auto& edit = *session.edit;
            s << "  \"" << session.getFile().getFileNameWithoutExtension() << "\"\n  Tempo " << juce::String (edit.tempoSequence.getTempo (0)->getBpm(), 2) << " BPM, length " << juce::String (edit.getLength().inSeconds(), 1) << " s\n";
            auto list = [&] (te::PluginList& pl) { juce::String out; for (auto p : pl.getPlugins()) { if (dynamic_cast<te::VolumeAndPanPlugin*> (p) != nullptr || dynamic_cast<te::LevelMeterPlugin*> (p) != nullptr) continue; out << pluginLine (*p, n) << "\n"; } return out; };
            for (auto t : te::getAllTracks (edit))
            {
                if (t->isMasterTrack() || t->isTempoTrack() || t->isMarkerTrack() || t->isChordTrack() || t->isArrangerTrack()) continue;
                ++n.tracks; int clips = 0; if (auto* ct = dynamic_cast<te::ClipTrack*> (t)) clips = ct->getClips().size();
                s << "  Track " << n.tracks << "  \"" << t->getName() << "\"" << (dynamic_cast<te::AudioTrack*> (t) != nullptr ? "" : "  (folder / other)") << ", " << clips << " clip(s)" << (t->isMuted (true) ? ", muted" : "") << (t->isFrozen (te::Track::anyFreeze) ? ", frozen" : "") << "\n" << list (t->pluginList);
            }
            s << "  Master\n" << list (edit.getMasterPluginList());
            s << "  " << n.tracks << " track(s), " << n.plugins << " plug-in(s), " << n.thirdParty << " third-party" << (n.notLoaded > 0 ? ", " + juce::String (n.notLoaded) + " DID NOT LOAD" : juce::String()) << "\n";
        }
        s << "\n";

        if (capacity.isNotEmpty()) s << "CAPACITY TEST\n  " << capacity.replace ("\n", "\n  ") << "\n\n";

        s << "SCANNED PLUG-INS\n";
        auto& known = engine.getPluginManager().knownPluginList; auto types = known.getTypes(); std::map<juce::String, int> byFormat;
        std::sort (types.begin(), types.end(), [] (const juce::PluginDescription& a, const juce::PluginDescription& b) { return a.name.compareIgnoreCase (b.name) < 0; });
        for (auto& d : types) { ++byFormat[d.pluginFormatName]; ++n.scanned; }
        s << "  " << n.scanned << " found"; for (auto& kv : byFormat) s << "; " << kv.second << " " << kv.first; s << "\n";
        for (auto& d : types) s << "    " << d.name << "  [" << d.pluginFormatName << ", " << d.manufacturerName << (d.isInstrument ? ", instrument" : "") << ", " << d.numInputChannels << " in / " << d.numOutputChannels << " out]\n";
        auto refused = known.getBlacklistedFiles(); n.refused = refused.size();
        s << "  Refused by the scan (" << n.refused << "): " << (refused.isEmpty() ? juce::String ("none") : juce::String()) << "\n";
        for (auto& f : refused) s << "    " << juce::File::createFileWithoutCheckingPath (f).getFileName() << "\n";
        if (countsOut != nullptr) *countsOut = n;
        return s;
    }

    /** Writes the report on the Desktop (or the given folder) under a dated name. Returns the file, or a non-existent File. */
    inline juce::File save (const juce::String& report, juce::File folder = {})
    {
        if (folder == juce::File()) folder = juce::File::getSpecialLocation (juce::File::userDesktopDirectory);
        if (! folder.isDirectory()) folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
        auto f = folder.getNonexistentChildFile ("Squelchmoth report " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H%M"), ".txt", false);
        return f.replaceWithText (report) ? f : juce::File();
    }
}
