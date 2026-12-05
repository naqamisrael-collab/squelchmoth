#pragma once
// Squelchmoth 1.68 - command search: type a few letters of what you want, pick from every command in the menu bar,
// Return runs it. The list is the same menu tree the assistant reads (menu_list), and running goes through the same
// path runner (menu_command), so anything found here is done exactly as its menu item would do it.

#include <JuceHeader.h>
#include "WindowArt.h"

namespace CommandSearch
{
    struct Hit { juce::String path; bool enabled = true, checked = false; int score = 0; };

    /** Every word typed must appear somewhere in the path (any order, any case). Best first: a command whose own name
        starts with the first word, then one with a word starting with it, then the rest; available before greyed out;
        shorter paths before longer. An empty query lists nothing. */
    inline std::vector<Hit> find (const juce::var& tree, const juce::String& query, int most = 60)
    {
        std::vector<Hit> out;
        auto words = juce::StringArray::fromTokens (query.toLowerCase(), " >", ""); words.removeEmptyStrings();
        if (words.isEmpty() || tree.getArray() == nullptr) return out;
        for (auto& v : *tree.getArray())
        {
            Hit h; h.path = v["path"].toString(); h.enabled = (bool) v["enabled"]; h.checked = (bool) v.getProperty ("checked", false);
            const auto low = h.path.toLowerCase(); bool all = true;
            for (auto& w : words) if (! low.contains (w)) { all = false; break; }
            if (! all) continue;
            const auto name = low.fromLastOccurrenceOf (" > ", false, false);
            h.score = name.startsWith (words[0]) ? 0 : (name.contains (" " + words[0]) ? 1 : (name.contains (words[0]) ? 2 : 3));
            out.push_back (h);
        }
        std::stable_sort (out.begin(), out.end(), [] (const Hit& a, const Hit& b)
        {
            if (a.enabled != b.enabled) return a.enabled;
            if (a.score != b.score) return a.score < b.score;
            return a.path.length() < b.path.length();
        });
        if ((int) out.size() > most) out.resize ((size_t) most);
        return out;
    }
}

class CommandSearchContent : public juce::Component, private juce::ListBoxModel
{
public:
    std::function<juce::var()> tree;                               // every menu command: path, enabled, checked
    std::function<juce::String (const juce::String&)> run;         // run one by its path; returns what went wrong, or empty
    std::function<void()> close;                                   // put the window away after a command ran

    CommandSearchContent()
    {
        addAndMakeVisible (box); box.setFont (Theme::font (15.0f)); box.setTextToShowWhenEmpty ("Type what you want to do - e.g. fade, tempo, strip, new track", juce::Colours::grey);
        box.onTextChange = [this] { refresh(); };
        box.onReturnKey = [this] { runSelected(); };
        box.onEscapeKey = [this] { if (close) close(); };
        box.addKeyListener (&keys);
        addAndMakeVisible (list); list.setModel (this); list.setRowHeight (24); list.setColour (juce::ListBox::backgroundColourId, Theme::bg());
        addAndMakeVisible (status); status.setFont (Theme::font (12.0f)); status.setColour (juce::Label::textColourId, Theme::text().withAlpha (0.8f));
        status.setText ("Up / Down choose, Return runs, Esc closes.", juce::dontSendNotification);
        setSize (560, 420);
    }

    void setQuery (const juce::String& q) { box.setText (q, juce::dontSendNotification); refresh(); }
    int numHits() const { return (int) hits.size(); }
    juce::String hitPath (int i) const { return i >= 0 && i < (int) hits.size() ? hits[(size_t) i].path : juce::String(); }
    void select (int i) { list.selectRow (juce::jlimit (0, juce::jmax (0, (int) hits.size() - 1), i)); }

    /** Return: runs the chosen command. Returns what was said (empty when it ran). */
    juce::String runSelected()
    {
        const int i = juce::jmax (0, list.getSelectedRow());
        if (i >= (int) hits.size()) { say ("Nothing to run - type a few letters first."); return "nothing"; }
        auto h = hits[(size_t) i];
        if (! h.enabled) { say (h.path + " is greyed out right now (it needs a selection, or is not available)."); return "greyed"; }
        auto err = run ? run (h.path) : juce::String ("not connected");
        if (err.isNotEmpty()) { say (err); return err; }
        say ("Done: " + h.path);
        if (close) close();
        return {};
    }

    void visibilityChanged() override { if (isShowing()) { box.grabKeyboardFocus(); box.selectAll(); refresh(); } }
    void resized() override
    {
        auto r = getLocalBounds().reduced (8);
        box.setBounds (r.removeFromTop (30)); r.removeFromTop (6);
        status.setBounds (r.removeFromBottom (22));
        list.setBounds (r);
    }
    void paint (juce::Graphics& g) override { g.fillAll (Theme::panel()); WindowArt::draw (g, getLocalBounds(), "search", 0.80f); }

private:
    void refresh()
    {
        hits = CommandSearch::find (tree ? tree() : juce::var(), box.getText());
        list.updateContent(); list.repaint();
        if (! hits.empty()) list.selectRow (0);
        if (box.getText().trim().isNotEmpty()) say (hits.empty() ? "No command with those words." : juce::String ((int) hits.size()) + " command(s). Up / Down choose, Return runs, Esc closes.");
    }
    void say (const juce::String& s) { status.setText (s, juce::dontSendNotification); }

    int getNumRows() override { return (int) hits.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (row < 0 || row >= (int) hits.size()) return;
        auto& hit = hits[(size_t) row];
        g.fillAll (selected ? Theme::violet().withAlpha (0.35f) : (row % 2 ? Theme::panel2() : Theme::bg()));
        const auto name = hit.path.fromLastOccurrenceOf (" > ", false, false), where = hit.path.upToLastOccurrenceOf (" > ", false, false);
        g.setFont (Theme::font (13.0f, true)); g.setColour (Theme::text().withAlpha (hit.enabled ? 1.0f : 0.4f));
        const int nameW = juce::jmin (w - 160, juce::roundToInt (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), name)) + 14);
        g.drawText ((hit.checked ? juce::String::fromUTF8 ("\xe2\x9c\x93 ") : juce::String()) + name, 8, 0, nameW, h, juce::Justification::centredLeft, true);
        g.setFont (Theme::font (11.5f)); g.setColour (Theme::text().withAlpha (hit.enabled ? 0.55f : 0.3f));
        g.drawText (where + (hit.enabled ? "" : "   (greyed out)"), 8 + nameW, 0, w - nameW - 16, h, juce::Justification::centredRight, true);
    }
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override { list.selectRow (row); runSelected(); }

    struct Keys : juce::KeyListener
    {
        Keys (CommandSearchContent& o) : owner (o) {}
        bool keyPressed (const juce::KeyPress& k, juce::Component*) override
        {
            if (k == juce::KeyPress::downKey) { owner.select (owner.list.getSelectedRow() + 1); return true; }
            if (k == juce::KeyPress::upKey)   { owner.select (owner.list.getSelectedRow() - 1); return true; }
            return false;
        }
        CommandSearchContent& owner;
    } keys { *this };

    juce::TextEditor box; juce::ListBox list; juce::Label status;
    std::vector<CommandSearch::Hit> hits;
};
