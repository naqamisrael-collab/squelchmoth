#pragma once
// Squelchmoth 1.67 - the MIDI Event List: the notes of the selected MIDI clip as rows of numbers (where, which
// note, how hard, how long), each one typed over to change it. Insert adds a note at the playhead, Delete removes
// the selected rows. The model (EventList::rows / setField / insert / remove) is plain functions on the clip, shared
// by the window and the self-test; every change goes through the session's undo.

#include <JuceHeader.h>

namespace EventList
{
    struct Row { te::MidiNote* note = nullptr; double startBeat = 0, lengthBeats = 0; int pitch = 60, velocity = 100; };

    inline std::vector<Row> rows (te::MidiClip& mc)
    {
        std::vector<Row> out;
        for (auto n : mc.getSequence().getNotes())
            out.push_back ({ n, n->getStartBeat().inBeats(), n->getLengthBeats().inBeats(), n->getNoteNumber(), n->getVelocity() });
        std::stable_sort (out.begin(), out.end(), [] (const Row& a, const Row& b) { return a.startBeat < b.startBeat || (a.startBeat == b.startBeat && a.pitch < b.pitch); });
        return out;
    }

    inline juce::String noteName (int pitch) { return juce::MidiMessage::getMidiNoteName (pitch, true, true, 4); }

    /** "C4", "f#2", "Bb3" or a number 0-127 (C4 = 60, the same reading the assistant's tools use). -1: not a note. */
    inline int parseNote (juce::String s)
    {
        s = s.trim().toUpperCase();
        if (s.isEmpty()) return -1;
        if (s.containsOnly ("0123456789")) { const int v = s.getIntValue(); return v <= 127 ? v : -1; }
        static const int base[] = { 9, 11, 0, 2, 4, 5, 7 };           // A B C D E F G
        const auto letter = s[0];
        if (letter < 'A' || letter > 'G') return -1;
        int semis = base[letter - 'A']; auto rest = s.substring (1);
        if (rest.startsWith ("#")) { ++semis; rest = rest.substring (1); }
        else if (rest.startsWith ("B") && rest.length() > 1) { --semis; rest = rest.substring (1); }
        if (rest.isEmpty() || ! rest.removeCharacters ("-").containsOnly ("0123456789")) return -1;
        const int v = (rest.getIntValue() + 1) * 12 + semis;
        return v >= 0 && v <= 127 ? v : -1;
    }

    enum Column { colPosition = 1, colBeat, colNote, colVelocity, colLength };

    /** Types a new value into one field of a note. Returns what was wrong, or empty. */
    inline juce::String setField (te::MidiClip& mc, te::MidiNote& n, int column, const juce::String& text)
    {
        auto* um = &mc.edit.getUndoManager();
        if (column == colBeat)
        {
            const double b = text.getDoubleValue();
            if (! text.trim().containsOnly ("0123456789.") || b < 0.0 || b > 100000.0) return "Beat is a number from 0 (the clip's start), e.g. 2.5";
            n.setStartAndLength (te::BeatPosition::fromBeats (b), n.getLengthBeats(), um);
        }
        else if (column == colNote)
        {
            const int p = parseNote (text);
            if (p < 0) return "Note is a name like C4, F#2 or Bb3, or a number 0-127";
            n.setNoteNumber (p, um);
        }
        else if (column == colVelocity)
        {
            const int v = text.trim().getIntValue();
            if (! text.trim().containsOnly ("0123456789") || v < 1 || v > 127) return "Velocity is 1 to 127";
            n.setVelocity (v, um);
        }
        else if (column == colLength)
        {
            const double l = text.getDoubleValue();
            if (! text.trim().containsOnly ("0123456789.") || l < 0.001 || l > 100000.0) return "Length is in beats, above 0, e.g. 0.5";
            n.setStartAndLength (n.getStartBeat(), te::BeatDuration::fromBeats (l), um);
        }
        else return "That column cannot be typed into";
        return {};
    }

    inline te::MidiNote* insert (te::MidiClip& mc, double startBeat, int pitch = 60, int velocity = 100, double lengthBeats = 1.0)
    {
        return mc.getSequence().addNote (juce::jlimit (0, 127, pitch), te::BeatPosition::fromBeats (juce::jmax (0.0, startBeat)), te::BeatDuration::fromBeats (juce::jmax (0.001, lengthBeats)),
                                         juce::jlimit (1, 127, velocity), 0, &mc.edit.getUndoManager());
    }

    inline void remove (te::MidiClip& mc, te::MidiNote& n) { mc.getSequence().removeNote (n, &mc.edit.getUndoManager()); }
}

//==============================================================================
class EventListContent : public juce::Component, private juce::TableListBoxModel, private juce::Timer
{
public:
    std::function<te::MidiClip*()> currentClip;                    // the MIDI clip to show (the selected one), or nullptr
    std::function<juce::String (double)> describeBeat;             // a beat inside the clip -> where that is in the session ("3|2|480")
    std::function<double()> playheadBeatInClip;                    // where Insert puts a new note

    EventListContent()
    {
        addAndMakeVisible (table); table.setModel (this); table.setMultipleSelectionEnabled (true); table.setRowHeight (22);
        table.setColour (juce::ListBox::backgroundColourId, Theme::bg());
        auto& h = table.getHeader();
        h.setColour (juce::TableHeaderComponent::backgroundColourId, Theme::panel2()); h.setColour (juce::TableHeaderComponent::textColourId, Theme::text());
        h.setColour (juce::TableHeaderComponent::outlineColourId, Theme::bg()); h.setColour (juce::TableHeaderComponent::highlightColourId, Theme::violet().withAlpha (0.3f));
        h.addColumn ("Position", EventList::colPosition, 120, 80, 300, juce::TableHeaderComponent::notSortable);
        h.addColumn ("Beat in clip", EventList::colBeat, 90, 60, 200, juce::TableHeaderComponent::notSortable);
        h.addColumn ("Note", EventList::colNote, 70, 50, 160, juce::TableHeaderComponent::notSortable);
        h.addColumn ("Velocity", EventList::colVelocity, 70, 50, 160, juce::TableHeaderComponent::notSortable);
        h.addColumn ("Length (beats)", EventList::colLength, 100, 60, 200, juce::TableHeaderComponent::notSortable);
        for (auto* b : { &insertBtn, &deleteBtn }) addAndMakeVisible (*b);
        insertBtn.setButtonText ("Insert note"); deleteBtn.setButtonText ("Delete selected");
        insertBtn.setTooltip ("A new note (C4, velocity 100, one beat) at the playhead - then type over its numbers"); deleteBtn.setTooltip ("Removes the selected rows (Delete key)");
        insertBtn.onClick = [this] { insertNote(); }; deleteBtn.onClick = [this] { deleteSelected(); };
        addAndMakeVisible (status); status.setFont (Theme::font (12.0f)); status.setColour (juce::Label::textColourId, Theme::text().withAlpha (0.8f));
        setWantsKeyboardFocus (true);
        setSize (500, 520);
        startTimerHz (3);
    }

    void refresh()
    {
        auto mc = currentClip ? currentClip() : nullptr;
        list = mc != nullptr ? EventList::rows (*mc) : std::vector<EventList::Row>();
        table.updateContent(); table.repaint();
        if (mc == nullptr) status.setText ("Select a MIDI clip in the Edit window to see its notes here.", juce::dontSendNotification);
        else if (! complaint.isNotEmpty()) status.setText ("'" + mc->getName() + "': " + juce::String ((int) list.size()) + " note(s). Double-click a number to change it.", juce::dontSendNotification);
    }

    int numRows() const { return (int) list.size(); }
    juce::String cellText (int row, int column) const
    {
        if (row < 0 || row >= (int) list.size()) return {};
        auto& r = list[(size_t) row];
        switch (column)
        {
            case EventList::colPosition: return describeBeat ? describeBeat (r.startBeat) : juce::String (r.startBeat, 3);
            case EventList::colBeat:     return juce::String (r.startBeat, 3);
            case EventList::colNote:     return EventList::noteName (r.pitch);
            case EventList::colVelocity: return juce::String (r.velocity);
            case EventList::colLength:   return juce::String (r.lengthBeats, 3);
            default: break;
        }
        return {};
    }
    /** What typing into a cell does (the window's editing path; also used by the self-test). */
    juce::String typeInto (int row, int column, const juce::String& text)
    {
        auto mc = currentClip ? currentClip() : nullptr;
        if (mc == nullptr || row < 0 || row >= (int) list.size()) return "No note there";
        mc->edit.getUndoManager().beginNewTransaction ("Event List: change note");      // each typed change is its own undo step
        complaint = EventList::setField (*mc, *list[(size_t) row].note, column, text);
        if (complaint.isNotEmpty()) status.setText (complaint, juce::dontSendNotification);
        refresh();
        return complaint;
    }
    void insertNote()
    {
        if (auto mc = currentClip ? currentClip() : nullptr) { mc->edit.getUndoManager().beginNewTransaction ("Event List: insert note"); EventList::insert (*mc, playheadBeatInClip ? playheadBeatInClip() : 0.0); complaint = {}; refresh(); }
    }
    void deleteSelected()
    {
        auto mc = currentClip ? currentClip() : nullptr; if (mc == nullptr) return;
        std::vector<te::MidiNote*> gone;
        for (int i = 0; i < table.getNumSelectedRows(); ++i) { const int r = table.getSelectedRow (i); if (r >= 0 && r < (int) list.size()) gone.push_back (list[(size_t) r].note); }
        if (gone.empty()) return;
        mc->edit.getUndoManager().beginNewTransaction ("Event List: delete notes");
        for (auto n : gone) EventList::remove (*mc, *n);
        table.deselectAllRows(); complaint = {}; refresh();
    }
    void selectRow (int row) { table.selectRow (row); }

    void resized() override
    {
        auto r = getLocalBounds().reduced (8);
        auto top = r.removeFromTop (28); insertBtn.setBounds (top.removeFromLeft (110)); top.removeFromLeft (8); deleteBtn.setBounds (top.removeFromLeft (130));
        status.setBounds (r.removeFromBottom (22)); r.removeFromTop (6);
        table.setBounds (r);
    }
    void paint (juce::Graphics& g) override { g.fillAll (Theme::panel()); }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) { deleteSelected(); return true; }
        return false;
    }

private:
    int getNumRows() override { return (int) list.size(); }
    void paintRowBackground (juce::Graphics& g, int row, int, int, bool selected) override
    { g.fillAll (selected ? Theme::violet().withAlpha (0.35f) : (row % 2 ? Theme::panel2() : Theme::bg())); }
    void paintCell (juce::Graphics& g, int row, int column, int w, int h, bool) override
    {
        if (column != EventList::colPosition) return;                      // the other columns are editable labels
        g.setColour (Theme::text()); g.setFont (Theme::font (12.5f));
        g.drawText (cellText (row, column), 6, 0, w - 8, h, juce::Justification::centredLeft, true);
    }
    struct Cell : juce::Label
    {
        Cell (EventListContent& o) : owner (o)
        {
            setEditable (false, true, false); setFont (Theme::font (12.5f)); setColour (juce::Label::textColourId, Theme::text());
            onTextChange = [this] { owner.typeInto (row, column, getText()); };
        }
        void mouseDown (const juce::MouseEvent& e) override { owner.table.selectRowsBasedOnModifierKeys (row, e.mods, false); juce::Label::mouseDown (e); }
        EventListContent& owner; int row = 0, column = 0;
    };
    juce::Component* refreshComponentForCell (int row, int column, bool, juce::Component* existing) override
    {
        if (column == EventList::colPosition) { delete existing; return nullptr; }
        auto* c = dynamic_cast<Cell*> (existing); if (c == nullptr) { delete existing; c = new Cell (*this); }
        c->row = row; c->column = column; c->setText (cellText (row, column), juce::dontSendNotification);
        return c;
    }
    void deleteKeyPressed (int) override { deleteSelected(); }
    void timerCallback() override
    {
        // follow the selection and outside edits (the piano roll, the assistant, undo) without redrawing while a cell is being typed in
        if (auto* f = juce::Component::getCurrentlyFocusedComponent(); f != nullptr && dynamic_cast<juce::TextEditor*> (f) != nullptr && isParentOf (f)) return;
        auto mc = currentClip ? currentClip() : nullptr;
        juce::int64 sig = mc != nullptr ? (juce::int64) mc->itemID.getRawID() : 0;
        if (mc != nullptr) for (auto& r : EventList::rows (*mc)) sig = sig * 31 + (juce::int64) (r.startBeat * 960.0) + r.pitch * 7 + r.velocity * 3 + (juce::int64) (r.lengthBeats * 960.0);
        if (sig != lastSig) { lastSig = sig; complaint = {}; refresh(); }
    }

    juce::TableListBox table; juce::TextButton insertBtn, deleteBtn; juce::Label status;
    std::vector<EventList::Row> list; juce::String complaint; juce::int64 lastSig = -1;
};

/** Wires the list to the session: the first selected MIDI clip, bar | beat positions, and the playhead for Insert.
    The app and the self-test both use this. */
template <typename Sess, typename State>
void attachEventList (EventListContent& c, Sess& session, State& state)
{
    c.currentClip = [&state] () -> te::MidiClip*
    {
        for (auto& cl : state.selectedClips) if (auto mc = dynamic_cast<te::MidiClip*> (cl.get())) return mc;
        return dynamic_cast<te::MidiClip*> (state.selectedClip.get());
    };
    c.describeBeat = [&c, &session] (double beat) -> juce::String
    {
        auto mc = c.currentClip(); if (mc == nullptr || session.edit == nullptr) return {};
        auto at = session.edit->tempoSequence.toTime (mc->getStartBeat() + te::BeatDuration::fromBeats (beat) - mc->getOffsetInBeats());
        return session.barsBeatsString (at);
    };
    c.playheadBeatInClip = [&c, &session] () -> double
    {
        auto mc = c.currentClip(); if (mc == nullptr || session.edit == nullptr) return 0.0;
        auto& ts = session.edit->tempoSequence;
        return juce::jmax (0.0, (ts.toBeats (session.edit->getTransport().getPosition()) - mc->getStartBeat() + mc->getOffsetInBeats()).inBeats());
    };
    c.refresh();
}
