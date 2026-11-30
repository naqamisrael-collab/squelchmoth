#pragma once
// Squelchmoth 1.71 - retrospective MIDI record: what you play on a MIDI keyboard is always being remembered, even
// with Record off. Played along with the song, it can be put on a track afterwards exactly where it was played;
// played with the transport stopped, it goes in at the playhead with the timing it had.
//
// RetroBuffer is the model (no devices, no threads to speak of: it is fed times and notes), so the self-test can
// play into it. RetroRecorder is the part that listens to the MIDI keyboards and keeps the clock.

#include <JuceHeader.h>
#include <set>

struct RetroBuffer
{
    struct Ev { double wall = 0; int note = 60; int velocity = 100; bool on = true; };
    struct Anchor { double wall = 0, timeline = 0; bool playing = false; };

    /** The message thread tells the buffer, a few times a second, where the playhead is and whether it is moving. */
    void anchor (double wall, double timelineSeconds, bool playing)
    {
        const juce::ScopedLock sl (lock);
        if (playing && ! lastPlaying) { events.clear(); anchors.clear(); passWasPlayed = true; }     // a new pass: what was played before it is let go
        lastPlaying = playing;
        anchors.push_back ({ wall, timelineSeconds, playing });
        if (anchors.size() > 40000) anchors.erase (anchors.begin(), anchors.begin() + 20000);
    }
    /** A key went down or up (any thread). */
    void note (double wall, int noteNumber, int velocity, bool on)
    {
        const juce::ScopedLock sl (lock);
        if (on && ! lastPlaying && passWasPlayed && ! anyHeldLocked()) { events.clear(); passWasPlayed = false; }   // playing again after the song stopped: a fresh free-time take
        if (on && ! lastPlaying && ! events.empty() && wall - events.back().wall > 8.0 && ! anyHeldLocked()) events.clear();   // a long pause while stopped: start over
        events.push_back ({ wall, noteNumber, velocity, on });
        if (events.size() > 20000) events.erase (events.begin(), events.begin() + 10000);
    }
    void clear() { const juce::ScopedLock sl (lock); events.clear(); }
    int numNotes() const { const juce::ScopedLock sl (lock); int n = 0; for (auto& e : events) if (e.on) ++n; return n; }

    struct Note { double start = 0, length = 0.25; int note = 60, velocity = 100; };
    struct Take { std::vector<Note> notes; bool alongWithPlayback = false; double start = 0, end = 0; };

    /** The remembered notes as times: on the timeline when they were played along with the song, otherwise from zero. */
    Take take() const
    {
        const juce::ScopedLock sl (lock);
        Take t; if (events.empty()) return t;
        t.alongWithPlayback = passWasPlayed;
        const double first = events.front().wall, lastWall = events.back().wall;
        auto when = [&] (double wall)
        {
            if (! t.alongWithPlayback) return wall - first;
            const Anchor* best = nullptr;
            for (auto& a : anchors) { if (a.wall > wall) break; best = &a; }
            if (best == nullptr) return anchors.empty() ? wall - first : anchors.front().timeline;
            return best->playing ? best->timeline + (wall - best->wall) : best->timeline;
        };
        std::vector<std::pair<int, size_t>> open;       // note number -> index in t.notes
        for (auto& e : events)
        {
            if (e.on) { open.push_back ({ e.note, t.notes.size() }); t.notes.push_back ({ when (e.wall), -1.0, e.note, e.velocity }); }
            else for (size_t i = 0; i < open.size(); ++i) if (open[i].first == e.note) { auto& n = t.notes[open[i].second]; n.length = juce::jmax (0.02, when (e.wall) - n.start); open.erase (open.begin() + (long) i); break; }
        }
        const double tail = when (lastWall) + 0.25;
        for (auto& n : t.notes) if (n.length < 0) n.length = juce::jmax (0.05, tail - n.start);      // a key still down: held to just past the last thing played
        if (! t.notes.empty()) { t.start = t.notes.front().start; t.end = t.start; for (auto& n : t.notes) { t.start = juce::jmin (t.start, n.start); t.end = juce::jmax (t.end, n.start + n.length); } }
        return t;
    }

private:
    bool anyHeldLocked() const
    {
        std::multiset<int> held;
        for (auto& e : events) { if (e.on) held.insert (e.note); else if (auto it = held.find (e.note); it != held.end()) held.erase (it); }
        return ! held.empty();
    }
    mutable juce::CriticalSection lock;
    std::vector<Ev> events; std::vector<Anchor> anchors; bool lastPlaying = false, passWasPlayed = false;
};

namespace RetroRecord
{
    /** Puts the remembered notes on a track as a new MIDI clip (one undo step). Returns a sentence; "Error: ..." when nothing was done. */
    inline juce::String commit (RetroBuffer& buffer, te::Edit& edit, te::AudioTrack* track, double playheadSeconds)
    {
        if (track == nullptr) return "Error: select the instrument or MIDI track the notes should go on";
        auto take = buffer.take();
        if (take.notes.empty()) return "Error: nothing has been played on a MIDI keyboard since the last time";
        const double offset = take.alongWithPlayback ? 0.0 : juce::jmax (0.0, playheadSeconds) - take.start;
        const auto start = te::TimePosition::fromSeconds (juce::jmax (0.0, take.start + offset)), end = te::TimePosition::fromSeconds (juce::jmax (0.0, take.end + offset));
        edit.getUndoManager().beginNewTransaction ("Retrospective MIDI record");
        auto clip = track->insertMIDIClip ("Retrospective", { start, end }, nullptr);
        if (clip == nullptr) return "Error: a clip could not be made on " + track->getName();
        auto& ts = edit.tempoSequence; const auto clipStartBeat = ts.toBeats (start);
        for (auto& n : take.notes)
        {
            const auto b0 = ts.toBeats (te::TimePosition::fromSeconds (juce::jmax (0.0, n.start + offset))), b1 = ts.toBeats (te::TimePosition::fromSeconds (juce::jmax (0.0, n.start + n.length + offset)));
            clip->getSequence().addNote (juce::jlimit (0, 127, n.note), te::BeatPosition::fromBeats ((b0 - clipStartBeat).inBeats()), te::BeatDuration::fromBeats (juce::jmax (0.01, (b1 - b0).inBeats())),
                                         juce::jlimit (1, 127, n.velocity), 0, &edit.getUndoManager());
        }
        const int count = (int) take.notes.size();
        buffer.clear();
        return juce::String (count) + " note(s) put on " + track->getName() + (take.alongWithPlayback ? " where they were played along with the song" : " at the playhead, with the timing they were played with")
               + " (" + juce::String (start.inSeconds(), 2) + " to " + juce::String (end.inSeconds(), 2) + " s)";
    }
}

/** Listens to every MIDI keyboard all the time and keeps the buffer's clock. One per app. */
class RetroRecorder : private juce::MidiKeyboardState::Listener, private juce::Timer
{
public:
    std::function<te::Edit*()> edit;
    RetroBuffer buffer;

    RetroRecorder() { startTimerHz (20); }
    ~RetroRecorder() override
    {
        stopTimer();
        if (auto* e = edit ? edit() : nullptr)                    // only keyboards that are still there are told to stop calling
            for (auto in : e->getAllInputDevices())
                if (auto mi = dynamic_cast<te::MidiInputDevice*> (&in->getInputDevice()))
                    if (std::find (attached.begin(), attached.end(), mi) != attached.end()) mi->keyboardState.removeListener (this);
    }

private:
    static double now() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }
    void handleNoteOn (juce::MidiKeyboardState*, int, int note, float vel) override { buffer.note (now(), note, juce::jlimit (1, 127, juce::roundToInt (vel * 127.0f)), true); }
    void handleNoteOff (juce::MidiKeyboardState*, int, int note, float) override    { buffer.note (now(), note, 0, false); }
    void timerCallback() override
    {
        auto* e = edit ? edit() : nullptr;
        if (e == nullptr) return;
        auto& tr = e->getTransport();
        buffer.anchor (now(), tr.getPosition().inSeconds(), tr.isPlaying() && ! tr.isRecording());
        if (++ticks % 40 != 1) return;                         // every two seconds: pick up keyboards that were plugged in since
        std::vector<te::MidiInputDevice*> found;
        for (auto in : e->getAllInputDevices()) if (auto mi = dynamic_cast<te::MidiInputDevice*> (&in->getInputDevice())) found.push_back (mi);
        attached.erase (std::remove_if (attached.begin(), attached.end(), [&found] (auto* mi) { return std::find (found.begin(), found.end(), mi) == found.end(); }), attached.end());   // unplugged since
        for (auto mi : found) if (std::find (attached.begin(), attached.end(), mi) == attached.end()) { mi->keyboardState.addListener (this); attached.push_back (mi); }
    }
    std::vector<te::MidiInputDevice*> attached; int ticks = 0;
};
