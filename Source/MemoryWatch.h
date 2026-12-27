#pragma once
// Squelchmoth - the memory watch (2.70.5).
//
// When the program closes by itself, the crash report shows where damaged memory was FOUND - usually an innocent line,
// long after the damage was DONE. The memory watch finds the doing. Turned on (crash_recovery action memory_watch_on,
// or Setup), the program restarts with the system's stricter memory bookkeeping (on macOS: the quick small-block store
// off, freed memory scribbled over) and then checks the whole heap after every step of a session switch, after every
// tool call, and a few times a second in between. The first check that fails writes "Memory watch report.txt": the
// step it came after, the last step that was still clean, the third-party plug-ins loaded and the trail of what was
// asked. It is a diagnostic: the program runs slower while it is on. It lasts ONE run (2.70.6): the flag is used up
// at the start it causes, so a watched run that freezes or closes is followed by a normal start.
//
// How it starts: a flag file beside the settings. A function that runs before anything else (see Main.cpp) sees the
// flag, sets the environment the system's memory store reads at start-up, and starts the program over in place.

#include <JuceHeader.h>
#include "CrashGuard.h"
#if JUCE_MAC
 #include <malloc/malloc.h>
#endif

namespace MemoryWatch
{
    /** True in a run that was started in watch mode. */
    inline bool on()                    { static const bool v = std::getenv ("SQUELCH_MEMORY_WATCH") != nullptr; return v; }
    inline juce::File flagFile()        { return CrashGuard::folder().getChildFile ("memory-watch.flag"); }
    inline juce::File reportFile()      { return CrashGuard::folder().getChildFile ("Memory watch report.txt"); }
    /** True when the next start will be (or this one is) in watch mode. */
    inline bool armed()                 { return CrashGuard::folder() != juce::File() && flagFile().existsAsFile(); }
    inline bool& restartWanted()        { static bool b = false; return b; }
    inline double& lastCheckMs()        { static double d = 0.0; return d; }
    inline juce::String& lastNamed()    { static juce::String s; return s; }
    inline juce::int64& lastNamedAt()   { static juce::int64 t = 0; return t; }

    inline bool heapOk()
    {
       #if JUCE_MAC
        return malloc_zone_check (nullptr) != 0;      // every zone; with the nano store off this walks the free lists and their checksums
       #else
        // no such check here; the test rig makes one fail on purpose to prove the report is written
        if (const char* t = std::getenv ("SQUELCH_MEMORY_WATCH_FAIL_AT")) return CrashGuard::watchMark().checks.load() < std::atoi (t);
        return true;
       #endif
    }

    /** One check of the whole heap. `step` is what has just been done. */
    inline void check (const juce::String& step, bool named = true)
    {
        if (! on()) return;
        auto& m = CrashGuard::watchMark();
        if (m.damaged.load()) return;
        if (named) { lastNamed() = step; lastNamedAt() = juce::Time::currentTimeMillis(); }
        step.copyToUTF8 (m.about, sizeof (m.about) - 4);      // on disk in the crash report if the check itself stops the program
        m.checks.fetch_add (1);
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        const bool ok = heapOk();
        lastCheckMs() = juce::Time::getMillisecondCounterHiRes() - t0;
        if (ok) { step.copyToUTF8 (m.passed, sizeof (m.passed) - 4); return; }

        m.damaged = true;
        const auto passed = juce::String::fromUTF8 (m.passed);
        CrashGuard::note ("MEMORY DAMAGED. First seen after: " + step);
        juce::String r;
        r << "Squelchmoth " << JUCE_APPLICATION_VERSION_STRING << " memory watch report\n"
          << juce::Time::getCurrentTime().toString (true, true, true, true) << "\n\n"
          << "The program's memory was found damaged.\n"
          << "First seen at the check after:   " << step << "\n"
          << "The last check that was clean:   " << (passed.isEmpty() ? juce::String ("(none yet)") : passed) << "\n"
          << "Checks made this run:            " << m.checks.load() << "\n\n";
        {
            const juce::ScopedLock sl (CrashGuard::listLock());
            if (CrashGuard::thirdPartySeen().isEmpty()) r << "Third-party plug-ins loaded since the program started: none\n";
            else r << "Third-party plug-ins loaded since the program started:\n  " << CrashGuard::thirdPartySeen().joinIntoString ("\n  ") << "\n";
        }
        r << "\nThe last things asked of the program (oldest first):\n" << CrashGuard::trailText();
        reportFile().replaceWithText (r);
    }

    /** Between the named steps: a check a few times a second, so damage done by something that runs later (a plug-in
        let go a moment after its session closed, a timer, a window) is dated to within a fraction of a second. */
    struct Ticker : juce::Timer
    {
        double lastAt = 0.0;
        void timerCallback() override
        {
            const double now = juce::Time::getMillisecondCounterHiRes();
            if (now - lastAt < juce::jmax (240.0, lastCheckMs() * 20.0)) return;      // never more than a twentieth of the time spent checking
            lastAt = now;
            const double since = lastNamedAt() > 0 ? (double) (juce::Time::currentTimeMillis() - lastNamedAt()) / 1000.0 : 0.0;
            check ("nothing asked - " + juce::String (since, 1) + " s after: " + (lastNamed().isEmpty() ? juce::String ("the start") : lastNamed()), false);
        }
    };

    /** Call once at launch, after CrashGuard::begin. */
    inline void begin()
    {
        if (armed() && flagFile().getLastModificationTime() < juce::Time::getCurrentTime() - juce::RelativeTime::hours (24.0))
            flagFile().deleteFile();                  // never left on by accident: after a day the next start is a normal one
        if (! on()) return;
        CrashGuard::note ("memory watch is ON for this run");
        static Ticker ticker; ticker.startTimer (120);
    }

    inline bool arm (bool wanted)
    {
        if (CrashGuard::folder() == juce::File()) return false;
        if (wanted) return flagFile().replaceWithText (juce::Time::getCurrentTime().toString (true, true));
        return ! flagFile().existsAsFile() || flagFile().deleteFile();
    }

    /** Starts the program again a moment after this one has gone (called from the application's shutdown). */
    inline void startAgain()
    {
       #if JUCE_MAC
        const auto app = juce::File::getSpecialLocation (juce::File::currentApplicationFile).getFullPathName();
        // 2.70.8: the new copy must not inherit this run's watch settings ("open" hands the environment on - a restart
        // out of a watched run was a watched run again, whatever had been asked)
        const auto cmd = "(sleep 2; /usr/bin/env -u SQUELCH_MEMORY_WATCH -u MallocNanoZone -u MallocScribble /usr/bin/open -n " + app.quoted ('\'') + ") >/dev/null 2>&1 &";
        (void) std::system (cmd.toRawUTF8());
       #elif JUCE_LINUX
        const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName();
        const auto cmd = "(sleep 2; cd " + juce::File (exe).getParentDirectory().getFullPathName().quoted ('\'') + " && env -u SQUELCH_MEMORY_WATCH " + exe.quoted ('\'') + ") >/dev/null 2>&1 &";
        (void) std::system (cmd.toRawUTF8());
       #endif
    }

    inline juce::String describe()
    {
        juce::String t;
        if (on()) t << "ON for this run: " << CrashGuard::watchMark().checks.load() << " checks made, the last took " << juce::String (lastCheckMs(), 1) << " ms"
                    << (CrashGuard::watchMark().damaged.load() ? "; DAMAGE WAS FOUND - read memory_watch_report_text" : "; no damage found so far");
        else t << "off for this run";
        if (on()) t << (armed() ? "; armed for the next start as well" : "; for this run only - the next start is a normal one");
        else if (armed()) t << "; it will be on after the next start (for that one run)";
       #if ! JUCE_MAC
        if (on()) t << " (on this system the stricter memory store of macOS is not available: the checks run but can find nothing)";
       #endif
        return t;
    }
}
