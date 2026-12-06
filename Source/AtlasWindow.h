#pragma once
// Squelchmoth 1.98 - the Atlas window: every style record, what it was learnt from, where its sources disagreed,
// and one button that builds a beat from it. Every button goes through the same `atlas` and `build_beat` tools the
// assistant uses, so the window and the assistant cannot drift apart (attachAtlas wires it for the app and the
// self-test alike). A record holds no names, so neither does this window.

#include <JuceHeader.h>
#include "Atlas.h"
#include "WindowArt.h"
#include "Theme.h"

class AtlasContent : public juce::Component, public juce::ListBoxModel
{
public:
    std::function<juce::String (const juce::var&)> runAtlas, runBuild;    // the two tools
    std::function<void()> refreshViews;

    AtlasContent()
    {
        for (auto* c : std::initializer_list<juce::Component*> { &searchEd, &findBtn, &allBtn, &buildBtn, &details })
            addAndMakeVisible (c);
        addAndMakeVisible (list);
        findBtn.setButtonText ("Find the record");
        allBtn.setButtonText ("Show every record");
        buildBtn.setButtonText ("Build a beat from this record");
        searchEd.setTextToShowWhenEmpty ("what you want, in words - 'dark uk drill', 'jazzy pluggnb', 'cowbell drift'", juce::Colours::grey);
        searchEd.setFont (Theme::font (13.0f));
        searchEd.onReturnKey = [this] { find(); };
        details.setMultiLine (true); details.setReadOnly (true); details.setCaretVisible (false);
        details.setFont (Theme::font (12.0f));
        details.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff101116));
        list.setModel (this); list.setRowHeight (30);
        list.setColour (juce::ListBox::backgroundColourId, juce::Colour (0xff0e0f13));
        findBtn.onClick = [this] { find(); };
        allBtn.onClick = [this] { showAll(); };
        buildBtn.onClick = [this] { build(); };
        showAll();
        setSize (940, 620); setWantsKeyboardFocus (true);
    }

    //== the work, also called by the self-test ================================
    /** Every record, in the Atlas's own order. */
    void showAll()
    {
        shown.clear();
        for (auto& r : Atlas::records()) shown.push_back (&r);
        list.updateContent();
        if (! shown.empty()) select (0);
        say (Atlas::count() + ".\nChoose one to read what it holds, or type what you want and press Find.");
    }
    /** The resolver, through the tool: the record these words build. */
    void find()
    {
        const auto want = searchEd.getText().trim();
        if (want.isEmpty()) { showAll(); return; }
        juce::var a (new juce::DynamicObject());
        a.getDynamicObject()->setProperty ("action", "find");
        a.getDynamicObject()->setProperty ("text", want);
        const auto answer = runAtlas ? runAtlas (a) : juce::String ("No Atlas attached.");
        // the tool's answer names the record it chose on its first line; show that record in the list
        if (auto* r = Atlas::find (want))
        {
            shown.clear(); shown.push_back (r);
            for (auto& other : Atlas::records()) if (other.family == r->family && other.id != r->id) shown.push_back (&other);
            list.updateContent(); select (0);
        }
        say (answer);
    }
    /** Builds a beat from the chosen record, through build_beat, exactly as the assistant would. */
    juce::String build()
    {
        auto* r = selected();
        if (r == nullptr) { const juce::String m ("Choose a record in the list first."); say (m); return m; }
        juce::var a (new juce::DynamicObject());
        a.getDynamicObject()->setProperty ("style", r->id);
        const auto answer = runBuild ? runBuild (a) : juce::String ("No builder attached.");
        say (answer);
        if (refreshViews) refreshViews();
        return answer;
    }
    const Atlas::Record* selected() const
    {
        const int row = list.getSelectedRow();
        return row >= 0 && row < (int) shown.size() ? shown[(size_t) row] : nullptr;
    }
    void select (int row)
    {
        list.selectRow (row);
        if (auto* r = selected()) details.setText (Atlas::describe (*r), false);
    }
    void setSearch (const juce::String& s) { searchEd.setText (s, false); }
    int numShown() const { return (int) shown.size(); }
    juce::String message() const { return status; }
    juce::String shownDetails() const { return details.getText(); }

    //== look =================================================================
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff15161b)); WindowArt::draw (g, getLocalBounds(), "atlas", 0.74f);   // the art is dark already; a lighter veil lets the wheels read
        g.setColour (Theme::text()); g.setFont (Theme::font (15.0f));
        g.drawText ("The Atlas - how each style is built, measured and written down", 16, 10, getWidth() - 32, 22, juce::Justification::centredLeft);
        g.setColour (Theme::dim()); g.setFont (Theme::font (11.5f));
        g.drawText ("No artist, producer or product name is kept in here. Name someone to the assistant instead: it looks the "
                    "name up on the web and starts from the nearest record.", 16, 32, getWidth() - 32, 18, juce::Justification::centredLeft);
        // a dark backing under the status line, so it reads over the artwork
        g.setColour (juce::Colour (0xff101116).withAlpha (0.85f)); g.fillRoundedRectangle (statusArea.toFloat(), 4.0f);
        g.setColour (Theme::dim()); g.setFont (Theme::font (11.5f));
        g.drawFittedText (status, statusArea.reduced (8, 4), juce::Justification::topLeft, 3);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (16); r.removeFromTop (44);
        auto top = r.removeFromTop (28);
        searchEd.setBounds (top.removeFromLeft (juce::jmax (220, top.getWidth() / 2))); top.removeFromLeft (8);
        findBtn.setBounds (top.removeFromLeft (130)); top.removeFromLeft (8);
        allBtn.setBounds (top.removeFromLeft (150));
        r.removeFromTop (10);
        auto bottom = r.removeFromBottom (30);
        buildBtn.setBounds (bottom.removeFromLeft (250));
        r.removeFromBottom (8);
        statusArea = r.removeFromBottom (48);
        r.removeFromBottom (8);
        auto left = r.removeFromLeft (juce::jmax (240, r.getWidth() * 2 / 5));
        list.setBounds (left);
        r.removeFromLeft (10);
        details.setBounds (r);
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::returnKey) { build(); return true; }
        if (k.getKeyCode() == 'F' && k.getModifiers().isCommandDown()) { searchEd.grabKeyboardFocus(); return true; }
        return false;
    }

    //== the list =============================================================
    int getNumRows() override { return (int) shown.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (row < 0 || row >= (int) shown.size()) return;
        auto* r = shown[(size_t) row];
        g.fillAll (selected ? Theme::violet().withAlpha (0.35f) : (row % 2 ? Theme::panel2().withAlpha (0.5f) : juce::Colours::transparentBlack));
        g.setColour (Theme::text()); g.setFont (Theme::font (13.0f, true));
        g.drawText (r->id, 8, 2, w - 150, h - 4, juce::Justification::centredLeft);
        g.setColour (Theme::dim()); g.setFont (Theme::font (11.0f));
        g.drawText (juce::String (r->card.bpmLo) + "-" + juce::String (r->card.bpmHi) + (r->card.halfTime ? " half" : ""),
                    w - 140, 2, 90, h - 4, juce::Justification::centredRight);
        g.setColour (r->researched ? Theme::violet() : Theme::dim().withAlpha (0.6f));
        g.drawText (r->researched ? "sourced" : "card", w - 46, 2, 40, h - 4, juce::Justification::centredRight);
    }
    void selectedRowsChanged (int row) override { if (row >= 0) select (row); }
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override { select (row); build(); }

private:
    void say (const juce::String& s) { status = s; repaint(); }

    std::vector<const Atlas::Record*> shown;
    juce::TextEditor searchEd, details;
    juce::TextButton findBtn, allBtn, buildBtn;
    juce::ListBox list;
    juce::String status;
    juce::Rectangle<int> statusArea;
};

/** Connects the window to the session's tools (the app and the self-test both use this). */
template <typename Tools, typename Sess>
void attachAtlas (AtlasContent& c, Tools& tools, Sess& session)
{
    juce::ignoreUnused (session);
    c.runAtlas = [&tools] (const juce::var& a) { return tools.call ("atlas", a).text; };
    c.runBuild = [&tools] (const juce::var& a) { return tools.call ("build_beat", a).text; };
}
