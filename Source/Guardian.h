#pragma once
// Squelchmoth 1.91 - the Safety Net.
//
// On 2026-12-02 a session that was playing lost every one of its eleven tracks. What did it was not found, and this
// is the answer to that whatever it was: Squelchmoth now notices work disappearing and REFUSES TO SAVE OVER IT.
//
// Three parts:
//   1. a pre-image      - before anything that can remove more than one track, a backup of the session is written
//   2. the watch        - a sudden fall in the track count that nothing asked for freezes automatic saving at once,
//                         keeps the backups from being trimmed away, and says so in the Task Manager and the log
//   3. the way back     - the newest backup that still holds the work is named, and one call restores it
//
// Automatic saving is what makes a loss permanent: the empty session goes over the file within two minutes and the
// backups roll past. Freezing both is what actually saves the work; the rest is telling the user.
//
// OURS entirely: the rule for "sudden", the freeze, the wording. Known-answer tested in the self-test.

#include <JuceHeader.h>
#include "Tasks.h"
#include <atomic>
#include <functional>
#include <mutex>

namespace Guard
{
    /** What the watch saw. */
    struct Loss
    {
        bool happened = false;
        int before = 0, after = 0;
        juce::Time when;
        juce::String sessionName, lastCaller, rescueFile;
    };

    class Net
    {
    public:
        static Net& get() { static Net n; return n; }

        //== what the app tells it ============================================
        /** The session now has this many tracks. Call it often; it is cheap. */
        void sawTracks (int n, const juce::String& sessionName)
        {
            std::lock_guard<std::mutex> lk (lock);
            if (sessionName != lastSession) { lastSession = sessionName; known = n; expected = -1; return; }   // a different session: start again
            if (expected >= 0)                                  // a drop was expected (someone asked for it)
            {
                if (n <= known) { known = n; expected = -1; return; }
                expected = -1;
            }
            if (frozen) { known = juce::jmax (known, n); return; }
            const int lost = known - n;
            const bool sudden = known > 0 && (n == 0 ? known >= 1 : lost >= 2);
            if (sudden) { noteLoss (known, n, sessionName); return; }
            known = n;
        }
        /** Someone asked for tracks to go (a tool, a menu, a session change): the next fall is not a fault. */
        void expectLoss (int howMany = 99) { std::lock_guard<std::mutex> lk (lock); expected = juce::jmax (1, howMany); }
        /** Who last asked Squelchmoth to do anything (named in the report). */
        void noteCaller (const juce::String& who) { std::lock_guard<std::mutex> lk (lock); caller = who; }

        //== what the rest of the app asks it ==================================
        bool savingFrozen() const { return frozen.load(); }
        Loss lastLoss() { std::lock_guard<std::mutex> lk (lock); return loss; }
        int knownTracks() { std::lock_guard<std::mutex> lk (lock); return known; }

        /** Lets saving happen again (the user has said the session is as he wants it). */
        void thaw()
        {
            std::lock_guard<std::mutex> lk (lock);
            frozen = false; loss = {}; 
            if (taskId != 0) { Tasks::List::get().end (taskId, "Cleared by the user"); taskId = 0; }
        }

        /** Plain words for the user and for the assistant. */
        juce::String describe()
        {
            std::lock_guard<std::mutex> lk (lock);
            if (! loss.happened) return "Nothing has gone missing. Squelchmoth is watching " + juce::String (known) + " track" + (known == 1 ? "" : "s")
                                        + " in " + (lastSession.isNotEmpty() ? lastSession : juce::String ("this session")) + "; automatic saving is working normally.";
            juce::String s;
            s << "WORK WENT MISSING at " << loss.when.toString (false, true) << ": " << loss.sessionName << " went from "
              << loss.before << " track" << (loss.before == 1 ? "" : "s") << " to " << loss.after
              << ", and nothing had asked for that.\n"
              << "Automatic saving and the trimming of old backups are FROZEN, so the file on disk and every backup still hold the work.\n";
            if (loss.lastCaller.isNotEmpty()) s << "The last thing to ask Squelchmoth for anything was: " << loss.lastCaller << ".\n";
            s << (loss.rescueFile.isNotEmpty() ? "The newest backup with the work in it is:\n  " + loss.rescueFile + "\n"
                                               : "No backup was found - do NOT save, and copy the session file somewhere safe before anything else.\n");
            s << "crash_recovery action rescue opens it. When the session is as you want it, crash_recovery action all_well lets saving carry on.";
            return s;
        }

        /** Where backups are listed, so a rescue file can be named (set by the app at start-up). */
        std::function<juce::StringArray()> backupsNewestFirst;
        /** How many tracks a backup file holds (set by the app). */
        std::function<int (const juce::String&)> tracksInBackup;

    private:
        void noteLoss (int before, int after, const juce::String& sessionName)
        {
            frozen = true;
            loss = {}; loss.happened = true; loss.before = before; loss.after = after;
            loss.when = juce::Time::getCurrentTime(); loss.sessionName = sessionName; loss.lastCaller = caller;
            if (backupsNewestFirst && tracksInBackup)
                for (auto& b : backupsNewestFirst())
                    if (tracksInBackup (b) >= before) { loss.rescueFile = b; break; }
            known = after;
            auto& list = Tasks::List::get();
            if (taskId != 0) list.end (taskId, "Replaced by a newer report");
            taskId = list.begin ("WORK WENT MISSING - saving is frozen (" + juce::String (before) + " tracks -> " + juce::String (after) + ")",
                                 [] { return -1.0f; }, [] { return juce::String ("see crash_recovery action status"); }, false);
            if (onLoss) juce::MessageManager::callAsync ([f = onLoss] { f(); });
        }

        std::mutex lock;
        std::atomic<bool> frozen { false };
        int known = 0, expected = -1, taskId = 0;
        juce::String lastSession, caller;
        Loss loss;

    public:
        std::function<void()> onLoss;      // the app puts a box on the screen
    };

    /** Shorthand used all over the app. */
    inline Net& net() { return Net::get(); }
    inline void expectLoss (int n = 99) { net().expectLoss (n); }
    inline bool frozen() { return net().savingFrozen(); }
}
