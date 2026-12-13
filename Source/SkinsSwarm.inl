// SkinsSwarm.inl - Swarm Choir's face: the stage with every singer on it, and the words. Included inside PluginSkins.

    struct SwarmViz : public ShelfViz2
    {
        SwarmViz (HandleMap& h, te::Plugin& p, juce::Colour c) : ShelfViz2 (h, p, c, false)
        {
            sw = dynamic_cast<SqSynth::SqSwarmChoirPlugin*> (&plugin);
            words.setMultiLine (true); words.setReturnKeyStartsNewLine (false); words.setScrollbarsShown (true);
            words.setFont (Theme::font (15.0f)); words.setTextToShowWhenEmpty ("Type the words here. Each chord sings the next syllable together.   ~ holds a vowel   [AA M EH N] spells the sounds", Theme::dim());
            words.setColour (juce::TextEditor::backgroundColourId, juce::Colours::black.withAlpha (0.35f)); words.setColour (juce::TextEditor::textColourId, Theme::text());
            words.setColour (juce::TextEditor::outlineColourId, accent.withAlpha (0.35f)); words.setColour (juce::TextEditor::focusedOutlineColourId, accent);
            if (sw != nullptr) words.setText (sw->getLyrics(), false);
            auto commit = [this] { if (sw != nullptr && words.getText() != sw->getLyrics()) sw->setLyrics (words.getText()); };
            words.onReturnKey = commit; words.onFocusLost = commit;
            addAndMakeVisible (words);
            restart.setButtonText ("FROM THE TOP"); restart.setColour (juce::TextButton::buttonColourId, accent.withAlpha (0.25f)); restart.setColour (juce::TextButton::textColourOffId, Theme::text());
            restart.onClick = [this] { if (sw != nullptr) sw->restartLyrics(); };
            addAndMakeVisible (restart);
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (6); r.removeFromLeft ((int) (r.getWidth() * 0.58f) + 8);
            auto top = r.removeFromTop ((int) (r.getHeight() * 0.42f)).reduced (10, 0).withTrimmedTop (18).withTrimmedBottom (6);
            restart.setBounds (top.removeFromBottom (24).removeFromRight (130)); top.removeFromBottom (4);
            words.setBounds (top);
        }
        void paint (juce::Graphics& g) override
        {
            if (sw == nullptr) return;
            if (! words.hasKeyboardFocus (true) && words.getText() != sw->getLyrics()) words.setText (sw->getLyrics(), false);
            auto r = getLocalBounds().toFloat().reduced (6.0f);
            auto stage = r.removeFromLeft (r.getWidth() * 0.58f); r.removeFromLeft (8.0f);
            auto wordsBox = r.removeFromTop (r.getHeight() * 0.42f); r.removeFromTop (6.0f);
            auto sylBox = r.removeFromTop (r.getHeight() * 0.48f); r.removeFromTop (6.0f);
            int singing = 0; for (int i = 0; i < 16; ++i) singing += sw->singerInfo (i).singing ? 1 : 0;
            const int sec = juce::jlimit (0, 5, (int) std::lround (nv ("Section")));
            box (g, stage, "THE STAGE   " + SqSynth::SqSwarmChoirPlugin::sectionNames()[sec] + "   " + juce::String ((int) std::lround (nv ("Singers", 2))) + " to a note   " + juce::String (singing) + " of 16 singing");
            {
                auto in = stage.reduced (16.0f, 24.0f); const float cx = in.getCentreX(), base = in.getBottom() - 16.0f, rad = juce::jmin (in.getWidth() * 0.48f, in.getHeight() - 30.0f);
                // the risers: three arcs, and the pan scale under them
                g.setColour (Theme::text().withAlpha (0.10f));
                for (int k = 1; k <= 3; ++k) { juce::Path a; a.addCentredArc (cx, base, rad * (float) k / 3.0f, rad * (float) k / 3.0f * 0.78f, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true); g.strokePath (a, juce::PathStrokeType (1.0f)); }
                g.setFont (Theme::font (8.5f)); g.setColour (Theme::dim());
                for (int k = -2; k <= 2; ++k) g.drawText (k == 0 ? juce::String ("C") : juce::String (std::abs (k) * 50) + (k < 0 ? " L" : " R"), juce::Rectangle<float> (cx + rad * (float) k / 2.0f - 20.0f, base + 3.0f, 40.0f, 10.0f), juce::Justification::centred);
                // every singer: across the stage by pan, back to front by the size of the throat (big voices stand at the back)
                for (int i = 0; i < 16; ++i)
                {
                    const auto s = sw->singerInfo (i); if (! s.singing) continue;
                    const float depth = juce::jlimit (0.0f, 1.0f, (s.cm - 11.0f) / 8.5f), x = cx + s.pan * rad * (0.55f + 0.4f * depth), y = base - 14.0f - depth * rad * 0.62f;
                    const float lv = juce::jlimit (0.0f, 1.0f, s.level * 5.0f), sz = 13.0f + (s.cm - 10.5f) * 1.5f;
                    g.setColour (accent.withAlpha (0.15f + 0.3f * lv)); g.fillEllipse (x - sz * (0.8f + lv), y - sz * (0.8f + lv), sz * (1.6f + 2.0f * lv), sz * (1.6f + 2.0f * lv));
                    g.setColour (accent.withAlpha (0.55f + 0.45f * lv)); g.fillEllipse (x - sz * 0.5f, y - sz * 0.5f, sz, sz);
                    g.setColour (juce::Colours::black.withAlpha (0.75f)); g.fillEllipse (x - sz * 0.18f, y - sz * 0.02f, sz * 0.36f, sz * (0.08f + 0.3f * lv));      // the mouth, as open as it is loud
                    g.setColour (Theme::text()); g.setFont (Theme::font (8.5f));
                    g.drawText (juce::MidiMessage::getMidiNoteName (s.note, true, true, 3) + "  " + juce::String (s.cm, 1) + " cm", juce::Rectangle<float> (x - 40.0f, y + sz * 0.5f + 1.0f, 80.0f, 10.0f), juce::Justification::centred);
                }
                if (singing == 0) { g.setColour (Theme::dim()); g.setFont (Theme::font (11.0f)); g.drawText ("play a chord - each note brings its singers on", in.toNearestInt(), juce::Justification::centred); }
                g.setColour (Theme::text()); g.setFont (Theme::font (10.0f));
                g.drawText ("TUNING +-" + juce::String (juce::roundToInt (nv ("Tuning Spread"))) + " ct    ENTRIES WITHIN " + juce::String (juce::roundToInt (nv ("Looseness"))) + " ms    ROOM " + juce::String (juce::roundToInt (nv ("Room"))) + " %",
                            juce::Rectangle<float> (in.getX(), in.getY() - 4.0f, in.getWidth(), 12.0f).toNearestInt(), juce::Justification::centredRight);
            }
            box (g, wordsBox, "THE WORDS");
            box (g, sylBox, "SYLLABLES   " + juce::String (sw->syllableCount()) + (sw->syllableCount() == 0 ? "   (singing the Vowel dial: " + SqSynth::SqSylphPlugin::vowelNames()[juce::jlimit (0, 11, (int) std::lround (nv ("Vowel")))] + ")" : juce::String()));
            {
                auto in = sylBox.reduced (10.0f, 16.0f).withTrimmedTop (4.0f); const auto parts = juce::StringArray::fromTokens (sw->describeSyllables(), "|", "");
                const int total = parts.size(), next = total > 0 ? sw->lyricPosition() % total : 0, now = total > 0 ? (next + total - 1) % total : -1;
                g.setFont (Theme::font (11.0f)); float x = in.getX(), y = in.getY(); const float lh = 17.0f;
                for (int i = 0; i < total; ++i)
                {
                    const auto t = parts[i].trim(); const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), t) + 12.0f;
                    if (x + tw > in.getRight()) { x = in.getX(); y += lh; if (y + lh > in.getBottom()) break; }
                    const juce::Rectangle<float> cell (x, y, tw - 3.0f, lh - 3.0f);
                    g.setColour (i == now && singing > 0 ? accent.withAlpha (0.85f) : i == next ? accent.withAlpha (0.25f) : juce::Colours::white.withAlpha (0.05f)); g.fillRoundedRectangle (cell, 3.0f);
                    g.setColour (i == now && singing > 0 ? juce::Colours::black : Theme::text()); g.drawText (t, cell.toNearestInt(), juce::Justification::centred);
                    x += tw;
                }
            }
            box (g, r, "OUTPUT"); scope (g, r.reduced (8.0f, 14.0f), accent);
        }
        SqSynth::SqSwarmChoirPlugin* sw = nullptr;
        juce::TextEditor words; juce::TextButton restart;
    };
