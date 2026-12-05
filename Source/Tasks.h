#pragma once
// Squelchmoth 1.77 - the Task Manager: every job that runs in the background (stem separation, video export, video
// proxies, downloads, plate casting, reference listening) is entered in ONE list, with how far it is, how long it has
// taken and how it ended. Window > Task Manager shows the list; the assistant reads it with the task_manager tool.
//
// A job enters with begin(), may report with set() or be asked through a 'how far' function, and leaves with end().
// The list is thread-safe; finished jobs are kept (the newest 40) until cleared.

#include <JuceHeader.h>
#include "Theme.h"
#if ! SQ_TASKS_NO_UI
 #include "WindowArt.h"
#endif
#include <functional>
#include <mutex>
#include <thread>
#include <thread>
#include <vector>

namespace Tasks
{
    struct Row
    {
        int id = 0; juce::String name, note, error;
        float progress = 0.0f;             // 0..1; under 0 = cannot be told (shown as "working")
        bool finished = false; double seconds = 0.0;
        bool canStop = false, stopAsked = false, stopped = false;      // 1.78: jobs that can be stopped part-way
    };

    /** Plain words for how long: "8 s", "2 min 05 s", "1 h 03 min". */
    inline juce::String lengthText (double seconds)
    {
        const int s = juce::jmax (0, juce::roundToInt (seconds));
        if (s < 60) return juce::String (s) + " s";
        if (s < 3600) return juce::String (s / 60) + " min " + juce::String (s % 60).paddedLeft ('0', 2) + " s";
        return juce::String (s / 3600) + " h " + juce::String ((s % 3600) / 60).paddedLeft ('0', 2) + " min";
    }
    /** One line for a row, as the window and the tool both say it. */
    inline juce::String stateText (const Row& r)
    {
        if (r.finished && r.stopped) return "Stopped (" + lengthText (r.seconds) + ")";
        if (! r.finished && r.stopAsked) return "Stopping... " + lengthText (r.seconds) + " so far";
        if (r.finished) return (r.error.isNotEmpty() ? "Failed: " + r.error : juce::String ("Done")) + " (" + lengthText (r.seconds) + ")";
        return (r.progress < 0.0f ? juce::String ("Working") : juce::String (juce::roundToInt (100.0f * juce::jlimit (0.0f, 1.0f, r.progress))) + " %") + ", " + lengthText (r.seconds) + " so far"
               + (r.note.isNotEmpty() ? " - " + r.note : juce::String());
    }

    class List
    {
    public:
        static List& get() { static List l; return l; }
        std::function<double()> clock = [] { return juce::Time::getMillisecondCounterHiRes() * 0.001; };   // the self-test sets its own

        /** A job starts. howFar (optional) is asked whenever the list is read; it must be safe to call from any thread. */
        int begin (const juce::String& name, std::function<float()> howFar = {}, std::function<juce::String()> note = {}, bool canStop = false)
        {
            std::lock_guard<std::mutex> lk (lock);
            Item it; it.row.id = ++nextId; it.row.name = name; it.row.canStop = canStop; it.row.progress = howFar ? 0.0f : -1.0f; it.started = clock(); it.howFar = std::move (howFar); it.noteFn = std::move (note);
            items.push_back (std::move (it)); trim();
            return nextId;
        }
        void set (int id, float progress, const juce::String& note = {})
        {
            std::lock_guard<std::mutex> lk (lock);
            if (auto* it = find (id)) if (! it->row.finished) { it->row.progress = progress; if (note.isNotEmpty()) it->row.note = note; }
        }
        /** The job is over; error empty = it worked. */
        void end (int id, const juce::String& error = {})
        {
            std::lock_guard<std::mutex> lk (lock);
            if (auto* it = find (id)) if (! it->row.finished)
            {
                it->row.finished = true; it->row.error = error; it->row.progress = 1.0f; it->row.seconds = clock() - it->started;
                it->row.stopped = it->row.stopAsked && error.isNotEmpty();           // asked to stop and it did not finish: "Stopped", not "Failed"
                it->howFar = {}; it->noteFn = {};               // let go of whatever the functions were holding
            }
        }
        /** Running jobs first (oldest first), then finished ones (newest first). */
        std::vector<Row> rows()
        {
            std::lock_guard<std::mutex> lk (lock);
            std::vector<Row> running, done; const double now = clock();
            for (auto& it : items)
            {
                if (! it.row.finished)
                {
                    it.row.seconds = now - it.started;
                    if (it.howFar) it.row.progress = it.howFar();
                    if (it.noteFn) it.row.note = it.noteFn();
                    running.push_back (it.row);
                }
                else done.insert (done.begin(), it.row);
            }
            running.insert (running.end(), done.begin(), done.end());
            return running;
        }
        /** Asks a running job to stop (it stops at its next safe point). False when it is not running or cannot be stopped. */
        bool askStop (int id)
        {
            std::lock_guard<std::mutex> lk (lock);
            if (auto* it = find (id)) if (! it->row.finished && it->row.canStop) { it->row.stopAsked = true; return true; }
            return false;
        }
        bool stopAsked (int id) { std::lock_guard<std::mutex> lk (lock); if (auto* it = find (id)) return it->row.stopAsked && ! it->row.finished; return false; }
        int numRunning() { std::lock_guard<std::mutex> lk (lock); int n = 0; for (auto& it : items) if (! it.row.finished) ++n; return n; }
        /** Forgets the finished jobs; returns how many. */
        int clearFinished()
        {
            std::lock_guard<std::mutex> lk (lock);
            const auto before = items.size();
            items.erase (std::remove_if (items.begin(), items.end(), [] (const Item& i) { return i.row.finished; }), items.end());
            return (int) (before - items.size());
        }

    private:
        struct Item { Row row; double started = 0; std::function<float()> howFar; std::function<juce::String()> noteFn; };
        Item* find (int id) { for (auto& it : items) if (it.row.id == id) return &it; return nullptr; }
        void trim()                                              // keep every running job and the newest 40 finished ones
        {
            int finished = 0; for (auto& it : items) if (it.row.finished) ++finished;
            for (auto i = items.begin(); i != items.end() && finished > 40;) { if (i->row.finished) { i = items.erase (i); --finished; } else ++i; }
        }
        std::mutex lock; std::vector<Item> items; int nextId = 0;
    };

    /** The job the calling thread is working for (set by Current on the worker's own thread), so that code deep inside
        a job - a download loop, a helper program being waited on - can ask "was I told to stop?" without being handed the id. */
    inline int& currentId() { thread_local int id = 0; return id; }
    struct Current { Current (int id) : before (currentId()) { currentId() = id; } ~Current() { currentId() = before; } int before; };
    inline bool stopAsked() { const int id = currentId(); return id != 0 && List::get().stopAsked (id); }

    /** The whole list as text (what the tool answers and the window's status line is built from). */
    inline juce::String describe()
    {
        auto rows = List::get().rows();
        if (rows.empty()) return "No background tasks: nothing is running and nothing has run since the list was last cleared.";
        int running = 0; for (auto& r : rows) if (! r.finished) ++running;
        juce::String s = juce::String (running) + " running, " + juce::String ((int) rows.size() - running) + " finished.\n";
        for (auto& r : rows) s << (r.finished ? "  - " : "  > ") << "[" << r.id << "] " << r.name << ": " << stateText (r) << (! r.finished && r.canStop && ! r.stopAsked ? "  (can be stopped)" : "") << "\n";
        return s.trimEnd();
    }
}

#if ! SQ_TASKS_NO_UI
class TaskManagerContent : public juce::Component, private juce::Timer
{
public:
    TaskManagerContent()
    {
        addAndMakeVisible (clear); clear.setButtonText ("Clear finished");
        clear.onClick = [this] { Tasks::List::get().clearFinished(); refresh(); };
        addAndMakeVisible (status); status.setFont (Theme::font (12.0f)); status.setColour (juce::Label::textColourId, Theme::text().withAlpha (0.8f));
        setWantsKeyboardFocus (true);
        setSize (560, 340); refresh(); startTimerHz (4);
    }
    void refresh()
    {
        rows = Tasks::List::get().rows();
        int running = 0; for (auto& r : rows) if (! r.finished) ++running;
        status.setText (rows.empty() ? juce::String ("Nothing is running in the background.") : juce::String (running) + " running, " + juce::String ((int) rows.size() - running) + " finished.   S stops the oldest running job; Delete clears the finished ones.", juce::dontSendNotification);
        repaint();
    }
    int numRows() const { return (int) rows.size(); }
    /** Stops the oldest running job that can be stopped (the S key). Returns its id, or 0. */
    int stopFirst() { for (auto& r : rows) if (! r.finished && r.canStop && ! r.stopAsked && Tasks::List::get().askStop (r.id)) { refresh(); return r.id; } return 0; }
    juce::Rectangle<int> stopArea (int rowIndex) const { auto area = getLocalBounds().reduced (8).withTrimmedBottom (32); return { area.getRight() - 70, area.getY() + rowIndex * 38 + 6, 60, 22 }; }
    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < (int) rows.size(); ++i)
            if (! rows[(size_t) i].finished && rows[(size_t) i].canStop && stopArea (i).contains (e.getPosition())) { Tasks::List::get().askStop (rows[(size_t) i].id); refresh(); return; }
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) { clear.triggerClick(); return true; }
        if (k.getKeyCode() == 'S' && ! k.getModifiers().isAnyModifierKeyDown()) { stopFirst(); return true; }
        return false;
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (8); auto bottom = r.removeFromBottom (26);
        clear.setBounds (bottom.removeFromRight (120)); status.setBounds (bottom);
    }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (Theme::panel()); WindowArt::draw (g, getLocalBounds(), "tasks", rows.empty() ? 0.55f : 0.74f);
        auto area = getLocalBounds().reduced (8).withTrimmedBottom (32);
        if (rows.empty()) { g.setColour (Theme::text().withAlpha (0.85f)); g.setFont (Theme::font (13.0f)); g.drawFittedText ("Separations, video exports, proxies, downloads and plate casts show here while they run.", area, juce::Justification::centred, 2); return; }
        const int rowH = 38; int y = area.getY(), index = -1;
        for (auto& r : rows)
        {
            ++index;
            if (y + rowH > area.getBottom()) break;
            juce::Rectangle<int> row (area.getX(), y, area.getWidth(), rowH - 4);
            g.setColour (Theme::panel2().withAlpha (0.88f)); g.fillRoundedRectangle (row.toFloat(), 4.0f);
            const bool failed = r.finished && r.error.isNotEmpty();
            if (! r.finished || failed)
            {
                const float frac = failed ? 1.0f : (r.progress < 0.0f ? 1.0f : juce::jlimit (0.0f, 1.0f, r.progress));
                g.setColour ((failed ? juce::Colours::red : (r.progress < 0.0f ? Theme::violet() : Theme::mint())).withAlpha (failed ? 0.22f : 0.30f));
                g.fillRoundedRectangle (row.toFloat().withWidth (juce::jmax (4.0f, frac * (float) row.getWidth())), 4.0f);
            }
            g.setColour (Theme::text()); g.setFont (Theme::font (13.0f, true));
            g.drawText (r.name, row.reduced (10, 0).removeFromTop (19), juce::Justification::centredLeft, true);
            g.setColour (Theme::text().withAlpha (failed ? 0.95f : 0.65f)); g.setFont (Theme::font (11.5f));
            g.drawText (Tasks::stateText (r), row.reduced (10, 0).removeFromBottom (17), juce::Justification::centredLeft, true);
            if (! r.finished && r.canStop && ! r.stopAsked)
            {
                const auto b = stopArea (index).toFloat();
                g.setColour (Theme::bg().withAlpha (0.85f)); g.fillRoundedRectangle (b, 4.0f);
                g.setColour (Theme::text()); g.drawRoundedRectangle (b, 4.0f, 1.0f); g.setFont (Theme::font (12.0f, true)); g.drawText ("Stop", b, juce::Justification::centred);
            }
            y += rowH;
        }
    }
private:
    void timerCallback() override { if (isShowing()) refresh(); }
    std::vector<Tasks::Row> rows; juce::TextButton clear; juce::Label status;
};
#endif
