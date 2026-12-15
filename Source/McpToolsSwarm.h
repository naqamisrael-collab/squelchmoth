// Squelchmoth 2.21 - Claude's `swarm_choir` tool. Included inside the McpTools class body (after McpToolsSylph.h).

void registerSwarmTools()
{
    add ("swarm_choir",
         "Swarm Choir (Instrument Collection): a choir in which every singer is a modelled throat and mouth of their own - no samples, not a chorus effect. Up to 16 singers at once; each note brings on "
         "'singers' of them (1-4), each a different throat length, entering at a different moment, tuned a few cents apart, with their own vibrato and place on the stage. Play chords: a chord sings ONE syllable "
         "together (notes within 35 ms). action: add (on an instrument track; optional preset), get, set, words, restart, preset (name or 'list'), open.\n"
         " words: 'text' = the lyric (126,000-word dictionary, then rules; [AA M EH N] spells the sounds; '~' holds the vowel before it over another chord). The result lists the syllables in order - write one "
         "chord per syllable. While the song plays, a chord in a clip sings the syllable of its own place in the track.\n"
         " set: 'params' object, values in units: section (0 mixed by pitch - low notes go to big voices, 1 sopranos, 2 altos, 3 tenors, 4 basses, 5 children), singers (1-4 to a note; 4 notes x 4 = all 16), "
         "body (-2.5..2.5 cm on every throat), sizeSpread (%), tuneSpread (0-35 cents), tightness (0-60 ms: how far apart they come in; 0 = machine-tight), air, effort, breath, bright (dB), ring, nasal, "
         "vowel (0-11, with no words), vibRate (Hz), vibDepth (cents), vibDelay (ms), vibAgree (0 = everyone's own vibrato, 100 = in step), scoop, drift (cents), attack, release (ms), consonants (%), "
         "speed (%), velSens, spread (stage width %), room (%), roomSize (%), width (%), level (dB).\n"
         " Harmony: set harmony to a name or number - off, octaves, third above, third below, sixth below, triad above, triad below, seventh, fifths, four parts (the played note on top, two parts and a bass under it, all moving with it), voice led (the played note is the tune; a chord of the key is chosen for it and the alto, tenor and bass each move the least they can to reach it, so the parts do not all slide in parallel; play one line at a time, in the key. Notes written in a clip are planned as a whole line - each chord chosen for where the tune goes next, coming to rest on the home chord where a phrase ends (a rest of a beat or more) - and 'get' lists them as voice_led_chords; notes played live are harmonised one at a time) - key and scale name the key (key 'auto' reads it off the notes written in this track's clips - major or minor - and says when it was a close call) - "
         "with key ('A', 'F#') and scale ('major', 'minor', 'dorian', 'mixolydian' or 'harmonic minor'). Then ONE played note sings the whole chord in the key; a note outside the key keeps its distance from the scale note under it. Each part uses 'singers' voices, "
         "16 in all: with four parts keep singers at 1-2 or play one note at a time.",
         R"json({"type":"object","properties":{"track":{"type":["string","integer"]},"action":{"type":"string","enum":["add","get","set","words","restart","preset","open"]},
            "params":{"type":"object"},"text":{"type":"string"},"preset":{"type":"string"}},"required":["track","action"]})json",
         [this] (const juce::var& a) -> ToolResult
         {
             using P = SqSynth::SqSwarmChoirPlugin;
             auto describe = [] (P& m) -> juce::var
             {
                 juce::var o (new juce::DynamicObject()); auto& bk = m.synthBank();
                 set (o, "plugin", "Swarm Choir");
                 juce::var ps (new juce::DynamicObject());
                 for (size_t i = 0; i < bk.specs.size(); ++i) set (ps, bk.specs[i].id, bk.params[i]->getCurrentValue());
                 set (o, "params", ps);
                 set (o, "harmony_name", P::harmonyNames()[juce::jlimit (0, 10, (int) std::lround (bk[P::harmony]))].toLowerCase());
                 if (m.keyNote.isNotEmpty()) set (o, "harmony_key_note", m.keyNote);
                 if ((int) std::lround (bk[P::harmony]) == 10) { m.refreshNoteMap(); const auto pc = m.plannedChords(); if (pc.isNotEmpty()) set (o, "voice_led_chords", pc); }      // the chord under each written note, in order (6 = on its third, - = a note outside the key)
                 { static const char* kn[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" }; set (o, "harmony_key", juce::String (kn[juce::jlimit (0, 11, (int) std::lround (bk[P::harmKey]))]) + " " + P::harmScaleNames()[juce::jlimit (0, 4, (int) std::lround (bk[P::harmScale]))].toLowerCase()); }
                 set (o, "section_name", P::sectionNames()[juce::jlimit (0, 5, (int) std::lround (bk[P::section]))]);
                 set (o, "words", m.getLyrics()); set (o, "syllables", m.describeSyllables()); set (o, "syllable_count", m.syllableCount()); set (o, "next_syllable", m.syllableCount() > 0 ? m.lyricPosition() % m.syllableCount() + 1 : 0);
                 set (o, "chords_in_clips", m.notesInClips());
                 juce::Array<juce::var> who;
                 for (int i = 0; i < 16; ++i) { const auto s = m.singerInfo (i); if (! s.singing) continue; juce::var v (new juce::DynamicObject()); set (v, "note", s.note); set (v, "throat_cm", s.cm); set (v, "pan", s.pan); who.add (v); }
                 set (o, "singing_now", who); set (o, "max_singers", 16);
                 return o;
             };
             return smallTool<P> (a, "Swarm Choir", "Swarm Choir", describe, [this, &a] (P& m, const juce::String& action) -> ToolResult
             {
                 auto& bk = m.synthBank();
                 if (action == "set")
                 {
                     if (auto* obj = a["params"].getDynamicObject())
                         for (auto& pr : obj->getProperties())
                         {
                             const auto key = pr.name.toString(); int found = -1;
                             if (key.equalsIgnoreCase ("harmony") && ! pr.value.isInt() && ! pr.value.isDouble())
                             {
                                 const auto names = P::harmonyNames(); int k = -1; for (int i = 0; i < names.size(); ++i) if (names[i].equalsIgnoreCase (pr.value.toString().trim())) k = i;
                                 if (k < 0) return ToolResult::error ("harmony must be one of: " + names.joinIntoString (", ").toLowerCase());
                                 bk.params[(size_t) P::harmony]->setParameter ((float) k, juce::sendNotification); continue;
                             }
                             if ((key.equalsIgnoreCase ("key") || key.equalsIgnoreCase ("harmKey")) && pr.value.toString().trim().equalsIgnoreCase ("auto"))
                             {
                                 // 2.38: the key is read off what is written in this track's clips
                                 int dk = 0, ds = 0; float conf = 0;
                                 if (! m.keyOfClips (dk, ds, conf)) return ToolResult::error ("Too few notes in this track's clips to tell the key (it needs five or more, of four or more different pitches). Write the line first, or name the key.");
                                 bk.params[(size_t) P::harmKey]->setParameter ((float) dk, juce::sendNotification); bk.params[(size_t) P::harmScale]->setParameter ((float) ds, juce::sendNotification); m.keyNote = "read from the notes in the clips" + juce::String (conf < 0.06f ? " - a close call: the next best key fits almost as well, so check it" : ""); continue;
                             }
                             if (key.equalsIgnoreCase ("key") || key.equalsIgnoreCase ("harmKey")) m.keyNote.clear();
                             if ((key.equalsIgnoreCase ("key") || key.equalsIgnoreCase ("harmKey")) && ! pr.value.isInt() && ! pr.value.isDouble()) { bk.params[(size_t) P::harmKey]->setParameter ((float) pitchClassArg (pr.value), juce::sendNotification); continue; }
                             if ((key.equalsIgnoreCase ("scale") || key.equalsIgnoreCase ("harmScale")) && ! pr.value.isInt() && ! pr.value.isDouble()) { const auto t = pr.value.toString().trim(); int sc = 0; const auto sn = P::harmScaleNames(); for (int q = 0; q < sn.size(); ++q) if (sn[q].equalsIgnoreCase (t)) sc = q; if (t.equalsIgnoreCase ("min") || t.equalsIgnoreCase ("natural minor")) sc = 1; bk.params[(size_t) P::harmScale]->setParameter ((float) sc, juce::sendNotification); continue; }
                             for (size_t i = 0; i < bk.specs.size(); ++i) if (key.equalsIgnoreCase (bk.specs[i].id) || key.equalsIgnoreCase (bk.specs[i].name)) found = (int) i;
                             if (found < 0) return ToolResult::error ("Unknown Swarm Choir parameter '" + key + "'");
                             auto& p = *bk.params[(size_t) found]; p.setParameter ((float) juce::jlimit ((double) p.valueRange.start, (double) p.valueRange.end, (double) pr.value), juce::sendNotification);
                         }
                     return ToolResult::ok (juce::String());
                 }
                 if (action == "words") { if (! has (a, "text")) return ToolResult::error ("words needs 'text'"); m.setLyrics (str (a, "text")); return ToolResult::ok (juce::String()); }
                 if (action == "restart") { m.restartLyrics(); return ToolResult::ok (juce::String()); }
                 return ToolResult::error ("Unknown action '" + action + "': add, get, set, words, restart, preset, open");
             });
         });
}
