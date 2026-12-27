#pragma once
// Squelchmoth - crash protection.
//
//  * A small "running" marker is written at launch and removed on a clean quit, so the next launch knows if
//    Squelchmoth did not close normally - and whether it happened while a session was being opened.
//  * If the app does crash, a crash report is written (time, what was happening, the plug-ins that were running
//    on the crashing thread - from Tracktion's crash tracer - and a stack backtrace).
//  * The next launch never walks back into the same crash: a plug-in found on the crashing stack is switched off
//    (it is not loaded, but its settings stay in the session), and a crash while opening a session reopens it
//    in Safe Mode (no third-party plug-ins loaded) so the user can save their work.
//  * Safe Mode can also be chosen by holding Shift while Squelchmoth starts, like Pro Tools.
//  * Plug-ins switched off this way are listed in Setup > Plug-ins Switched Off and can be turned back on.

#include <JuceHeader.h>
#include "Prefs.h"

namespace te = tracktion;

namespace CrashGuard
{
    struct State
    {
        bool crashedLastTime = false;      // the previous run did not quit normally
        bool crashedWhileLoading = false;  // ...and it happened while a session was opening
        juce::String lastPhase;            // what the previous run was doing
        juce::StringArray culprits;        // plug-ins that were running on the crashing thread ("Name (VST3)")
        juce::File report;                 // the crash report, if one was written
        bool safeMode = false;             // third-party plug-ins are not loaded this run
    };

    inline State& state()                       { static State s; return s; }
    inline juce::File& folder()                 { static juce::File f; return f; }
    inline juce::File markerFile()              { return folder().getChildFile ("running.flag"); }
    inline juce::File reportFile()              { return folder().getChildFile ("Last crash report.txt"); }

    //==========================================================================
    // Plug-ins switched off after a crash ("Name (Format)" strings, kept in the settings file)
    inline juce::CriticalSection& listLock()    { static juce::CriticalSection c; return c; }
    inline juce::StringArray& disabledCache()   { static juce::StringArray a; return a; }

    inline juce::StringArray disabledPlugins()
    {
        const juce::ScopedLock sl (listLock());
        return disabledCache();
    }

    inline void loadDisabledList()
    {
        auto a = juce::StringArray::fromLines (Prefs::getString ("pl_disabledAfterCrash"));
        a.removeEmptyStrings();
        const juce::ScopedLock sl (listLock());
        disabledCache() = a;
    }

    inline void setPluginSwitchedOff (const juce::String& debugName, bool off)
    {
        {
            const juce::ScopedLock sl (listLock());
            if (off) disabledCache().addIfNotAlreadyThere (debugName);
            else disabledCache().removeString (debugName);
        }
        Prefs::set ("pl_disabledAfterCrash", disabledPlugins().joinIntoString ("\n"));
    }

    /** "Name (VST3)" -> the identifier Tracktion uses ("VST3-Name..."). */
    inline bool matchesIdentifier (const juce::String& debugName, const juce::String& identifier)
    {
        auto name = debugName.upToLastOccurrenceOf (" (", false, false);
        auto format = debugName.fromLastOccurrenceOf (" (", false, false).upToLastOccurrenceOf (")", false, false);
        return identifier.startsWith (format + "-" + name);
    }

    inline void noteThirdParty (const juce::String& identifier);      // below, with the crash trail

    /** Called by the engine before it loads a third-party plug-in (EngineBehaviour::isPluginDisabled). */
    inline bool isPluginDisabled (const juce::String& identifier)
    {
        noteThirdParty (identifier);
        if (state().safeMode) return true;
        const juce::ScopedLock sl (listLock());
        for (auto& d : disabledCache()) if (matchesIdentifier (d, identifier)) return true;
        return false;
    }

    //==========================================================================
    // 2.70.2: what led up to a crash. A report used to say only which session was last OPENED; a fault in memory shows
    // itself long after it was made, so the report now carries the last things asked of the program (each with its time)
    // and every third-party plug-in loaded since the program started.
    struct Trail { static constexpr int lines = 64, width = 176; char line[lines][width] {}; std::atomic<int> next { 0 }; };
    inline Trail& trail()                       { static Trail t; return t; }
    inline void note (const juce::String& what)
    {
        auto& t = trail();
        const int i = (int) ((unsigned int) t.next.fetch_add (1, std::memory_order_relaxed) % (unsigned int) Trail::lines);
        (juce::Time::getCurrentTime().toString (false, true, true, true) + "  " + what.replaceCharacters ("\r\n", "  ")).copyToUTF8 (t.line[i], (size_t) Trail::width - 4);
    }
    inline juce::String trailText()
    {
        auto& t = trail(); juce::String out;
        const unsigned int from = (unsigned int) t.next.load (std::memory_order_relaxed);
        for (int k = 0; k < Trail::lines; ++k)
        {
            const char* l = t.line[(from + (unsigned int) k) % (unsigned int) Trail::lines];
            if (l[0] != 0) out << "  " << juce::String::fromUTF8 (l) << "\n";
        }
        return out;
    }
    inline juce::StringArray& thirdPartySeen()  { static juce::StringArray a; return a; }
    /** 2.70.6: a long report cut to fit an answer keeps its beginning (what happened, the call stack) AND its end (the newest
        lines of the trail) - cutting only the end threw away exactly the lines that say what was asked last. */
    inline juce::String headAndTail (const juce::String& text, int maxChars)
    {
        if (text.length() <= maxChars) return text;
        const int head = maxChars * 55 / 100, tail = maxChars - head - 60;
        return text.substring (0, head) + "\n  [... " + juce::String (text.length() - head - tail) + " characters left out here ...]\n" + text.substring (text.length() - tail);
    }
    inline void noteThirdParty (const juce::String& identifier)
    {
        const juce::ScopedLock sl (listLock());
        if (thirdPartySeen().size() < 64) thirdPartySeen().addIfNotAlreadyThere (identifier.substring (0, 120));
    }

    // 2.70.5 the memory watch's two marks (MemoryWatch.h): the step whose check is running or ran last, and the last step
    // whose check came back clean. They live here so that a crash report can carry them.
    struct WatchMark { char about[220] {}; char passed[220] {}; std::atomic<int> checks { 0 }; std::atomic<bool> damaged { false }; };
    inline WatchMark& watchMark()               { static WatchMark m; return m; }

    inline void setPhase (const juce::String& phase)
    {
        if (folder() != juce::File()) markerFile().replaceWithText (phase);
        note ("session: " + phase);
    }

    inline void crashHandler (void*)
    {
        // runs inside the crash: keep it short
        juce::String r;
        r << "Squelchmoth " << JUCE_APPLICATION_VERSION_STRING << " crash report\n"
          << juce::Time::getCurrentTime().toString (true, true) << "\n"
          << "Was doing: " << markerFile().loadFileAsString() << "\n";
        auto plugins = te::CrashStackTracer::getCrashedPlugins();
        if (! plugins.isEmpty()) r << "Plug-ins running when it crashed: " << plugins.joinIntoString (" | ") << "\n";
        r << "Thread: " << (juce::MessageManager::existsAndIsCurrentThread() ? juce::String ("the window's (message) thread") : juce::Thread::getCurrentThread() != nullptr ? juce::Thread::getCurrentThread()->getThreadName() : juce::String ("a thread the system or the engine made (the audio device's, or an audio worker)")) << "\n";
        r << "\nBacktrace:\n" << juce::SystemStats::getStackBacktrace();
        reportFile().replaceWithText (r);        // the essentials are on disk before anything below is tried
        if (thirdPartySeen().isEmpty()) r << "\nThird-party plug-ins loaded since the program started: none\n";
        else r << "\nThird-party plug-ins loaded since the program started:\n  " << thirdPartySeen().joinIntoString ("\n  ") << "\n";
        if (watchMark().checks.load() > 0)
            r << "\nMemory watch: " << watchMark().checks.load() << " checks made. The check running or last run was after: " << juce::String::fromUTF8 (watchMark().about)
              << "\n              The last check that was clean was after: " << juce::String::fromUTF8 (watchMark().passed) << "\n";
        r << "\nThe last things asked of the program (oldest first):\n" << trailText();
        reportFile().replaceWithText (r);
    }

    /** Call once at launch, before any session is opened. Returns what happened last time. */
    inline State& begin (const juce::File& settingsFolder, bool shiftHeld)
    {
        folder() = settingsFolder;
        folder().createDirectory();
        auto& s = state();
        loadDisabledList();

        if (markerFile().existsAsFile())
        {
            s.crashedLastTime = true;
            s.lastPhase = markerFile().loadFileAsString().trim();
            s.crashedWhileLoading = s.lastPhase.startsWith ("loading");
            if (reportFile().existsAsFile() && reportFile().getLastModificationTime() >= markerFile().getLastModificationTime() - juce::RelativeTime::seconds (5))
            {
                s.report = reportFile();
                for (auto line : juce::StringArray::fromLines (reportFile().loadFileAsString()))
                    if (line.startsWith ("Plug-ins running when it crashed: "))
                        for (auto p : juce::StringArray::fromTokens (line.fromFirstOccurrenceOf (": ", false, false), "|", ""))
                            if (p.trim().isNotEmpty()) s.culprits.addIfNotAlreadyThere (p.trim());
            }
            // never walk back into the same crash
            for (auto& c : s.culprits) setPluginSwitchedOff (c, true);
            if (s.crashedWhileLoading && s.culprits.isEmpty()) s.safeMode = true;
        }
        if (shiftHeld) s.safeMode = true;

        setPhase ("starting");
        juce::SystemStats::setApplicationCrashHandler (crashHandler);
        return s;
    }

    /** Clean quit: the next launch is normal. */
    inline void end()
    {
        if (folder() != juce::File()) markerFile().deleteFile();
    }

    /** Text for the dialog shown after a crash (empty when nothing needs saying). */
    inline juce::String explanation()
    {
        auto& s = state();
        juce::String t;
        if (s.crashedLastTime)
        {
            t << "Squelchmoth did not close normally last time";
            if (s.crashedWhileLoading) t << ", while it was opening a session";
            t << ".\n\n";
            if (! s.culprits.isEmpty())
                t << "It happened inside the plug-in " << s.culprits.joinIntoString (", ") << ". That plug-in is now switched off "
                     "(its settings are kept) so it cannot crash Squelchmoth again. Turn it back on in Setup > Plug-ins Switched Off "
                     "after updating it from its maker.\n\n";
            else if (s.safeMode)
                t << "Your session was opened in Safe Mode: third-party plug-ins are not loaded (their settings are kept). Save your work, "
                     "then choose Setup > Leave Safe Mode to load them again.\n\n";
            t << "Squelchmoth auto-saves every minute, so at most the last minute of changes can be missing.";
            if (s.report.existsAsFile()) t << "\n\nA crash report was saved: " << s.report.getFullPathName();
        }
        else if (s.safeMode)
            t << "Safe Mode (Shift was held at launch): third-party plug-ins are not loaded this time; their settings are kept. "
                 "Choose Setup > Leave Safe Mode to load them.";
        return t;
    }
}
