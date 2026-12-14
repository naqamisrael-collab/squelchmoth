// Squelchmoth 2.22 - Claude's `mimic` tool. Included inside the McpTools class body (after McpToolsSwarm.h).

void registerMimicTools()
{
    add ("mimic",
         "Mimic (Beat Lab Expansion): mouth drums and creatures made by a modelled throat and mouth - no samples. Write the beat as MIDI notes on its track. The drums: 36 Deep Kick, 35 Punch Kick, "
         "38 Lip Snare, 40 K Snare, 39 Inward Snare, 37 Rimshot, 42 Closed Hat, 44 Half Hat, 46 Open Hat (a closed or half hat cuts an open one), 45 Tongue Click, 43 Lip Pop, 49 Crash, "
         "47 Lip Roll, 48 Throat Bass, 50 Hum, 51 Siren (47, 48, 50 and 51 last as long as the note). The creatures: 60 Songbird, 61 Frog, 62 Wolf, 63 Big Cat, 64 Owl, 65 Seal, 66 Monkey, 67 Monster "
         "(62, 63 and 67 hold while the note is down). Velocity is how hard the mouth blows. No latency. action: add (on an instrument track; optional preset), get, set, pad, audition, preset (name or 'list'), open.\n"
         " pad: 'pad' (name or note number) with any of tune (-12..12 st), decay (25-300 %), level (-24..12 dB), pan (-100..100).\n"
         " set: 'params' object: air (%), throat (-3..3 cm on every mouth), punch (0-200 %), variation (0-100 %: how different one hit is from the next), proximity (0-12 dB of low end, the microphone close up), "
         "presence (-6..9 dB at 3.5 kHz), squeeze (0-100 %: the compressor), room (%), roomSize (%), width (%), level (dB).\n"
         " audition: 'pad' - plays it once.\n"
         " beat: writes a ready-made beat as a MIDI clip on this track - 'style' (Boom Bap, Trap, Trap Half-Time, Drill, Jersey Club, House, Garage 2-Step, Drum And Bass, Reggaeton, Afrobeats, Dancehall, Funk, Rock, "
         "Slow Jam, Lo-Fi, Phonk, Beatbox Showcase; 'list' names them with their tempos), 'bars' (1-64, default 4; every fourth bar is a fill), 'start_bar' (default 1), set_tempo true to set the session to the style's BPM. "
         "The same style and length always give the same notes; edit them afterwards like any clip.\n"
         " from_audio: 'path' to a recording of beatboxing (or any one-sound-at-a-time drum part) - finds the hits and writes them as a clip on this track: a hit that is mostly under 150 Hz is a kick, mostly over 5 kHz "
         "a hat (open if it rings past 150 ms), anything else a snare. start_bar (default 1); quantize (default true) puts each hit on the nearest sixteenth of the session tempo - set the tempo first. "
         "It hears three kinds of sound, not sixteen, and two at once as one.\n"
         " step: toggles one hit in the bar - 'pad' (name or note), 'bar' (default 1), 'step' (1-16). Makes a one-bar clip when the bar has none. The face has the same thing as a grid (STEP GRID).",
         R"json({"type":"object","properties":{"track":{"type":["string","integer"]},"action":{"type":"string","enum":["add","get","set","pad","audition","beat","from_audio","step","preset","open"]},
            "params":{"type":"object"},"pad":{"type":["string","integer"]},"tune":{"type":"number"},"decay":{"type":"number"},"level":{"type":"number"},"pan":{"type":"number"},"preset":{"type":"string"},"style":{"type":"string"},"bars":{"type":"integer"},"start_bar":{"type":"number"},"set_tempo":{"type":"boolean"},"path":{"type":"string"},"quantize":{"type":"boolean"},"bar":{"type":"integer"},"step":{"type":"integer"}},"required":["track","action"]})json",
         [this] (const juce::var& a) -> ToolResult
         {
             using P = SqSynth::SqMimicPlugin;
             auto describe = [] (P& m) -> juce::var
             {
                 juce::var o (new juce::DynamicObject()); auto& bk = m.synthBank();
                 set (o, "plugin", "Mimic");
                 juce::var ps (new juce::DynamicObject());
                 for (int i = P::air; i < P::numParams; ++i) set (ps, bk.specs[(size_t) i].id, bk.params[(size_t) i]->getCurrentValue());
                 set (o, "params", ps);
                 juce::Array<juce::var> pads;
                 for (int i = 0; i < P::numPads; ++i)
                 {
                     juce::var v (new juce::DynamicObject()); set (v, "pad", P::padName (i)); set (v, "note", P::noteForPad (i)); set (v, "kind", i < SqTract::numDrums ? "drum" : "creature");
                     set (v, "tune_st", bk[(size_t) P::pp (i, P::pTune)]); set (v, "decay_pct", bk[(size_t) P::pp (i, P::pDecay)]); set (v, "level_db", bk[(size_t) P::pp (i, P::pLevel)]); set (v, "pan", bk[(size_t) P::pp (i, P::pPan)]);
                     pads.add (v);
                 }
                 if (m.lastBeat.isNotEmpty()) set (o, "last_beat_written", m.lastBeat);
                 set (o, "pads", pads); set (o, "latency_ms", 0); set (o, "compressor_db", m.compressionDb()); set (o, "voices_sounding", m.activeVoiceCount());
                 return o;
             };
             return smallTool<P> (a, "Mimic", "Mimic", describe, [this, &a] (P& m, const juce::String& action) -> ToolResult
             {
                 auto& bk = m.synthBank();
                 auto setP = [&] (int id, double x) { auto& p = *bk.params[(size_t) id]; p.setParameter ((float) juce::jlimit ((double) p.valueRange.start, (double) p.valueRange.end, x), juce::sendNotification); };
                 auto findPad = [&] () -> int
                 {
                     const auto v = a["pad"]; if (v.isInt() || v.isDouble() || v.isInt64()) { const int byNote = P::padForNote ((int) v); return byNote; }
                     const auto want = v.toString().trim(); if (want.containsOnly ("0123456789") && want.isNotEmpty()) return P::padForNote (want.getIntValue());
                     for (int i = 0; i < P::numPads; ++i) if (P::padName (i).equalsIgnoreCase (want)) return i;
                     for (int i = 0; i < P::numPads; ++i) if (P::padName (i).containsIgnoreCase (want) && want.isNotEmpty()) return i;
                     return -1;
                 };
                 if (action == "set")
                 {
                     if (auto* obj = a["params"].getDynamicObject())
                         for (auto& pr : obj->getProperties())
                         {
                             const auto key = pr.name.toString(); int found = -1;
                             for (size_t i = 0; i < bk.specs.size(); ++i) if (key.equalsIgnoreCase (bk.specs[i].id) || key.equalsIgnoreCase (bk.specs[i].name)) found = (int) i;
                             if (found < 0) return ToolResult::error ("Unknown Mimic parameter '" + key + "'");
                             setP (found, (double) pr.value);
                         }
                     return ToolResult::ok (juce::String());
                 }
                 if (action == "beat")
                 {
                     const auto want = str (a, "style");
                     if (want.isEmpty() || want.equalsIgnoreCase ("list"))
                     { juce::StringArray l; for (auto& st : MimicPatterns::styles()) l.add (juce::String (st.name) + " (" + juce::String (st.bpm) + " BPM)"); return ToolResult::error ("Give a style: " + l.joinIntoString (", ")); }
                     const int k = MimicPatterns::find (want.toStdString());
                     if (k < 0) return ToolResult::error ("No beat called '" + want + "'. action beat with style 'list' names them.");
                     const int bars = has (a, "bars") ? (int) a["bars"] : 4;
                     const double startBeat = (juce::jmax (1.0, has (a, "start_bar") ? (double) a["start_bar"] : 1.0) - 1.0) * 4.0;
                     if (m.writeBeat (k, bars, std::floor (startBeat / 4.0) * 4.0, flag (a, "set_tempo")) == 0) return ToolResult::error ("Mimic is not on a track that can hold a MIDI clip");
                     if (ui.refresh) ui.refresh();
                     return ToolResult::ok (juce::String());
                 }
                 if (action == "from_audio")
                 {
                     if (! has (a, "path")) return ToolResult::error ("from_audio needs 'path': the recording");
                     juce::String e; int counts[4]; const double startBeat = std::floor ((juce::jmax (1.0, has (a, "start_bar") ? (double) a["start_bar"] : 1.0) - 1.0)) * 4.0;
                     if (m.writeFromAudio (juce::File (str (a, "path")), startBeat, flag (a, "quantize", true), e, counts) < 0) return ToolResult::error (e);
                     if (ui.refresh) ui.refresh();
                     return ToolResult::ok (juce::String());
                 }
                 if (action == "step")
                 {
                     const int pad = findPad(); if (pad < 0) return ToolResult::error ("step: 'pad' is a name (e.g. 'K Snare') or its note number");
                     const int step = has (a, "step") ? (int) a["step"] : 0, bar = juce::jmax (1, has (a, "bar") ? (int) a["bar"] : 1);
                     if (step < 1 || step > 16) return ToolResult::error ("step must be 1-16");
                     m.lastBeat = juce::String (m.toggleStep (pad, bar - 1, step - 1) ? "put " : "took ") + P::padName (pad) + " at bar " + juce::String (bar) + " step " + juce::String (step);
                     if (ui.refresh) ui.refresh();
                     return ToolResult::ok (juce::String());
                 }
                 if (action == "pad" || action == "audition")
                 {
                     const int pad = findPad(); if (pad < 0) return ToolResult::error ("pad: a name (e.g. 'K Snare') or its note number - see get for the list");
                     if (action == "audition") { m.audition (pad); return ToolResult::ok (juce::String()); }
                     if (has (a, "tune")) setP (P::pp (pad, P::pTune), num (a, "tune")); if (has (a, "decay")) setP (P::pp (pad, P::pDecay), num (a, "decay"));
                     if (has (a, "level")) setP (P::pp (pad, P::pLevel), num (a, "level")); if (has (a, "pan")) setP (P::pp (pad, P::pPan), num (a, "pan"));
                     return ToolResult::ok (juce::String());
                 }
                 return ToolResult::error ("Unknown action '" + action + "': add, get, set, pad, audition, beat, from_audio, step, preset, open");
             });
         });
}
