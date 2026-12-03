#pragma once
// Squelchmoth 1.90 - the Reference Library window: his own music, measured, searched and sampled without typing a
// word to the assistant. Every button goes through the same `library` and `sample` tools the assistant uses, so the
// window and the assistant can never drift apart (attachLibrary wires it for the app and the self-test alike).

#include <JuceHeader.h>
#include "RefLibrary.h"
#include "WindowArt.h"
#include "Theme.h"

class LibraryContent : public juce::Component, public juce::ListBoxModel, private juce::Timer
{
public:
    std::function<juce::String (const juce::var&)> runLibrary, runSample;   // the two tools
    std::function<void()> refreshViews;

    LibraryContent()
    {
        for (auto* c : std::initializer_list<juce::Component*> { &addBtn, &scanBtn, &removeBtn, &searchEd, &bpmEd, &keyEd, &findBtn,
                                                                 &barsBox, &partBox, &fitBox, &takeBtn, &chopBtn, &status })
            addAndMakeVisible (c);
        addAndMakeVisible (list);
        addBtn.setButtonText ("Add a folder..."); scanBtn.setButtonText ("Listen to what is new"); removeBtn.setButtonText ("Stop watching");
        findBtn.setButtonText ("Find"); takeBtn.setButtonText ("Take the sample"); chopBtn.setButtonText ("Take and chop into 8");
        searchEd.setTextToShowWhenEmpty ("words in the name or folder", juce::Colours::grey);
        bpmEd.setTextToShowWhenEmpty ("tempo", juce::Colours::grey);
        keyEd.setTextToShowWhenEmpty ("key (F#m)", juce::Colours::grey);
        for (auto* e : { &searchEd, &bpmEd, &keyEd }) { e->setFont (Theme::font (13.0f)); e->onReturnKey = [this] { find(); }; }
        int id = 1; for (int b : { 1, 2, 4, 8, 16 }) barsBox.addItem (juce::String (b) + (b == 1 ? " bar" : " bars"), id++);
        barsBox.setSelectedId (3, juce::dontSendNotification);
        barsBox.setTooltip ("How much to take, counted in the SOURCE's own bars.");
        id = 1; for (auto p : { "the whole mix", "vocals", "drums", "bass", "other", "instrumental", "acapella" }) partBox.addItem (p, id++);
        partBox.setSelectedId (1, juce::dontSendNotification);
        partBox.setTooltip ("Take one part only: Prism Split separates that stretch before the sample is made.");
        id = 1; for (auto f : { "fit the tempo", "fit tempo and key", "leave it alone" }) fitBox.addItem (f, id++);
        fitBox.setSelectedId (1, juce::dontSendNotification);
        status.setMultiLine (true); status.setReadOnly (true); status.setCaretVisible (false); status.setFont (Theme::font (12.0f));
        status.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff101116));
        list.setModel (this); list.setRowHeight (34); list.setColour (juce::ListBox::backgroundColourId, juce::Colour (0xff0e0f13));
        addBtn.onClick = [this] { chooseFolder(); };
        scanBtn.onClick = [this] { say (ask ("scan")); startTimerHz (2); };
        removeBtn.onClick = [this] { stopWatching(); };
        findBtn.onClick = [this] { find(); };
        takeBtn.onClick = [this] { take (0); };
        chopBtn.onClick = [this] { take (8); };
        setSize (900, 580); setWantsKeyboardFocus (true);
        refresh();
    }
    ~LibraryContent() override { stopTimer(); }

    //== the work, also called by the self-test =================================
    void refresh()
    {
        auto& idx = RefLib::Index::get();
        folders = idx.folders();
        measured = idx.numAnalysed(); known = idx.size();
        if (hits.empty() && measured > 0) find();
        repaint();
    }
    void find()
    {
        juce::var a (new juce::DynamicObject());
        auto* o = a.getDynamicObject();
        o->setProperty ("action", "find");
        if (searchEd.getText().trim().isNotEmpty()) o->setProperty ("text", searchEd.getText().trim());
        if (bpmEd.getText().getDoubleValue() > 0) o->setProperty ("bpm", bpmEd.getText().getDoubleValue());
        if (keyEd.getText().trim().isNotEmpty()) o->setProperty ("key", keyEd.getText().trim());
        o->setProperty ("limit", 60);
        // the window shows the entries themselves, so it reads the index directly and uses the tool only to be told off
        RefLib::Query q;
        q.text = searchEd.getText().trim();
        q.bpm = bpmEd.getText().getDoubleValue();
        if (keyEd.getText().trim().isNotEmpty())
        {
            int root = 0; bool minor = false;
            if (! RefLib::parseKey (keyEd.getText().trim(), root, minor)) { say ("'" + keyEd.getText().trim() + "' is not a key. Write it like F#m, Bb or 'C minor'."); return; }
            q.haveKey = true; q.keyRoot = root; q.minor = minor; q.keyMinorGiven = true;
        }
        q.limit = 60;
        hits = RefLib::search (RefLib::Index::get().all(), q);
        list.updateContent(); list.repaint();
        say (hits.empty() ? (measured == 0 ? "Nothing has been measured yet. Add a folder of your music, then press 'Listen to what is new'."
                                           : "Nothing in the library matches that.")
                          : juce::String ((int) hits.size()) + " of " + juce::String (measured) + " measured files. Choose one, then take a sample.");
    }
    /** Takes a sample of the chosen file. chop 0 = one piece. */
    juce::String take (int chop)
    {
        const int row = list.getSelectedRow();
        if (row < 0 || row >= (int) hits.size()) { const juce::String m ("Choose a file in the list first."); say (m); return m; }
        const auto& e = hits[(size_t) row].entry;
        juce::var a (new juce::DynamicObject());
        auto* o = a.getDynamicObject();
        o->setProperty ("path", e.path);
        o->setProperty ("start_bar", juce::jmax (1, startBar));
        o->setProperty ("bars", barsBox.getText().getIntValue());
        const auto part = partBox.getText();
        if (part != "the whole mix") o->setProperty ("part", part);
        o->setProperty ("fit_tempo", fitBox.getSelectedId() != 3);
        o->setProperty ("fit_key", fitBox.getSelectedId() == 2);
        if (chop > 0) o->setProperty ("chop", chop);
        o->setProperty ("to", "track");
        const auto answer = runSample ? runSample (a) : juce::String ("No sampler attached.");
        say (answer);
        if (refreshViews) refreshViews();
        return answer;
    }
    void setStartBar (int b) { startBar = juce::jmax (1, b); repaint(); }
    void addFolder (const juce::File& f)
    {
        juce::var a (new juce::DynamicObject());
        a.getDynamicObject()->setProperty ("action", "add_folder");
        a.getDynamicObject()->setProperty ("path", f.getFullPathName());
        say (runLibrary ? runLibrary (a) : juce::String());
        refresh();
    }
    int numShown() const { return (int) hits.size(); }
    juce::String message() const { return status.getText(); }
    void select (int row) { list.selectRow (row); }
    juce::String selectedPath() const { const int r = list.getSelectedRow(); return r >= 0 && r < (int) hits.size() ? hits[(size_t) r].entry.path : juce::String(); }

    //== look =================================================================
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff15161b)); WindowArt::draw (g, getLocalBounds(), "library", 0.80f);
        g.setColour (Theme::text()); g.setFont (Theme::font (15.0f));
        g.drawText ("Reference Library - your own music, measured, searched and sampled", 16, 10, getWidth() - 32, 22, juce::Justification::centredLeft);
        g.setColour (Theme::dim()); g.setFont (Theme::font (11.5f));
        juce::String sub;
        sub << measured << " of " << known << " files measured in " << folders.size() << " folder" << (folders.size() == 1 ? "" : "s") << ".";
        if (RefLib::Scan::get().running()) sub << "   Listening: " << RefLib::Scan::get().done() << " of " << RefLib::Scan::get().total() << (RefLib::Scan::get().nowOn().isNotEmpty() ? " - " + RefLib::Scan::get().nowOn() : juce::String());
        else sub << "   The audio stays where it is: only the measurements are kept.";
        g.drawText (sub, 16, 32, getWidth() - 32, 18, juce::Justification::centredLeft);
        g.setColour (Theme::dim()); g.setFont (Theme::font (11.5f));
        g.drawText ("from bar " + juce::String (startBar) + " of the file", barLabel, juce::Justification::centredLeft);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (16); r.removeFromTop (44);
        auto top = r.removeFromTop (28);
        addBtn.setBounds (top.removeFromLeft (130)); top.removeFromLeft (8);
        scanBtn.setBounds (top.removeFromLeft (170)); top.removeFromLeft (8);
        removeBtn.setBounds (top.removeFromLeft (130));
        r.removeFromTop (10);
        auto fr = r.removeFromTop (28);
        searchEd.setBounds (fr.removeFromLeft (juce::jmax (160, fr.getWidth() / 3))); fr.removeFromLeft (8);
        bpmEd.setBounds (fr.removeFromLeft (90)); fr.removeFromLeft (8);
        keyEd.setBounds (fr.removeFromLeft (110)); fr.removeFromLeft (8);
        findBtn.setBounds (fr.removeFromLeft (80));
        r.removeFromTop (10);
        auto bottom = r.removeFromBottom (120);
        auto tr = bottom.removeFromTop (28);
        barsBox.setBounds (tr.removeFromLeft (110)); tr.removeFromLeft (6);
        barLabel = tr.removeFromLeft (130); tr.removeFromLeft (6);
        partBox.setBounds (tr.removeFromLeft (140)); tr.removeFromLeft (6);
        fitBox.setBounds (tr.removeFromLeft (150)); tr.removeFromLeft (10);
        takeBtn.setBounds (tr.removeFromLeft (140)); tr.removeFromLeft (8);
        chopBtn.setBounds (tr.removeFromLeft (170));
        bottom.removeFromTop (8);
        status.setBounds (bottom);
        r.removeFromBottom (10);
        list.setBounds (r);
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::returnKey) { take (0); return true; }
        if (k.getKeyCode() == 'F' && k.getModifiers().isCommandDown()) { searchEd.grabKeyboardFocus(); return true; }
        if (k.getKeyCode() == juce::KeyPress::leftKey)  { setStartBar (startBar - 1); return true; }
        if (k.getKeyCode() == juce::KeyPress::rightKey) { setStartBar (startBar + 1); return true; }
        return false;
    }

    //== the list =============================================================
    int getNumRows() override { return (int) hits.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (row < 0 || row >= (int) hits.size()) return;
        const auto& e = hits[(size_t) row].entry;
        g.fillAll (selected ? Theme::violet().withAlpha (0.35f) : (row % 2 ? Theme::panel2().withAlpha (0.5f) : juce::Colours::transparentBlack));
        g.setColour (Theme::text()); g.setFont (Theme::font (13.0f, true));
        g.drawText (e.name, 10, 2, w - 300, h / 2, juce::Justification::centredLeft, true);
        g.setColour (Theme::dim()); g.setFont (Theme::font (11.0f));
        g.drawText (e.folderName + "   " + juce::String (juce::roundToInt (e.seconds / 60.0)) + ":" + juce::String (juce::roundToInt (std::fmod (e.seconds, 60.0))).paddedLeft ('0', 2)
                    + (e.chordLoop.isNotEmpty() ? "   " + e.chordLoop : juce::String()), 10, h / 2, w - 300, h / 2 - 2, juce::Justification::centredLeft, true);
        g.setColour (Theme::mint()); g.setFont (Theme::font (12.5f, true));
        g.drawText (e.bpm > 0 ? juce::String (e.bpm, 1) + " BPM" : juce::String ("?"), w - 290, 0, 100, h, juce::Justification::centredLeft);
        g.setColour (Theme::amber()); g.drawText (e.keyName, w - 185, 0, 110, h, juce::Justification::centredLeft);
        g.setColour (Theme::dim()); g.setFont (Theme::font (11.0f));
        g.drawText (juce::String ((int) e.bars.size()) + " bars", w - 70, 0, 60, h, juce::Justification::centredLeft);
    }
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override { list.selectRow (row); take (0); }

private:
    void timerCallback() override { if (RefLib::Scan::get().running()) repaint(); else { stopTimer(); refresh(); find(); } }
    juce::String ask (const juce::String& action)
    {
        juce::var a (new juce::DynamicObject()); a.getDynamicObject()->setProperty ("action", action);
        return runLibrary ? runLibrary (a) : juce::String();
    }
    void say (const juce::String& s) { status.setText (s, false); }
    void chooseFolder()
    {
        chooser = std::make_unique<juce::FileChooser> ("A folder of your own music", juce::File::getSpecialLocation (juce::File::userMusicDirectory));
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [this] (const juce::FileChooser& fc) { const auto f = fc.getResult(); if (f.isDirectory()) addFolder (f); });
    }
    void stopWatching()
    {
        if (folders.isEmpty()) { say ("No folders are being watched."); return; }
        juce::PopupMenu m;
        for (int i = 0; i < folders.size(); ++i) m.addItem (i + 1, folders[i]);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&removeBtn), [this] (int r)
        {
            if (r <= 0 || r > folders.size()) return;
            juce::var a (new juce::DynamicObject());
            a.getDynamicObject()->setProperty ("action", "remove_folder");
            a.getDynamicObject()->setProperty ("path", folders[r - 1]);
            say (runLibrary ? runLibrary (a) : juce::String());
            refresh(); find();
        });
    }

    juce::TextButton addBtn, scanBtn, removeBtn, findBtn, takeBtn, chopBtn;
    juce::TextEditor searchEd, bpmEd, keyEd, status;
    juce::ComboBox barsBox, partBox, fitBox;
    juce::ListBox list;
    juce::Rectangle<int> barLabel;
    std::vector<RefLib::Hit> hits;
    juce::StringArray folders;
    int measured = 0, known = 0, startBar = 1;
    std::unique_ptr<juce::FileChooser> chooser;
};

/** Connects the window to the session's tools (the app and the self-test both use this). */
template <typename Tools, typename Sess>
void attachLibrary (LibraryContent& c, Tools& tools, Sess& session)
{
    juce::ignoreUnused (session);
    c.runLibrary = [&tools] (const juce::var& a) { return tools.call ("library", a).text; };
    c.runSample  = [&tools] (const juce::var& a) { return tools.call ("sample", a).text; };
}
