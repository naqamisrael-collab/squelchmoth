// SkinsSirenwing.inl - Sirenwing's face: the eight stages in the order the voice passes through them (click a stage
// to open its plug-in, its switch to turn it off, right-click to change what is in it), what Listen measured, what Fit
// changed and why, and the level in and out in numbers. Included inside PluginSkins.

    struct SirenwingViz : public Viz, private juce::Timer
    {
        SirenwingViz (HandleMap& h, te::Plugin& p, juce::Colour c) : Viz (h, p, c), sw (dynamic_cast<SqSirenwingPlugin*> (&p)) {
            setInterceptsMouseClicks (true, false); startTimerHz (20);
            if (sw != nullptr && juce::SystemStats::getEnvironmentVariable ("SQUELCH_SIREN_SECTIONS", {}) == "1")       // (for drawing the face with sections in the face renderer)
            {
                std::vector<SirenMatch::Section> v (2); v[0].start = 0.0; v[0].end = 16.0; v[0].ref = "verse reference.wav"; v[1].start = 16.0; v[1].end = 32.0; v[1].ref = "chorus reference.wav";
                for (int k = 0; k < SirenMatch::numBands; ++k) { v[0].gains[(size_t) k] = 3.0f * std::sin (k * 0.4f); v[1].gains[(size_t) k] = -2.0f + 0.3f * (float) k * (k > 12 ? 1.0f : 0.2f); }
                sw->writeSections (v);
            }
        }
        SqSirenwingPlugin* sw; float in = 0, out = 0; int hover = -1, hoverBtn = -1;
        std::array<juce::Rectangle<float>, 8> tiles, pills;
        std::array<juce::Rectangle<float>, 4> btns;
        juce::String note;
        void timerCallback() override
        {
            if (sw == nullptr) return;
            in = juce::jmax (sw->levelIn.load(), in * 0.85f); out = juce::jmax (sw->levelOut.load(), out * 0.85f);
            repaint();
        }
        void mouseMove (const juce::MouseEvent& e) override
        {
            int h = -1, b = -1;
            for (int i = 0; i < 8; ++i) if (tiles[(size_t) i].contains (e.position)) h = i;
            for (int i = 0; i < 4; ++i) if (btns[(size_t) i].contains (e.position)) b = i;
            if (h != hover || b != hoverBtn) { hover = h; hoverBtn = b; repaint(); }
        }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; hoverBtn = -1; repaint(); }
        void stageMenu (int i)
        {
            juce::PopupMenu m; const auto ch = SqSirenwingPlugin::stageChoices (i);
            m.addSectionHeader (SqSirenwingPlugin::stageNames()[i].toUpperCase());
            for (int k = 0; k < ch.size(); ++k) m.addItem (k + 1, ch[k], true, sw->slotInfo (i).name == ch[k]);
            m.addSeparator(); m.addItem (99, "Empty");
            juce::Component::SafePointer<SirenwingViz> safe (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe, i, ch] (int r)
            {
                if (safe == nullptr || safe->sw == nullptr || r == 0) return;
                if (r == 99) safe->sw->setStage (i, "Empty", {}); else safe->sw->setStage (i, ch[r - 1], {});
                safe->repaint();
            });
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (sw == nullptr) return;
            if (btns[0].contains (e.position) || btns[1].contains (e.position))
            {
                SirenListen::Heard h; const auto err = sw->listen (h);
                if (err.isNotEmpty()) { note = err; repaint(); return; }
                note = "Heard " + h.file + ", " + juce::String (h.seconds, 1) + " s";
                if (btns[1].contains (e.position)) { const auto ch = sw->fit (h); note = "Fitted: " + juce::String (ch.size()) + " change" + (ch.size() == 1 ? "" : "s"); }
                repaint(); return;
            }
            if (btns[3].contains (e.position))
            {
                // 2.35: the whole song, or only the bars the loop is set to; and taking the match off
                auto& tp = sw->edit.getTransport(); const auto lr = tp.getLoopRange(); const bool haveLoop = lr.getLength().inSeconds() > 0.5;
                auto barOf = [this] (te::TimePosition t) { return sw->edit.tempoSequence.toBarsAndBeats (t).bars + 1; };
                juce::PopupMenu m;
                m.addItem (1, "Match the whole song to a reference...");
                m.addItem (2, haveLoop ? "Match only the looped bars (" + juce::String (barOf (lr.getStart())) + " to " + juce::String (barOf (lr.getEnd())) + ") to a reference..." : juce::String ("Match only the looped bars (set a loop range first)"), haveLoop && (int) sw->sections().size() < SirenMatch::maxSections);
                m.addSeparator();
                {
                    // 2.38: one section at a time
                    const auto secs = sw->sections();
                    for (int i = 0; i < (int) secs.size(); ++i) m.addItem (10 + i, "Remove section " + juce::String (i + 1) + " (bars " + juce::String (barOf (te::TimePosition::fromSeconds (secs[(size_t) i].start))) + " to " + juce::String (barOf (te::TimePosition::fromSeconds (secs[(size_t) i].end))) + ")");
                }
                m.addItem (3, sw->sections().empty() ? "Remove the match" : "Remove the whole match", sw->hasMatch());
                juce::Component::SafePointer<SirenwingViz> safe (this); const double s0 = lr.getStart().inSeconds(), s1 = lr.getEnd().inSeconds();
                m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (btns[3].toNearestInt())), [safe, s0, s1] (int pick)
                {
                    if (safe == nullptr || safe->sw == nullptr || pick == 0) return;
                    if (pick == 3) { safe->sw->clearMatch(); safe->note = "Match removed"; safe->repaint(); return; }
                    if (pick >= 10) { safe->note = safe->sw->removeSection (pick - 9) ? "Section " + juce::String (pick - 9) + " removed" : juce::String ("That section is no longer there"); safe->repaint(); return; }
                    auto fc = std::make_shared<juce::FileChooser> ("Choose the reference vocal (an isolated vocal works best)", juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
                    fc->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe, fc, pick, s0, s1] (const juce::FileChooser& ch)
                    {
                        if (safe == nullptr || safe->sw == nullptr || ch.getResult() == juce::File()) return;
                        SqSirenwingPlugin::MatchReport rep; SqSirenwingPlugin::MatchRange mr; if (pick == 2) { mr.secStart = s0; mr.secEnd = s1; }
                        const auto err = safe->sw->matchTo (ch.getResult(), rep, {}, mr);
                        safe->note = err.isNotEmpty() ? err : juce::String (pick == 2 ? "Those bars matched to " : "Matched to ") + rep.refName + ": biggest move " + juce::String (rep.biggest, 1) + " dB at " + ColourBits::hz ((float) rep.biggestHz);
                        safe->repaint();
                    });
                });
                return;
            }
            if (btns[2].contains (e.position)) { note = sw->undoLast() ? "Brought the last chain back" : "Nothing to bring back"; repaint(); return; }
            for (int i = 0; i < 8; ++i)
            {
                if (! tiles[(size_t) i].contains (e.position)) continue;
                auto* sp = sw->slotPlugin (i);
                if (e.mods.isPopupMenu() || sp == nullptr) { stageMenu (i); return; }
                if (pills[(size_t) i].contains (e.position)) { sw->setStageOn (i, ! sw->stageOn (i)); repaint(); return; }
                sp->showWindowExplicitly(); return;
            }
        }
        void paint (juce::Graphics& g) override
        {
            if (sw == nullptr) return;
            const auto acc = neon (accent);
            auto r = getLocalBounds().toFloat().reduced (6.0f);
            auto read = r.removeFromRight (250.0f); r.removeFromRight (8.0f);
            auto chain = r.removeFromTop (r.getHeight() * 0.56f); r.removeFromTop (8.0f);
            ColourBits::panel (g, chain, acc);
            auto plot = chain.reduced (12.0f, 8.0f);
            ColourBits::caption (g, plot.removeFromTop (14.0f), "THE CHAIN   voice in > 1 to 8 > out   (click a stage to open it, its switch to turn it off, right-click to change it)");
            plot.removeFromTop (4.0f);
            const float gap = 14.0f, tw = (plot.getWidth() - gap * 7.0f) / 8.0f;
            const auto names = SqSirenwingPlugin::stageNames();
            for (int i = 0; i < 8; ++i)
            {
                auto c = juce::Rectangle<float> (plot.getX() + (tw + gap) * (float) i, plot.getY(), tw, plot.getHeight());
                tiles[(size_t) i] = c;
                const auto si = sw->slotInfo (i); const bool full = si.name.isNotEmpty(), on = full && sw->stageOn (i) && si.allowed;
                if (i < 7)
                {
                    const float y = c.getCentreY(), x0 = c.getRight() + 2.0f, x1 = c.getRight() + gap - 2.0f;
                    g.setColour (acc.withAlpha (0.7f)); g.drawLine (x0, y, x1, y, 1.6f);
                    juce::Path a; a.addTriangle (x1, y, x1 - 5.0f, y - 4.0f, x1 - 5.0f, y + 4.0f); g.fillPath (a);
                }
                const auto fill = ! full ? juce::Colours::white.withAlpha (0.03f) : on ? acc.withAlpha (i == hover ? 0.42f : 0.26f) : juce::Colours::white.withAlpha (0.07f);
                g.setGradientFill (juce::ColourGradient (fill.brighter (0.25f), c.getX(), c.getY(), fill.darker (0.5f), c.getX(), c.getBottom(), false)); g.fillRoundedRectangle (c, 7.0f);
                g.setColour (on ? acc : juce::Colours::white.withAlpha (full ? 0.3f : 0.14f)); g.drawRoundedRectangle (c, 7.0f, i == hover ? 2.2f : 1.2f);
                auto t = c.reduced (7.0f, 7.0f);
                auto head = t.removeFromTop (30.0f);
                g.setColour (on ? acc.brighter (0.6f) : juce::Colours::white.withAlpha (0.45f)); g.setFont (Theme::font (20.0f, true));
                g.drawText (juce::String (i + 1), head.removeFromLeft (20.0f).toNearestInt(), juce::Justification::centredLeft);
                g.setColour (juce::Colours::white.withAlpha (full ? 0.95f : 0.5f)); g.setFont (Theme::font (11.5f, true));
                g.drawFittedText (names[i].toUpperCase(), head.toNearestInt(), juce::Justification::centredLeft, 1);
                auto pill = t.removeFromBottom (20.0f).reduced (4.0f, 0.0f); pills[(size_t) i] = full ? pill.expanded (4.0f, 4.0f) : juce::Rectangle<float>();
                t.removeFromBottom (4.0f); t.removeFromTop (4.0f);
                g.setColour (juce::Colours::white.withAlpha (full ? (on ? 0.95f : 0.5f) : 0.3f)); g.setFont (Theme::font (11.0f, true));
                g.drawFittedText (full ? si.name : juce::String ("empty"), t.removeFromTop (30.0f).toNearestInt(), juce::Justification::centredLeft, 2);
                g.setFont (Theme::font (9.0f)); g.setColour (juce::Colours::white.withAlpha (on ? 0.7f : 0.4f));
                if (! si.allowed) g.drawFittedText ("Locked - " + si.lockedBy, t.toNearestInt(), juce::Justification::topLeft, 3);
                else if (full)
                {
                    const auto bankName = si.preset.contains (" | ") ? si.preset.upToLastOccurrenceOf (" | ", false, false) : juce::String();
                    g.drawFittedText (si.preset.fromLastOccurrenceOf ("| ", false, false), t.removeFromTop (juce::jmin (26.0f, t.getHeight())).toNearestInt(), juce::Justification::topLeft, 3);
                    if (bankName.isNotEmpty() && t.getHeight() > 12.0f) { g.setColour (juce::Colours::white.withAlpha (0.5f)); g.setFont (Theme::font (8.5f)); g.drawFittedText (bankName, t.toNearestInt(), juce::Justification::topLeft, 2); }
                }
                else g.drawFittedText ("click to put a processor here", t.toNearestInt(), juce::Justification::topLeft, 3);
                if (full)
                {
                    g.setColour (on ? acc.withAlpha (0.85f) : juce::Colours::white.withAlpha (0.1f)); g.fillRoundedRectangle (pill, 9.0f);
                    g.setColour (on ? juce::Colours::black.withAlpha (0.85f) : juce::Colours::white.withAlpha (0.6f)); g.setFont (Theme::font (9.5f, true));
                    g.drawText (! si.allowed ? "LOCKED" : on ? "ON" : "OFF", pill.toNearestInt(), juce::Justification::centred);
                }
            }
            // what it heard, and what the fit changed
            auto heardBox = r.removeFromLeft (r.getWidth() * 0.30f); r.removeFromLeft (8.0f);
            auto matchBox = r.removeFromRight (r.getWidth() * 0.46f); r.removeFromRight (8.0f);
            ColourBits::panel (g, heardBox, acc, true); ColourBits::panel (g, r, acc, true); ColourBits::panel (g, matchBox, acc, true);
            {
                auto mq = matchBox.reduced (12.0f, 8.0f);
                ColourBits::caption (g, mq.removeFromTop (14.0f), ! sw->hasMatch() ? juce::String ("MATCH   no reference yet")
                    : sw->sections().empty() ? "MATCH   tone moved towards  " + sw->matchRef.get() + "   (" + juce::String (juce::roundToInt (sw->matchAmount.get())) + " %)"
                    : "MATCH   " + juce::String ((int) sw->sections().size()) + (sw->sections().size() == 1 ? " section" : " sections") + "   at the playhead: " + ([this] { const auto v = sw->sections(); const int k = sw->sectionAt (sw->edit.getTransport().getPosition().inSeconds()); auto bar = [this] (double t) { return sw->edit.tempoSequence.toBarsAndBeats (te::TimePosition::fromSeconds (t)).bars + 1; };
                        return k == 0 ? juce::String ("everywhere else") : "section " + juce::String (k) + ", bars " + juce::String (bar (v[(size_t) k - 1].start)) + " to " + juce::String (bar (v[(size_t) k - 1].end)); }) ());
                mq.removeFromTop (4.0f); mq.removeFromLeft (22.0f); mq.removeFromBottom (13.0f);
                auto xFor = [&] (double hz) { return mq.getX() + mq.getWidth() * (float) (std::log (hz / 60.0) / std::log (20000.0 / 60.0)); };
                auto yFor = [&] (float db) { return mq.getCentreY() - db / 12.0f * mq.getHeight() * 0.5f; };
                g.setFont (Theme::font (8.0f));
                for (float d : { -9.0f, -6.0f, -3.0f, 0.0f, 3.0f, 6.0f, 9.0f })
                {
                    g.setColour (juce::Colours::white.withAlpha (d == 0.0f ? 0.3f : 0.08f)); g.drawHorizontalLine ((int) yFor (d), mq.getX(), mq.getRight());
                    g.setColour (juce::Colours::white.withAlpha (0.55f)); g.drawText ((d > 0 ? "+" : "") + juce::String ((int) d), (int) mq.getX() - 22, (int) yFor (d) - 5, 19, 10, juce::Justification::centredRight);
                }
                for (double f : { 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
                {
                    g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawVerticalLine ((int) xFor (f), mq.getY(), mq.getBottom());
                    g.setColour (juce::Colours::white.withAlpha (0.55f)); g.drawText (f >= 1000.0 ? juce::String ((int) (f / 1000.0)) + "k" : juce::String ((int) f), (int) xFor (f) - 14, (int) mq.getBottom() + 2, 28, 10, juce::Justification::centred);
                }
                if (sw->hasMatch())
                {
                    // the curve where the playhead is: a section's own, or the one for everywhere else (2.35: read from the
                    // playhead, so it is right when the song is stopped too); the other sections' curves are drawn faintly behind
                    const auto secs = sw->sections(); const int nowIdx = sw->sectionAt (sw->edit.getTransport().getPosition().inSeconds());
                    const auto b = nowIdx > 0 ? secs[(size_t) nowIdx - 1].gains : sw->matchBands(); const float amt = sw->matchAmount.get() / 100.0f;
                    for (int which = 0; which <= (int) secs.size(); ++which)
                    {
                        if (which == nowIdx) continue;
                        juce::Path q; for (int i = 0; i <= 120; ++i) { const double hz = 60.0 * std::pow (20000.0 / 60.0, i / 120.0); const float y = yFor ((float) juce::jlimit (-12.0, 12.0, sw->matchResponseDb (hz, which))); if (i == 0) q.startNewSubPath (xFor (hz), y); else q.lineTo (xFor (hz), y); }
                        g.setColour (juce::Colours::white.withAlpha (0.22f)); g.strokePath (q, juce::PathStrokeType (1.0f));
                        g.setFont (Theme::font (8.0f)); g.drawText (which == 0 ? juce::String ("else") : juce::String (which), juce::Rectangle<float> (mq.getRight() - 26.0f, yFor ((float) juce::jlimit (-12.0, 12.0, sw->matchResponseDb (9000.0, which))) - 11.0f, 24.0f, 9.0f).toNearestInt(), juce::Justification::centredRight);
                    }
                    juce::Path p; bool first = true;
                    for (int i = 0; i <= 120; ++i)
                    {
                        const double hz = 60.0 * std::pow (20000.0 / 60.0, i / 120.0); const float y = yFor ((float) juce::jlimit (-12.0, 12.0, sw->matchResponseDb (hz, nowIdx)));
                        if (first) { p.startNewSubPath (xFor (hz), y); first = false; } else p.lineTo (xFor (hz), y);
                    }
                    g.setColour (acc); g.strokePath (p, juce::PathStrokeType (2.0f));
                    float big = 0; int bigK = 0;
                    for (int k = 0; k < SirenMatch::numBands; ++k)
                    {
                        const float v = b[(size_t) k] * amt; if (std::abs (v) > std::abs (big)) { big = v; bigK = k; }
                        g.setColour (std::abs (b[(size_t) k]) >= SirenMatch::maxDb - 0.01f ? juce::Colour (0xffff5a4a) : juce::Colours::white.withAlpha (0.85f));
                        g.fillEllipse ((float) xFor (SirenMatch::centreHz (k)) - 2.0f, yFor (v) - 2.0f, 4.0f, 4.0f);
                    }
                    g.setColour (juce::Colours::white); g.setFont (Theme::font (9.0f, true));
                    g.drawText ((big > 0 ? "+" : "") + juce::String (big, 1) + " dB at " + ColourBits::hz ((float) SirenMatch::centreHz (bigK)), juce::Rectangle<float> ((float) xFor (SirenMatch::centreHz (bigK)) - 50.0f, yFor (big) + (big > 0 ? -14.0f : 4.0f), 100.0f, 11.0f).toNearestInt(), juce::Justification::centred);
                }
                else { g.setColour (juce::Colours::white.withAlpha (0.5f)); g.setFont (Theme::font (9.5f)); g.drawFittedText ("MATCH compares this take, after the chain, with a reference vocal you choose and equalises the difference in tone (24 bands, never more than 9 dB). Do it last.", mq.withHeight (mq.getHeight() * 0.44f).reduced (30.0f, 4.0f).toNearestInt(), juce::Justification::centred, 4); }
            }
            auto hq = heardBox.reduced (12.0f, 8.0f);
            ColourBits::caption (g, hq.removeFromTop (14.0f), "WHAT IT HEARD" + (sw->lastHeard.ok ? "   " + sw->lastHeard.file : juce::String()));
            hq.removeFromTop (2.0f);
            const auto txt = sw->heard.get();
            g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 11.0f, juce::Font::plain)));
            if (txt.isEmpty()) { g.setColour (juce::Colours::white.withAlpha (0.5f)); g.drawFittedText ("Press LISTEN: it reads the vocal on this track and measures its level, how even it is, how bright it is, the room, hum and ess. It changes nothing.", hq.toNearestInt(), juce::Justification::topLeft, 5); }
            else { g.setColour (juce::Colours::white.withAlpha (0.88f)); for (auto& ln : juce::StringArray::fromLines (txt)) { if (hq.getHeight() < 13.0f) break; g.drawText (ln, hq.removeFromTop (14.0f).toNearestInt(), juce::Justification::centredLeft); } }
            auto fq = r.reduced (12.0f, 8.0f);
            ColourBits::caption (g, fq.removeFromTop (14.0f), "WHAT FIT CHANGED, AND THE NUMBER BEHIND EACH");
            fq.removeFromTop (2.0f);
            g.setFont (Theme::font (10.0f));
            if (sw->lastFit.isEmpty()) { g.setColour (juce::Colours::white.withAlpha (0.5f)); g.drawFittedText ("Press FIT: it listens, then sets the input level, the clean-up, the de-esser, the low cut, the air and the compressor to what it measured - and lists every change here with its reason. UNDO brings the chain back.", fq.toNearestInt(), juce::Justification::topLeft, 5); }
            else for (auto& ln : sw->lastFit) { if (fq.getHeight() < 13.0f) break; const int lines = ln.length() > 62 ? (ln.length() > 124 ? 3 : 2) : 1; g.setColour (juce::Colours::white.withAlpha (0.88f)); g.drawFittedText (ln, fq.removeFromTop (13.0f * (float) lines + 2.0f).toNearestInt(), juce::Justification::topLeft, lines); }
            // read-out
            ColourBits::panel (g, read, acc, true);
            auto q = read.reduced (12.0f, 8.0f);
            ColourBits::caption (g, q.removeFromTop (14.0f), "STYLE");
            const auto sn = sw->styleName();
            g.setColour (juce::Colours::white); g.setFont (Theme::font (15.0f, true));
            g.drawFittedText (sn.fromLastOccurrenceOf ("| ", false, false), q.removeFromTop (38.0f).toNearestInt(), juce::Justification::centredLeft, 2);
            ColourBits::line (g, q.removeFromTop (15.0f), sn.contains ("|") ? sn.upToFirstOccurrenceOf (" |", false, false) + (sw->loadedStyleEdited ? "   (fitted)" : "") : juce::String ("Your own chain"));
            int onCount = 0; for (int i = 0; i < 8; ++i) onCount += sw->stageOn (i) ? 1 : 0;
            ColourBits::line (g, q.removeFromTop (15.0f), juce::String (onCount) + " of 8 stages on   delay " + juce::String (sw->getLatencySeconds() * 1000.0, 1) + " ms");
            if (auto* tu = sw->tuner()) ColourBits::line (g, q.removeFromTop (15.0f), "Key  " + SqScales::noteNames()[juce::jlimit (0, 11, tu->keyRoot.get())] + " " + SqTunePlugin::scaleNames()[juce::jlimit (0, SqTunePlugin::scaleNames().size() - 1, tu->scaleIndex.get())]);
            else ColourBits::line (g, q.removeFromTop (15.0f), "No tuner in this chain");
            q.removeFromTop (6.0f);
            auto meter = [&] (const char* lab, float v)
            {
                auto row = q.removeFromTop (14.0f); q.removeFromTop (4.0f);
                const float db = juce::Decibels::gainToDecibels (v, -60.0f);
                g.setColour (juce::Colours::white.withAlpha (0.6f)); g.setFont (Theme::font (8.5f, true)); g.drawText (lab, row.removeFromLeft (26.0f).toNearestInt(), juce::Justification::centredLeft);
                g.setColour (juce::Colours::white.withAlpha (0.85f)); g.setFont (Theme::font (9.0f)); g.drawText (db <= -59.5f ? juce::String ("-inf") : juce::String (db, 1) + " dB", row.removeFromRight (52.0f).toNearestInt(), juce::Justification::centredRight);
                g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (row, 3.0f);
                g.setColour (db > -1.0f ? juce::Colour (0xffff5a4a) : acc); g.fillRoundedRectangle (row.withWidth (row.getWidth() * juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f)), 3.0f);
                for (float d : { -48.0f, -36.0f, -24.0f, -12.0f }) { g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRect (row.getX() + row.getWidth() * (d + 60.0f) / 60.0f, row.getY(), 1.0f, row.getHeight()); }
            };
            meter ("IN", in); meter ("OUT", out);
            q.removeFromTop (4.0f);
            static const char* bl[4] = { "LISTEN", "FIT TO THIS VOICE", "UNDO", "MATCH A REFERENCE..." };
            const float bh = juce::jlimit (16.0f, 26.0f, (q.getHeight() - 22.0f) / 4.0f - 4.0f);
            for (int i = 0; i < 4; ++i)
            {
                auto b = q.removeFromTop (bh); q.removeFromTop (4.0f); btns[(size_t) i] = b;
                const bool live = i != 2 || sw->canUndo();
                g.setColour (i == 1 ? acc.withAlpha (hoverBtn == i ? 0.95f : 0.75f) : juce::Colours::white.withAlpha (hoverBtn == i && live ? 0.2f : 0.1f)); g.fillRoundedRectangle (b, 6.0f);
                g.setColour (i == 1 ? juce::Colours::black.withAlpha (0.9f) : juce::Colours::white.withAlpha (live ? 0.9f : 0.35f)); g.setFont (Theme::font (10.5f, true));
                g.drawText (bl[i], b.toNearestInt(), juce::Justification::centred);
            }
            g.setColour (juce::Colours::white.withAlpha (0.6f)); g.setFont (Theme::font (8.5f));
            g.drawFittedText (note, q.toNearestInt(), juce::Justification::topLeft, 2);
        }
    };
