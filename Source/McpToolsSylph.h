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
         "consonants (0-200 %), speed (articulation, 50-200 %), velSens, doubleMix, fxDelay, fxDelayTime (beats), fxDelayFb, fxReverb, fxSize, width, level (dB).\n"
         " Flow: set flow to 'flow' (or 1) and ONE held note runs through the words on the tempo grid, a syllable to a step - a chant, a rapped line on one pitch, a stutter. flowRate '1/4', '1/8', '1/8 T', "
         "'1/16', '1/16 T' or '1/32'; flowGate 20-100 % (100 joins the syllables, less makes each one short). The words run on from note to note and start again when the song starts; in Flow a note does not "
         "keep its own place in the words. flow 'sing' (or 0) goes back to a syllable a note.\n"
         " Speak: flow 'speak' (or 2) - every note SAYS the next whole phrase of the words (up to the next , . ! ? or the end) and then stops, however long it is held: stressed syllables longer, higher and "
         "fuller, the pitch falling through the phrase from the note's pitch, no vibrato. flowRate is how fast it talks. Write punctuation into the words to make phrases, then one note a phrase.\n"
         " flowAccent 0-100 %: how much word stress and the falling line are marked (0 = flat, a robot). get shows 'stress': each syllable's stress (1 main, 2 lesser, 0 none) with a slash at each phrase end; "
         "stress comes from the dictionary, or from digits in a spelling: [B AH0 N AE1 N AH0].",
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
                 set (o, "flow", bk[P::flow] > 1.5f ? "speak" : bk[P::flow] > 0.5f ? "flow" : "sing"); set (o, "stress", m.describeStress()); set (o, "flow_rate", P::flowRateNames()[juce::jlimit (0, 5, (int) std::lround (bk[P::flowRate]))]);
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
                             if (! pr.value.isInt() && ! pr.value.isDouble() && ! pr.value.isBool())
                             {
                                 const auto txt = pr.value.toString().trim();
                                 if (key.equalsIgnoreCase ("flow")) { bk.params[(size_t) P::flow]->setParameter (txt.equalsIgnoreCase ("speak") ? 2.0f : txt.equalsIgnoreCase ("flow") || txt.equalsIgnoreCase ("on") ? 1.0f : 0.0f, juce::sendNotification); continue; }
                                 if (key.equalsIgnoreCase ("flowRate") || key.equalsIgnoreCase ("Flow Rate"))
                                 {
                                     const auto names = P::flowRateNames(); int k = -1; for (int i = 0; i < names.size(); ++i) if (names[i].removeCharacters (" ").equalsIgnoreCase (txt.removeCharacters (" "))) k = i;
                                     if (k < 0) return ToolResult::error ("flowRate must be one of: " + names.joinIntoString (", "));
                                     bk.params[(size_t) P::flowRate]->setParameter ((float) k, juce::sendNotification); continue;
                                 }
                             }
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
