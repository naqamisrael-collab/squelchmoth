// SkinsSylph.inl - Sylph's face: the mouth it is singing with, drawn from the engine's own tract, and the words.
// Included inside PluginSkins (after SkinsSynths2.inl).

    struct SylphViz : public ShelfViz2
    {
        SylphViz (HandleMap& h, te::Plugin& p, juce::Colour c) : ShelfViz2 (h, p, c, false)
        {
            sy = dynamic_cast<SqSynth::SqSylphPlugin*> (&plugin);
            words.setMultiLine (true); words.setReturnKeyStartsNewLine (false); words.setScrollbarsShown (true);
            words.setFont (Theme::font (15.0f)); words.setTextToShowWhenEmpty ("Type the words here. Each note sings the next syllable.   ~ holds a vowel over another note   [HH AH L OW] spells the sounds", Theme::dim());
            words.setColour (juce::TextEditor::backgroundColourId, juce::Colours::black.withAlpha (0.35f)); words.setColour (juce::TextEditor::textColourId, Theme::text());
            words.setColour (juce::TextEditor::outlineColourId, accent.withAlpha (0.35f)); words.setColour (juce::TextEditor::focusedOutlineColourId, accent);
            if (sy != nullptr) words.setText (sy->getLyrics(), false);
            auto commit = [this] { if (sy != nullptr && words.getText() != sy->getLyrics()) sy->setLyrics (words.getText()); };
            words.onReturnKey = commit; words.onFocusLost = commit;
            addAndMakeVisible (words);
            restart.setButtonText ("FROM THE TOP"); restart.setColour (juce::TextButton::buttonColourId, accent.withAlpha (0.25f)); restart.setColour (juce::TextButton::textColourOffId, Theme::text());
            restart.onClick = [this] { if (sy != nullptr) sy->restartLyrics(); };
            addAndMakeVisible (restart);
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (6); r.removeFromLeft ((int) (r.getWidth() * 0.56f) + 8);
            auto top = r.removeFromTop ((int) (r.getHeight() * 0.42f)).reduced (10, 0).withTrimmedTop (18).withTrimmedBottom (6);
            restart.setBounds (top.removeFromBottom (24).removeFromRight (130)); top.removeFromBottom (4);
            words.setBounds (top);
        }
        void paint (juce::Graphics& g) override
        {
            if (sy == nullptr) return;
            if (! words.hasKeyboardFocus (true) && words.getText() != sy->getLyrics()) words.setText (sy->getLyrics(), false);       // set from outside (Claude, a preset, undo)
            auto r = getLocalBounds().toFloat().reduced (6.0f);
            auto mouth = r.removeFromLeft (r.getWidth() * 0.56f); r.removeFromLeft (8.0f);
            auto wordsBox = r.removeFromTop (r.getHeight() * 0.42f); r.removeFromTop (6.0f);
            auto sylBox = r.removeFromTop (r.getHeight() * 0.48f); r.removeFromTop (6.0f);
            const float cm = nv ("Size", 16.5f);
            box (g, mouth, "THE MOUTH   " + juce::String (cm, 1) + " cm   glottis  >  lips");
            {
                auto in = mouth.reduced (14.0f, 22.0f); const int n = sy->tractSections();
                const float cy = in.getCentreY() + in.getHeight() * 0.10f, k = in.getHeight() * 0.36f / 3.0f, x0 = in.getX() + 26.0f, w = in.getWidth() - 40.0f;
                // centimetre ruler
                g.setFont (Theme::font (8.5f));
                for (int c = 0; c <= (int) cm; c += 2)
                {
                    const float x = x0 + w * (float) c / cm;
                    g.setColour (Theme::text().withAlpha (0.10f)); g.drawVerticalLine ((int) x, in.getY() + 8.0f, in.getBottom() - 12.0f);
                    g.setColour (Theme::dim()); g.drawText (juce::String (c), juce::Rectangle<float> (x - 12.0f, in.getBottom() - 11.0f, 24.0f, 10.0f), juce::Justification::centred);
                }
                g.drawText ("cm", juce::Rectangle<float> (in.getRight() - 18.0f, in.getBottom() - 11.0f, 18.0f, 10.0f), juce::Justification::centredRight);
                // the airway: the same diameters the sound is being made with
                juce::Path top, bot, fill; float narrow = 99.0f; int narrowAt = 0;
                for (int i = 0; i < n; ++i)
                {
                    const float d = sy->tractDiameter (i), x = x0 + w * ((float) i + 0.5f) / (float) n, h = juce::jmax (0.6f, d * k);
                    if (i > n / 5 && d < narrow) { narrow = d; narrowAt = i; }
                    if (i == 0) { top.startNewSubPath (x, cy - h); bot.startNewSubPath (x, cy + h); } else { top.lineTo (x, cy - h); bot.lineTo (x, cy + h); }
                }
                fill = top; for (int i = n - 1; i >= 0; --i) fill.lineTo (x0 + w * ((float) i + 0.5f) / (float) n, cy + juce::jmax (0.6f, sy->tractDiameter (i) * k)); fill.closeSubPath();
                const float lv = juce::jlimit (0.0f, 1.0f, sy->voiceLevel() * 4.0f);
                g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.10f + 0.45f * lv), x0, cy, accent.withAlpha (0.04f + 0.25f * lv), x0 + w, cy, false)); g.fillPath (fill);
                g.setColour (accent); g.strokePath (top, juce::PathStrokeType (2.2f)); g.strokePath (bot, juce::PathStrokeType (2.2f));
                // the folds, the nose, the narrowest point with its number
                g.setColour (Theme::amber()); g.fillRoundedRectangle (x0 - 14.0f, cy - 9.0f, 5.0f, 18.0f, 2.0f);
                g.setFont (Theme::font (9.0f)); g.setColour (Theme::dim());
                g.drawText ("FOLDS", juce::Rectangle<float> (x0 - 30.0f, cy + 12.0f, 40.0f, 10.0f), juce::Justification::centred);
                g.drawText ("LIPS", juce::Rectangle<float> (x0 + w - 16.0f, in.getY() + 4.0f, 40.0f, 10.0f), juce::Justification::centredLeft);
                const float nx = x0 + w * (1.0f - 28.0f / 44.0f), vo = sy->velumOpening();
                g.setColour (Theme::amber().withAlpha (0.25f + 0.75f * vo)); g.drawLine (nx, cy - 3.2f * k, nx + w * 0.30f, in.getY() + 10.0f, 1.0f + 3.0f * vo);
                g.setColour (Theme::dim()); g.drawText ("NOSE " + juce::String (juce::roundToInt (vo * 100)) + " %", juce::Rectangle<float> (nx + 4.0f, in.getY() + 2.0f, 80.0f, 10.0f), juce::Justification::centredLeft);
                const float px = x0 + w * ((float) narrowAt + 0.5f) / (float) n;
                g.setColour (Theme::text().withAlpha (0.8f)); g.drawVerticalLine ((int) px, cy - narrow * k - 10.0f, cy - narrow * k - 2.0f);
                g.setFont (Theme::font (9.5f)); g.drawText (narrow < 0.03f ? juce::String ("closed") : juce::String (narrow, 2) + " cm", juce::Rectangle<float> (px - 30.0f, cy - narrow * k - 22.0f, 60.0f, 11.0f), juce::Justification::centred);
                // what it is doing, in numbers
                const int note = sy->lastNote();
                g.setColour (Theme::text()); g.setFont (Theme::font (10.0f));
                g.drawText ("AIR " + juce::String (juce::roundToInt (nv ("Air"))) + " %    EFFORT " + juce::String (juce::roundToInt (nv ("Effort"))) + " %    "
                            + (note >= 0 ? juce::MidiMessage::getMidiNoteName (note, true, true, 3) + "  " + juce::String (SqDsp::noteHz (note), 1) + " Hz" : juce::String ("no note yet"))
                            + "    " + juce::String (juce::Decibels::gainToDecibels (juce::jmax (1e-5f, sy->voiceLevel())), 1) + " dB",
                            juce::Rectangle<float> (in.getX(), in.getY() - 2.0f, in.getWidth(), 12.0f).toNearestInt(), juce::Justification::centredRight);
            }
            box (g, wordsBox, "THE WORDS");
            box (g, sylBox, "SYLLABLES   " + juce::String (sy->syllableCount()) + (sy->syllableCount() == 0 ? "   (singing the Vowel dial: " + SqSynth::SqSylphPlugin::vowelNames()[juce::jlimit (0, 11, (int) std::lround (nv ("Vowel")))] + ")" : juce::String()));
            {
                auto in = sylBox.reduced (10.0f, 16.0f).withTrimmedTop (4.0f); const auto parts = juce::StringArray::fromTokens (sy->describeSyllables(), "|", "");
                const int total = parts.size(), next = total > 0 ? sy->lyricPosition() % total : 0, now = total > 0 ? (next + total - 1) % total : -1;
                g.setFont (Theme::font (11.0f)); float x = in.getX(), y = in.getY(); const float lh = 17.0f;
                for (int i = 0; i < total; ++i)
                {
                    const auto t = parts[i].trim(); const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), t) + 12.0f;
                    if (x + tw > in.getRight()) { x = in.getX(); y += lh; if (y + lh > in.getBottom()) break; }
                    const juce::Rectangle<float> cell (x, y, tw - 3.0f, lh - 3.0f);
                    g.setColour (i == now && sy->activeVoiceCount() > 0 ? accent.withAlpha (0.85f) : i == next ? accent.withAlpha (0.25f) : juce::Colours::white.withAlpha (0.05f)); g.fillRoundedRectangle (cell, 3.0f);
                    g.setColour (i == now && sy->activeVoiceCount() > 0 ? juce::Colours::black : Theme::text()); g.drawText (t, cell.toNearestInt(), juce::Justification::centred);
                    x += tw;
                }
            }
            box (g, r, "OUTPUT"); scope (g, r.reduced (8.0f, 14.0f), accent);
        }
        SqSynth::SqSylphPlugin* sy = nullptr;
        juce::TextEditor words; juce::TextButton restart;
    };
