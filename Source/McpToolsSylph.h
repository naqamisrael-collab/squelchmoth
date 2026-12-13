// Squelchmoth 2.19 - Claude's `sylph` tool: the singing instrument by name. Included inside the McpTools class body (after McpToolsMirrorwing.h).

void registerSylphTools()
{
    add ("sylph",
         "Sylph (Instrument Collection), a singer made from a modelled throat, mouth and nose - no samples. Type the words and every note sings the next syllable; with no words it sings the Vowel dial. "
         "Monophonic, legato: overlapping notes slur to the next syllable without a breath. action: add (on an instrument track; optional preset), get, set, words, restart, preset (name or 'list'), open.\n"
         " words: 'text' = the lyric. Plain English is looked up in a 126,000-word pronouncing dictionary, and by rule when a word is not in it; write the sounds yourself in square brackets when a word comes out wrong, "
         "e.g. [HH AH L OW] (AA AE AH AO AW AY EH ER EY IH IY OW OY UH UW AX, B CH D DH F G HH JH K L M N NG P R S SH T TH V W Y Z ZH). '~' holds the vowel before it across another note. "
         "The result lists the syllables as they will be sung, in order - write one note per syllable. While the song plays, a note in a clip sings the syllable of its own place in the track (the count of notes before it), so playing from the middle sings the right word; keys played live take the next syllable. restart sends live playing back to the first.\n"
         " set: 'params' object of any parameter id or name with its value in units: size (10.5-19.5 cm: child to bass), air, effort (0 breathy - 100 pressed), movement (0-150 %), bright (dB), breath, rough, fry, "
         "ring (the singer's formant), nasal, vowel (0-11), glide (ms), vibRate (Hz), vibDepth (cents), vibDelay (ms), scoop (cents under the note at its start), drift (cents), attack, release (ms), "
         "consonants (0-200 %), speed (articulation, 50-200 %), velSens, doubleMix, fxDelay, fxDelayTime (beats), fxDelayFb, fxReverb, fxSize, width, level (dB).",
         R"json({"type":"object","properties":{"track":{"type":["string","integer"]},"action":{"type":"string","enum":["add","get","set","words","restart","preset","open"]},
            "params":{"type":"object"},"text":{"type":"string"},"preset":{"type":"string"}},"required":["track","action"]})json",
         [this] (const juce::var& a) -> ToolResult
         {
             using P = SqSynth::SqSylphPlugin;
             auto describe = [] (P& m) -> juce::var
             {
                 juce::var o (new juce::DynamicObject()); auto& bk = m.synthBank();
                 set (o, "plugin", "Sylph");
                 juce::var ps (new juce::DynamicObject());
                 for (size_t i = 0; i < bk.specs.size(); ++i) set (ps, bk.specs[i].id, bk.params[i]->getCurrentValue());
                 set (o, "params", ps);
                 set (o, "vowel_name", P::vowelNames()[juce::jlimit (0, 11, (int) std::lround (bk[P::vowel]))]);
                 set (o, "words", m.getLyrics()); set (o, "syllables", m.describeSyllables()); set (o, "syllable_count", m.syllableCount()); set (o, "next_syllable", m.syllableCount() > 0 ? m.lyricPosition() % m.syllableCount() + 1 : 0);
                 set (o, "notes_in_clips", m.notesInClips()); set (o, "dictionary_words", SqSynth::SylphDictionary::wordCount()); set (o, "tract_sections", m.tractSections()); set (o, "voices_sounding", m.activeVoiceCount());
                 return o;
             };
             return smallTool<P> (a, "Sylph", "Sylph", describe, [this, &a] (P& m, const juce::String& action) -> ToolResult
             {
                 auto& bk = m.synthBank();
                 if (action == "set")
                 {
                     if (auto* obj = a["params"].getDynamicObject())
                         for (auto& pr : obj->getProperties())
                         {
                             const auto key = pr.name.toString(); int found = -1;
                             for (size_t i = 0; i < bk.specs.size(); ++i) if (key.equalsIgnoreCase (bk.specs[i].id) || key.equalsIgnoreCase (bk.specs[i].name)) found = (int) i;
                             if (found < 0) return ToolResult::error ("Unknown Sylph parameter '" + key + "'");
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
