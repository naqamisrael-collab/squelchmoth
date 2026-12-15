// Squelchmoth 2.23 - Claude's `sirenwing` tool. Included inside the McpTools class body (after McpToolsMimic.h).

void registerSirenwingTools()
{
    add ("sirenwing",
         "Sirenwing (Vocal Suite): the whole vocal chain in one plug-in. Eight stages in mixing order - 1 Clean, 2 Tune, 3 De-Ess, 4 Tone, 5 Dynamics, 6 Colour, 7 Doubles, 8 Space - each holding a full "
         "Vocal Suite processor with one of its presets. Put it on the vocal's audio track. action: add (optional style), get, styles, style, listen, fit, match, match_clear, stage, key, set, undo, open.\n"
         " styles: the 169 styles by bank (optional 'bank' to see one bank with what each style is for). Banks: Melodic Rap, Trap And Street, Drill, Rap No Tune, R&B, Pop, Afrobeats, Latin, "
         "Dancehall And Reggae, Rock And Emo, Country And Folk, Gospel And Soul, Backing, Ad-Libs And Throws, Effects And Characters, Fix It, Natural. Styles are named for the sound, never for a person: "
         "when asked for 'the sound of' an artist, pick the style by what that record does (hard tune or none, dry or wet, doubles, dark or bright) and say which style you chose and why.\n"
         " style: 'style' name - sets all eight stages. The song's key stays on the tuner.\n"
         " listen: measures the vocal on this track (its longest audio clip, or 'path') and changes nothing: level of the loud lines, peak, loud-to-quiet range, brightness, and - when it finds pitch - noise floor, hum, "
         "how far the gaps fall, ess share, low end over mids, pops, clipped samples, note range.\n"
         " fit: listens, then sets Input so loud lines reach -18 dBFS, picks the clean-up for the noise / hum / room it measured, moves the de-esser's range, the low cut, the air and the compressor threshold - "
         "fixed written rules, and it returns every change with the number that caused it. Run it after choosing the style. undo brings back the chain from before the last style, fit or stage change.\n"
         " stage: 'stage' (1-8 or its name) with any of on (bool), plugin (any Signature effect; 'Empty' clears it), preset (of that plug-in), params (object: that plug-in's parameter names to values, e.g. "
         "{\"Retune Speed\": 15} on Tune, {\"Threshold 1\": -22} on Dynamics, {\"Mix\": 18} on Space), open (bool: show that plug-in's window).\n"
         " key: root ('F#'), scale ('minor'), or detect:true to read the key from the session; session:true also makes it the session key. Applies to the tuner in the chain.\n"
         " match: 'path' to a reference vocal (an isolated vocal - a full mix would pull the tone towards the band). It runs this track's take through the chain as it is now, compares the long-term tone of the two in 24 "
         "third-octave bands (80 Hz - 16 kHz) over the sung parts, and sets a Match equaliser at the end of the chain to the difference, held inside +-9 dB. It matches tone only: not the voice, tuning, dynamics or space. "
         "Do it last - choosing another style clears it. Returns the curve. match_clear removes it. To match one SECTION (a chorus to a chorus) give ref_start_seconds / ref_end_seconds and "
         "take_start_seconds / take_end_seconds. centre:true takes only the middle of a stereo reference (same level and phase in both channels), leaving out what is panned to the sides - use it when the "
         "reference is a full mix; a bass and a snare in the middle still count, so an isolated vocal is still better. "
         "A curve FOR PART OF THE SONG: give section_start_bar and section_end_bar (the bar it stops before) and the curve is kept for those bars only - the take is measured over those bars, and the "
         "equaliser fades to that curve over an eighth of a second as the song reaches them and back as it leaves. Up to 8 sections; a new one replaces what it overlaps; the curve made without a section "
         "is the one for everywhere else (flat if there is none). Give ref_start_seconds / ref_end_seconds with it to pick the same part of the reference. match_clear with section:N (1 = the earliest) takes away that one section's curve and leaves the rest.\n"
         " set: input, output (dB), mix (%), match_amount (0-100 % of the curve).",
         R"json({"type":"object","properties":{"track":{"type":["string","integer"]},"action":{"type":"string","enum":["add","get","styles","style","preset","listen","fit","match","match_clear","stage","key","set","undo","open"]},
            "style":{"type":"string"},"preset":{"type":"string"},"bank":{"type":"string"},"path":{"type":"string"},"stage":{"type":["string","integer"]},"on":{"type":"boolean"},"plugin":{"type":"string"},
            "params":{"type":"object"},"open":{"type":"boolean"},"root":{"type":["string","integer"]},"scale":{"type":"string"},"detect":{"type":"boolean"},"session":{"type":"boolean"},
            "input":{"type":"number"},"output":{"type":"number"},"mix":{"type":"number"},"match_amount":{"type":"number"},"ref_start_seconds":{"type":"number"},"section_start_bar":{"type":"number"},"section":{"type":"integer"},"section_end_bar":{"type":"number"},"ref_end_seconds":{"type":"number"},"take_start_seconds":{"type":"number"},"take_end_seconds":{"type":"number"},"centre":{"type":"boolean"}},"required":["action"]})json",
         [this] (const juce::var& a) -> ToolResult
         {
             using P = SqSirenwingPlugin;
             const auto action0 = str (a, "action").toLowerCase();
             if (action0 == "styles")
             {
                 const auto want = str (a, "bank");
                 juce::String s; juce::String last; int n = 0;
                 for (auto& st : SirenStyles::styles())
                 {
                     const juce::String cat (st.category), nm = juce::String (st.name).fromFirstOccurrenceOf (" | ", false, false);
                     if (want.isNotEmpty()) { if (! cat.containsIgnoreCase (want)) continue; s << nm << " - " << st.description << "\n"; ++n; continue; }
                     if (cat != last) { s << (last.isEmpty() ? "" : "\n") << cat << ": "; last = cat; } else s << ", ";
                     s << nm; ++n;
                 }
                 if (n == 0) return ToolResult::error ("No bank called '" + want + "'");
                 return ToolResult::ok (s + (want.isEmpty() ? "\n\n" + juce::String (n) + " styles. Ask for one bank to see what each style is for." : juce::String()));
             }
             auto describe = [this] (P& w) -> juce::var
             {
                 juce::var o (new juce::DynamicObject());
                 set (o, "plugin", "Sirenwing"); set (o, "style", w.styleName()); set (o, "fitted", w.loadedStyleEdited);
                 juce::Array<juce::var> st; const auto names = P::stageNames();
                 for (int i = 0; i < P::numStages; ++i)
                 {
                     juce::var v (new juce::DynamicObject()); const auto si = w.slotInfo (i);
                     set (v, "stage", i + 1); set (v, "name", names[i]); set (v, "plugin", si.name.isEmpty() ? juce::String ("(empty)") : si.name);
                     if (si.name.isNotEmpty()) { set (v, "preset", si.preset); set (v, "on", w.stageOn (i)); if (! si.allowed) set (v, "locked_by", si.lockedBy); }
                     st.add (v);
                 }
                 set (o, "stages", st);
                 set (o, "input_db", w.bank[P::input]); set (o, "output_db", w.bank[P::output]); set (o, "mix_pct", w.bank[P::mix]);
                 set (o, "latency_ms", std::round (w.getLatencySeconds() * 10000.0) / 10.0);
                 if (auto* tu = w.tuner()) set (o, "key", SqScales::noteNames()[juce::jlimit (0, 11, tu->keyRoot.get())] + " " + SqTunePlugin::scaleNames()[juce::jlimit (0, SqTunePlugin::scaleNames().size() - 1, tu->scaleIndex.get())]);
                 if (w.lastHeard.ok) set (o, "heard", SirenListen::toVar (w.lastHeard));
                 if (! w.lastFit.isEmpty()) { juce::Array<juce::var> f; for (auto& l : w.lastFit) f.add (l); set (o, "fit_changes", f); }
                 if (w.hasMatch())
                 {
                     juce::var m (new juce::DynamicObject()); set (m, "reference", w.matchRef.get()); set (m, "amount_pct", w.matchAmount.get());
                     juce::Array<juce::var> cv; const auto b = w.matchBands(); float big = 0; double bigHz = 0; int held = 0;
                     for (int k = 0; k < SirenMatch::numBands; ++k)
                     {
                         juce::var e (new juce::DynamicObject()); set (e, "hz", juce::roundToInt (SirenMatch::centreHz (k))); set (e, "db", std::round (b[(size_t) k] * 10.0f) / 10.0f); cv.add (e);
                         if (std::abs (b[(size_t) k]) > std::abs (big)) { big = b[(size_t) k]; bigHz = SirenMatch::centreHz (k); }
                         if (std::abs (b[(size_t) k]) >= SirenMatch::maxDb - 0.01f) ++held;
                     }
                     set (m, "curve", cv); set (m, "biggest_move_db", std::round (big * 10.0f) / 10.0f); set (m, "biggest_move_hz", juce::roundToInt (bigHz));
                     set (m, "bands_held_at_limit", held);
                     if (held > 0) set (m, "warning", juce::String (held) + " band(s) wanted more than 9 dB and were held there: the two recordings differ by more than tone (another microphone, a full mix as the reference, or a band one of them does not reach)");
                     juce::Array<juce::var> secs;
                     for (auto& sc : w.sections())
                     {
                         juce::var e (new juce::DynamicObject()); set (e, "start_bar", std::round (session.timeToBar (te::TimePosition::fromSeconds (sc.start)) * 100.0) / 100.0); set (e, "end_bar", std::round (session.timeToBar (te::TimePosition::fromSeconds (sc.end)) * 100.0) / 100.0);
                         set (e, "reference", sc.ref); float bg = 0; double bh = 0; for (int k = 0; k < SirenMatch::numBands; ++k) if (std::abs (sc.gains[(size_t) k]) > std::abs (bg)) { bg = sc.gains[(size_t) k]; bh = SirenMatch::centreHz (k); }
                         set (e, "biggest_move_db", std::round (bg * 10.0f) / 10.0f); set (e, "biggest_move_hz", juce::roundToInt (bh)); secs.add (e);
                     }
                     if (! secs.isEmpty()) { set (m, "sections", secs); set (m, "curve_playing_now", w.sectionPlaying() == 0 ? juce::String ("everywhere else") : "section " + juce::String (w.sectionPlaying())); }
                     set (o, "match", m);
                 }
                 set (o, "can_undo", w.canUndo());
                 return o;
             };
             return smallTool<P> (a, "Sirenwing", "Sirenwing", describe, [this, &a] (P& w, const juce::String& action) -> ToolResult
             {
                 auto stageArg = [&] () -> int
                 {
                     const auto v = a["stage"];
                     if (v.isInt() || v.isDouble()) return (int) v - 1;
                     const auto s = v.toString().trim(); if (s.isEmpty()) return -1;
                     if (s.containsOnly ("0123456789")) return s.getIntValue() - 1;
                     const auto names = P::stageNames();
                     for (int i = 0; i < names.size(); ++i) if (names[i].equalsIgnoreCase (s) || names[i].removeCharacters ("-").equalsIgnoreCase (s.removeCharacters ("- "))) return i;
                     if (s.equalsIgnoreCase ("eq")) return P::tone; if (s.startsWithIgnoreCase ("comp")) return P::dynamics; if (s.startsWithIgnoreCase ("reverb") || s.equalsIgnoreCase ("fx")) return P::space;
                     return -1;
                 };
                 if (action == "style")
                 {
                     const auto want = has (a, "style") ? str (a, "style") : str (a, "preset");
                     const int k = P::findStyle (want);
                     if (k < 0) return ToolResult::error ("No style called '" + want + "'. action styles lists them.");
                     w.applyStyle (k); return ToolResult::ok ({});
                 }
                 if (action == "listen" || action == "fit")
                 {
                     SirenListen::Heard h;
                     const auto e = w.listen (h, has (a, "path") ? juce::File (str (a, "path")) : juce::File());
                     if (e.isNotEmpty()) return ToolResult::error (e);
                     if (action == "fit") w.fit (h); else w.lastFit.clear();
                     return ToolResult::ok ({});
                 }
                 if (action == "match")
                 {
                     if (! has (a, "path")) return ToolResult::error ("match needs 'path': the reference vocal's audio file");
                     if (has (a, "match_amount")) w.matchAmount.setValue ((float) juce::jlimit (0.0, 100.0, (double) a["match_amount"]), &session.edit->getUndoManager());
                     SqSirenwingPlugin::MatchReport rep;
                     SqSirenwingPlugin::MatchRange mr; auto dn = [&] (const char* k) { return has (a, k) ? (double) a[k] : 0.0; };
                     mr.refStart = dn ("ref_start_seconds"); mr.refEnd = dn ("ref_end_seconds"); mr.takeStart = dn ("take_start_seconds"); mr.takeEnd = dn ("take_end_seconds"); mr.centre = flag (a, "centre");
                     if (has (a, "section_start_bar") || has (a, "section_end_bar"))
                     {
                         if (! has (a, "section_start_bar") || ! has (a, "section_end_bar") || (double) a["section_end_bar"] <= (double) a["section_start_bar"]) return ToolResult::error ("A section needs section_start_bar and a later section_end_bar (the bar it stops before)");
                         mr.secStart = session.barToTime ((double) a["section_start_bar"]).inSeconds(); mr.secEnd = session.barToTime ((double) a["section_end_bar"]).inSeconds();
                     }
                     if (auto e = w.matchTo (juce::File (str (a, "path")), rep, {}, mr); e.isNotEmpty()) return ToolResult::error (e);
                     return ToolResult::ok ({});
                 }
                 if (action == "match_clear")
                 {
                     if (has (a, "section")) { const int n = (int) a["section"]; if (! w.removeSection (n)) return ToolResult::error ("There is no section " + juce::String (n) + " (there " + ((int) w.sections().size() == 1 ? juce::String ("is 1 section") : "are " + juce::String ((int) w.sections().size()) + " sections") + "; they are numbered from the earliest)"); return ToolResult::ok ({}); }
                     w.clearMatch(); return ToolResult::ok ({});
                 }
                 if (action == "undo") { if (! w.undoLast()) return ToolResult::error ("Nothing to bring back"); return ToolResult::ok ({}); }
                 if (action == "set")
                 {
                     auto setB = [&] (const char* key, int id) { if (has (a, key)) { auto& p = *w.bank.params[(size_t) id]; p.setParameter (p.getValueRange().clipValue ((float) (double) a[key]), juce::sendNotification); } };
                     setB ("input", P::input); setB ("output", P::output); setB ("mix", P::mix);
                     if (has (a, "match_amount")) w.matchAmount.setValue ((float) juce::jlimit (0.0, 100.0, (double) a["match_amount"]), &session.edit->getUndoManager());
                     return ToolResult::ok ({});
                 }
                 if (action == "key")
                 {
                     auto* tu = w.tuner();
                     if (tu == nullptr) return ToolResult::error ("There is no tuner in this chain. Put Moth Tune in the Tune stage first (action stage, stage 2, plugin 'Moth Tune').");
                     auto* um = &session.edit->getUndoManager();
                     if (flag (a, "detect")) { auto k = TuneGraph::detectKey (*session.edit, tu); TuneGraph::applyKey (*session.edit, tu, k); return ToolResult::ok ({}); }
                     if (has (a, "root")) tu->keyRoot.setValue (pitchClassArg (a["root"]), um);
                     if (has (a, "scale")) applyTuneSetting (*tu, "scale", a["scale"]);
                     if (flag (a, "session")) { session.edit->state.setProperty ("sqmKeyRoot", tu->keyRoot.get(), um); session.edit->state.setProperty ("sqmKeyScale", tu->scaleIndex.get(), um); }
                     return ToolResult::ok ({});
                 }
                 if (action == "stage")
                 {
                     const int i = stageArg();
                     if (i < 0 || i >= P::numStages) return ToolResult::error ("stage must be 1-8 or one of " + P::stageNames().joinIntoString (", "));
                     if (has (a, "plugin"))
                     {
                         if (auto e = w.setStage (i, str (a, "plugin"), str (a, "preset")); e.isNotEmpty()) return ToolResult::error (e);
                     }
                     else if (has (a, "preset"))
                     {
                         const auto si = w.slotInfo (i);
                         if (si.name.isEmpty()) return ToolResult::error (P::stageNames()[i] + " is empty - give a plugin with the preset");
                         if (auto e = w.setStage (i, si.name, str (a, "preset")); e.isNotEmpty()) return ToolResult::error (e);
                         if (w.slotInfo (i).preset.isEmpty()) return ToolResult::error (si.name + " has no preset matching '" + str (a, "preset") + "'");
                     }
                     auto* sp = w.slotPlugin (i);
                     if (has (a, "on")) { if (sp == nullptr) return ToolResult::error (P::stageNames()[i] + " is empty"); w.setStageOn (i, flag (a, "on")); }
                     if (a["params"].isObject())
                     {
                         if (sp == nullptr) return ToolResult::error (P::stageNames()[i] + " is empty");
                         juce::StringArray bad;
                         for (auto& pr : a["params"].getDynamicObject()->getProperties())
                         {
                             if (auto* tu = dynamic_cast<SqTunePlugin*> (sp); tu != nullptr && P::findParam (*sp, pr.name.toString()) == nullptr)
                             { if (auto e = applyTuneSetting (*tu, pr.name.toString(), pr.value); e.isNotEmpty()) bad.add (e); continue; }
                             if (auto* ap = P::findParam (*sp, pr.name.toString())) ap->setParameter (ap->getValueRange().clipValue ((float) (double) pr.value), juce::sendNotification);
                             else bad.add (pr.name.toString());
                         }
                         if (! bad.isEmpty())
                         {
                             juce::StringArray have; for (auto ap : sp->getAutomatableParameters()) have.add (ap->getParameterName());
                             return ToolResult::error ("Not parameters of " + w.slotInfo (i).name + ": " + bad.joinIntoString (", ") + ". It has: " + have.joinIntoString (", "));
                         }
                     }
                     if (flag (a, "open") && sp != nullptr) sp->showWindowExplicitly();
                     return ToolResult::ok ({});
                 }
                 return ToolResult::error ("action must be add, get, styles, style, listen, fit, match, match_clear, stage, key, set, undo or open");
             });
         });
}
