#pragma once
// Squelchmoth - where the program is when it stops answering (2.70.6).
//
// A program that freezes writes no crash report: the owner sees a spinning ball and force-quits, and what it was stuck
// in is gone. So a small watcher thread looks, every two seconds, for a sign of life from the window (message) thread.
// When there has been none for twenty seconds it asks that thread for its call stack (a signal the thread answers
// wherever it is) and writes "Last hang report.txt": the stack, the memory watch's two marks, and the trail of what
// was asked. Everything on that path uses fixed buffers and plain file calls, because one way a program freezes is
// with its memory store locked - and then nothing that needs memory can run.
//
// The same stack is added to the "still working" answers of a long call, so the assistant can see what a slow call
// is doing instead of guessing between "a big plug-in loading" and "frozen".

#include <JuceHeader.h>
#include "CrashGuard.h"
#if JUCE_MAC || JUCE_LINUX
 #include <execinfo.h>
 #include <pthread.h>
 #include <signal.h>
 #include <fcntl.h>
 #include <unistd.h>
 #include <ctime>
 #include <cstdio>
 #include <cstring>
 #include <thread>
#endif

namespace HangWatch
{
    inline juce::File reportFile()      { return CrashGuard::folder().getChildFile ("Last hang report.txt"); }

   #if JUCE_MAC || JUCE_LINUX
    struct State
    {
        void* frames[96] {}; std::atomic<int> count { 0 }; std::atomic<bool> taken { false };
        pthread_t windowThread {}; std::atomic<bool> ready { false }, stop { false };
        std::atomic<unsigned int> beat { 0 };
        char path[1200] {};
    };
    inline State& state()               { static State s; return s; }

    inline void onSignal (int)
    {
        auto& s = state();
        if (! pthread_equal (pthread_self(), s.windowThread)) return;
        s.count.store (backtrace (s.frames, 96)); s.taken.store (true);
    }

    inline void put (int fd, const char* text)     { if (text != nullptr) { const auto n = std::strlen (text); if (n > 0) { const auto w = ::write (fd, text, n); (void) w; } } }

    /** Writes the report with plain file calls only. `why` is one line. Returns false where the stack could not be taken. */
    inline bool writeReport (const char* why)
    {
        auto& s = state(); if (! s.ready.load() || s.path[0] == 0) return false;
        static std::atomic<bool> busy { false }; if (busy.exchange (true)) return false;
        s.taken.store (false); s.count.store (0);
        const bool asked = pthread_kill (s.windowThread, SIGUSR2) == 0;
        for (int i = 0; asked && i < 300 && ! s.taken.load(); ++i) usleep (10000);
        const int fd = ::open (s.path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd < 0) { busy.store (false); return false; }
        char line[600];
        std::time_t now = std::time (nullptr); struct tm tmv {}; localtime_r (&now, &tmv); char when[64] {}; std::strftime (when, sizeof (when), "%d %b %Y %H:%M:%S", &tmv);
        std::snprintf (line, sizeof (line), "Squelchmoth %s hang report\n%s\n%s\n\n", JUCE_APPLICATION_VERSION_STRING, when, why); put (fd, line);
        auto& m = CrashGuard::watchMark();
        if (m.checks.load() > 0)
        {
            std::snprintf (line, sizeof (line), "Memory watch: %d checks made.\n  The check running or last run was after: %.200s\n  The last check that was clean was after:  %.200s\n\n", m.checks.load(), m.about, m.passed); put (fd, line);
        }
        put (fd, "Call stack of the window thread (newest first):\n");
        if (s.taken.load() && s.count.load() > 0) backtrace_symbols_fd (s.frames, s.count.load(), fd);
        else put (fd, "  (the window thread did not answer the request for its call stack)\n");
        put (fd, "\nThe last things asked of the program (oldest first):\n");
        auto& t = CrashGuard::trail(); const unsigned int from = (unsigned int) t.next.load (std::memory_order_relaxed);
        for (int k = 0; k < CrashGuard::Trail::lines; ++k)
        {
            const char* l = t.line[(from + (unsigned int) k) % (unsigned int) CrashGuard::Trail::lines];
            if (l[0] != 0) { put (fd, "  "); put (fd, l); put (fd, "\n"); }
        }
        ::close (fd);
        busy.store (false);
        return s.taken.load();
    }

    struct Heart : juce::Timer { void timerCallback() override { state().beat.fetch_add (1, std::memory_order_relaxed); } };

    inline void watcher()
    {
        auto& s = state(); unsigned int last = s.beat.load(); int quiet = 0; bool written = false;
        while (! s.stop.load())
        {
            for (int i = 0; i < 20 && ! s.stop.load(); ++i) usleep (100000);       // two seconds, in steps, so quitting is not held up
            const unsigned int now = s.beat.load();
            if (now != last)
            {
                if (written)
                {   // it came back: say so, so a report of a long but finished job is not read as a freeze
                    const int fd = ::open (s.path, O_WRONLY | O_APPEND);
                    if (fd >= 0) { char line[160]; std::snprintf (line, sizeof (line), "\nThe window thread answered again after about %d s: this was a long job, not a freeze that never ended.\n", quiet * 2); put (fd, line); ::close (fd); }
                }
                last = now; quiet = 0; written = false; continue;
            }
            if (++quiet == 10 && ! written) written = writeReport ("The window thread had not answered for 20 seconds.") || true;
        }
    }
   #endif

    /** Call once at launch on the window thread, after CrashGuard::begin. */
    inline void begin()
    {
       #if JUCE_MAC || JUCE_LINUX
        auto& s = state(); if (s.ready.load() || CrashGuard::folder() == juce::File()) return;
        s.windowThread = pthread_self();
        s.stop.store (false);
        reportFile().getFullPathName().copyToUTF8 (s.path, sizeof (s.path) - 4);
        { void* warm[4]; (void) backtrace (warm, 4); std::time_t now = std::time (nullptr); struct tm tmv {}; localtime_r (&now, &tmv); }      // anything these load, they load now
        struct sigaction sa {}; sa.sa_handler = onSignal; sigemptyset (&sa.sa_mask); sa.sa_flags = SA_RESTART; sigaction (SIGUSR2, &sa, nullptr);
        s.ready.store (true);
        static Heart heart; heart.startTimer (500);
        std::thread (watcher).detach();
       #endif
    }

    inline void end()
    {
       #if JUCE_MAC || JUCE_LINUX
        state().stop.store (true); state().ready.store (false);
       #endif
    }

    /** For a call that is taking long: what the window thread is doing right now, as text (empty where it cannot be told). */
    inline juce::String whereNow (const juce::String& why)
    {
       #if JUCE_MAC || JUCE_LINUX
        if (! state().ready.load()) return {};
        writeReport (why.toRawUTF8());
        return CrashGuard::headAndTail (reportFile().loadFileAsString(), 7000);
       #else
        juce::ignoreUnused (why); return {};
       #endif
    }
}
