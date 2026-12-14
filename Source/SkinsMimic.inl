// SkinsMimic.inl - Mimic's face: the pads (click one to hear it and to edit it), the mouth that last played, the
// close microphone's compressor. Included inside PluginSkins.

    struct MimicViz : public ShelfViz2
    {
        MimicViz (HandleMap& h, te::Plugin& p, juce::Colour c) : ShelfViz2 (h, p, c, false)
        {
            mm = dynamic_cast<SqSynth::SqMimicPlugin*> (&plugin);
            static const char* nm[4] = { "TUNE", "DECAY", "LEVEL", "PAN" };
            for (int k = 0; k < 4; ++k)
            {
                auto& s = sliders[k]; s.setSliderStyle (juce::Slider::LinearBar); s.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 80, 20);
                s.setColour (juce::Slider::trackColourId, accent.withAlpha (0.55f)); s.setColour (juce::Slider::textBoxTextColourId, Theme::text()); s.setColour (juce::Slider::backgroundColourId, juce::Colours::black.withAlpha (0.35f));
                s.onValueChange = [this, k] { if (auto* ap = padParam (k)) if (sliders[k].isMouseButtonDown()) ap->setParameter ((float) sliders[k].getValue(), juce::sendNotification); };
                s.onDragStart = [this, k] { if (auto* ap = padParam (k)) ap->parameterChangeGestureBegin(); };
                s.onDragEnd = [this, k] { if (auto* ap = padParam (k)) ap->parameterChangeGestureEnd(); };
                addAndMakeVisible (s); labels[k] = nm[k];
            }
            bind();
        }
        te::AutomatableParameter* padParam (int k) const   { return mm != nullptr ? mm->synthBank().params[(size_t) SqSynth::SqMimicPlugin::pp (selected, k)].get() : nullptr; }
        void bind()
        {
            static const char* unit[4] = { " st", " %", " dB", "" };
            for (int k = 0; k < 4; ++k)
                if (auto* ap = padParam (k))
                {
                    sliders[k].setRange (ap->valueRange.start, ap->valueRange.end, k == 0 || k == 2 ? 0.1 : 1.0); sliders[k].setTextValueSuffix (unit[k]);
                    sliders[k].setValue (ap->getCurrentValue(), juce::dontSendNotification); sliders[k].setDoubleClickReturnValue (true, k == 1 ? 100.0 : k == 3 ? SqSynth::SqMimicPlugin::defaultPan (selected) : 0.0);
                }
        }
        juce::Rectangle<float> gridButton() const     { auto a = padsArea(); return juce::Rectangle<float> (a.getRight() - 234.0f, a.getY() + 3.0f, 96.0f, 15.0f); }
        juce::Rectangle<float> gridCell (int row, int step) const
        {
            auto in = padsArea().reduced (10.0f, 26.0f); in.removeFromLeft (98.0f); in.removeFromBottom (6.0f);
            const float w = in.getWidth() / 16.0f, h = in.getHeight() / (float) SqSynth::SqMimicPlugin::gridRows;
            return juce::Rectangle<float> (in.getX() + w * (float) step, in.getY() + h * (float) row, w, h).reduced (1.5f);
        }
        bool showGrid = juce::SystemStats::getEnvironmentVariable ("SQUELCH_MIMIC_GRID", {}) == "1";      // (the variable is for drawing the grid in the face renderer)
        juce::Rectangle<float> beatButton() const     { auto a = padsArea(); return juce::Rectangle<float> (a.getRight() - 132.0f, a.getY() + 3.0f, 126.0f, 15.0f); }
        juce::Rectangle<float> padsArea() const       { auto r = getLocalBounds().toFloat().reduced (6.0f); return r.removeFromLeft (r.getWidth() * 0.60f); }
        juce::Rectangle<float> padCell (int pad) const
        {
            auto in = padsArea().reduced (10.0f, 20.0f).withTrimmedTop (2.0f);
            auto drums = in.removeFromTop (in.getHeight() * 0.70f); in.removeFromTop (16.0f);
            if (pad < SqTract::numDrums) { const float w = drums.getWidth() / 4.0f, h = drums.getHeight() / 4.0f; return juce::Rectangle<float> (drums.getX() + w * (float) (pad % 4), drums.getY() + h * (float) (pad / 4), w, h).reduced (3.0f); }
            const int k = pad - SqTract::numDrums; const float w = in.getWidth() / 4.0f, h = in.getHeight() / 2.0f;
            return juce::Rectangle<float> (in.getX() + w * (float) (k % 4), in.getY() + h * (float) (k / 4), w, h).reduced (3.0f);
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (mm == nullptr) return;
            if (gridButton().contains (e.position)) { showGrid = ! showGrid; repaint(); return; }
            if (showGrid)
            {
                for (int row = 0; row < SqSynth::SqMimicPlugin::gridRows; ++row)
                    for (int st = 0; st < 16; ++st)
                        if (gridCell (row, st).contains (e.position))
                        {
                            const int pad = SqSynth::SqMimicPlugin::gridPad (row);
                            mm->edit.getUndoManager().beginNewTransaction ("Mimic step");
                            if (mm->toggleStep (pad, mm->gridBar(), st)) mm->audition (pad);
                            selected = pad; bind(); repaint(); return;
                        }
                if (! beatButton().contains (e.position)) return;
            }
            if (beatButton().contains (e.position))
            {
                juce::PopupMenu m; m.addSectionHeader ("WRITE 4 BARS AT THE PLAYHEAD"); int id = 1;
                for (auto& st : MimicPatterns::styles()) m.addItem (id++, juce::String (st.name) + "   " + juce::String (st.bpm) + " BPM");
                juce::Component::SafePointer<MimicViz> safe (this);
                m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r) { if (safe != nullptr && safe->mm != nullptr && r > 0) { safe->mm->edit.getUndoManager().beginNewTransaction ("Mimic beat"); safe->mm->writeBeat (r - 1, 4, -1.0, false); safe->repaint(); } });
                return;
            }
            for (int i = 0; i < SqSynth::SqMimicPlugin::numPads; ++i)
                if (padCell (i).contains (e.position)) { selected = i; bind(); mm->audition (i); repaint(); return; }
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (6); r.removeFromLeft ((int) (r.getWidth() * 0.60f) + 8);
            auto ed = r.removeFromTop ((int) (r.getHeight() * 0.44f)).reduced (12, 0).withTrimmedTop (22).withTrimmedBottom (6);
            const int rowH = ed.getHeight() / 4;
            for (int k = 0; k < 4; ++k) { auto row = ed.removeFromTop (rowH).reduced (0, 2); row.removeFromLeft (58); sliders[k].setBounds (row); }
        }
        void paint (juce::Graphics& g) override
        {
            if (mm == nullptr) return;
            for (int k = 0; k < 4; ++k) if (auto* ap = padParam (k)) if (! sliders[k].isMouseButtonDown()) sliders[k].setValue (ap->getCurrentValue(), juce::dontSendNotification);
            auto r = getLocalBounds().toFloat().reduced (6.0f);
            auto pads = r.removeFromLeft (r.getWidth() * 0.60f); r.removeFromLeft (8.0f);
            auto edit = r.removeFromTop (r.getHeight() * 0.44f); r.removeFromTop (6.0f);
            auto mouth = r.removeFromTop (r.getHeight() * 0.55f); r.removeFromTop (6.0f);
            box (g, pads, "THE KIT (C1 - D#2)   AND   THE CREATURES (C4 - G4)      click a pad to hear it");
            { const auto bb = beatButton(); g.setColour (accent.withAlpha (0.85f)); g.fillRoundedRectangle (bb, 4.0f); g.setColour (juce::Colours::black); g.setFont (Theme::font (9.5f, true)); g.drawText ("WRITE A BEAT...", bb.toNearestInt(), juce::Justification::centred);
              if (mm->lastBeat.isNotEmpty()) { g.setColour (Theme::dim()); g.setFont (Theme::font (8.5f)); g.drawText ("wrote: " + mm->lastBeat, juce::Rectangle<float> (pads.getX() + 10.0f, pads.getBottom() - 14.0f, pads.getWidth() - 20.0f, 11.0f).toNearestInt(), juce::Justification::centredLeft); } }
            { const auto gb = gridButton(); g.setColour (showGrid ? Theme::text() : accent.withAlpha (0.35f)); g.fillRoundedRectangle (gb, 4.0f); g.setColour (showGrid ? juce::Colours::black : Theme::text()); g.setFont (Theme::font (9.5f, true)); g.drawText (showGrid ? "THE PADS" : "STEP GRID", gb.toNearestInt(), juce::Justification::centred); }
            if (showGrid)
            {
                const int bar = mm->gridBar(); const double beatNow = mm->edit.tempoSequence.toBeats (mm->edit.getTransport().getPosition()).inBeats() - bar * 4.0;
                const int nowStep = mm->edit.getTransport().isPlaying() ? juce::jlimit (0, 15, (int) (beatNow * 4.0)) : -1;
                g.setColour (Theme::dim()); g.setFont (Theme::font (9.5f));
                g.drawText ("BAR " + juce::String (bar + 1) + "   the bar the playhead is in - click a step to put a hit there or take it off", juce::Rectangle<float> (pads.getX() + 10.0f, pads.getBottom() - 28.0f, pads.getWidth() - 20.0f, 11.0f).toNearestInt(), juce::Justification::centredLeft);
                for (int row = 0; row < SqSynth::SqMimicPlugin::gridRows; ++row)
                {
                    const int pad = SqSynth::SqMimicPlugin::gridPad (row); const auto first = gridCell (row, 0);
                    g.setColour (pad == selected ? Theme::text() : Theme::dim()); g.setFont (Theme::font (9.5f, true));
                    g.drawText (SqSynth::SqMimicPlugin::padName (pad).toUpperCase(), juce::Rectangle<float> (pads.getX() + 10.0f, first.getY(), 94.0f, first.getHeight()).toNearestInt(), juce::Justification::centredLeft);
                    for (int st = 0; st < 16; ++st)
                    {
                        const auto c = gridCell (row, st); const bool on = mm->stepOn (pad, bar, st), beat = st % 4 == 0;
                        g.setColour (on ? accent : (st / 4) % 2 == 0 ? juce::Colours::white.withAlpha (0.09f) : juce::Colours::white.withAlpha (0.04f)); g.fillRoundedRectangle (c, 3.0f);
                        g.setColour (st == nowStep ? Theme::text() : accent.withAlpha (beat ? 0.55f : 0.2f)); g.drawRoundedRectangle (c, 3.0f, st == nowStep ? 1.6f : 1.0f);
                        if (row == 0) { g.setColour (Theme::dim()); g.setFont (Theme::font (8.0f)); g.drawText (beat ? juce::String (st / 4 + 1) : juce::String(), juce::Rectangle<float> (c.getX(), c.getY() - 11.0f, c.getWidth(), 10.0f).toNearestInt(), juce::Justification::centred); }
                    }
                }
            }
            if (! showGrid)
            for (int i = 0; i < SqSynth::SqMimicPlugin::numPads; ++i)
            {
                const auto cell = padCell (i); const float lv = juce::jlimit (0.0f, 1.0f, mm->padLevel (i) * 4.0f); const bool creature = i >= SqTract::numDrums;
                const auto col = creature ? Theme::amber() : accent;
                g.setColour (col.withAlpha (0.10f + 0.75f * lv)); g.fillRoundedRectangle (cell, 5.0f);
                g.setColour (i == selected ? Theme::text() : col.withAlpha (0.5f)); g.drawRoundedRectangle (cell, 5.0f, i == selected ? 2.0f : 1.0f);
                g.setColour (lv > 0.5f ? juce::Colours::black : Theme::text()); g.setFont (Theme::font (11.0f));
                g.drawText (SqSynth::SqMimicPlugin::padName (i).toUpperCase(), cell.reduced (4.0f, 3.0f).removeFromTop (cell.getHeight() * 0.55f).toNearestInt(), juce::Justification::centred);
                g.setFont (Theme::font (8.5f)); g.setColour (lv > 0.5f ? juce::Colours::black : Theme::dim());
                const int note = SqSynth::SqMimicPlugin::noteForPad (i);
                g.drawText (juce::MidiMessage::getMidiNoteName (note, true, true, 3) + " (" + juce::String (note) + ")   " + juce::String (bankValue (*synth, ("p" + juce::String (i) + "tune").toRawUTF8(), 0.0f), 1) + " st   " + juce::String (juce::roundToInt (bankValue (*synth, ("p" + juce::String (i) + "decay").toRawUTF8(), 100.0f))) + " %",
                            cell.reduced (3.0f, 3.0f).removeFromBottom (11.0f).toNearestInt(), juce::Justification::centred);
            }
            box (g, edit, SqSynth::SqMimicPlugin::padName (selected).toUpperCase() + "   " + juce::MidiMessage::getMidiNoteName (SqSynth::SqMimicPlugin::noteForPad (selected), true, true, 3));
            g.setColour (Theme::dim()); g.setFont (Theme::font (10.0f));
            for (int k = 0; k < 4; ++k) g.drawText (labels[k], juce::Rectangle<int> (sliders[k].getX() - 58, sliders[k].getY(), 54, sliders[k].getHeight()), juce::Justification::centredLeft);
            const int n = mm->mouthSections();
            box (g, mouth, n > 0 ? "THE MOUTH NOW   " + juce::String (mm->mouthCm(), 1) + " cm" : juce::String ("THE MOUTH"));
            if (n > 0)
            {
                auto in = mouth.reduced (12.0f, 18.0f); const float cy = in.getCentreY() + 3.0f, k = in.getHeight() * 0.40f / 3.0f, x0 = in.getX() + 8.0f, w = in.getWidth() - 16.0f; juce::Path top, bot; float narrow = 99.0f;
                for (int i = 0; i < n; ++i)
                {
                    const float d = mm->mouthDiameter (i), x = x0 + w * ((float) i + 0.5f) / (float) n, hh = juce::jmax (0.6f, d * k); if (i > n / 5) narrow = juce::jmin (narrow, d);
                    if (i == 0) { top.startNewSubPath (x, cy - hh); bot.startNewSubPath (x, cy + hh); } else { top.lineTo (x, cy - hh); bot.lineTo (x, cy + hh); }
                }
                g.setColour (accent); g.strokePath (top, juce::PathStrokeType (2.0f)); g.strokePath (bot, juce::PathStrokeType (2.0f));
                g.setColour (Theme::text()); g.setFont (Theme::font (9.5f)); g.drawText (narrow < 0.03f ? juce::String ("closed") : "narrowest " + juce::String (narrow, 2) + " cm", in.toNearestInt(), juce::Justification::topRight);
            }
            else { g.setColour (Theme::dim()); g.setFont (Theme::font (10.0f)); g.drawText ("the mouth of the last hit is drawn here while it sounds", mouth.toNearestInt(), juce::Justification::centred); }
            box (g, r, "OUTPUT      compressor " + juce::String (mm->compressionDb(), 1) + " dB"); scope (g, r.reduced (8.0f, 14.0f), accent);
        }
        SqSynth::SqMimicPlugin* mm = nullptr; int selected = 0;
        juce::Slider sliders[4]; juce::String labels[4];
    };
