// Squelchmoth 1.17 - `audio_to_midi`: the drums and the 808 / bass line of a recording written as MIDI. Included inside the McpTools class body.

void registerNotesTools()
{
    add ("audio_to_midi",
         "Turns recorded drums and bass into MIDI, lined up with the audio: the kick, snare / clap and hi-hat hits (with velocities) onto a new drum track, and the 808 / bass notes (with glides as overlaps) onto a new Moth 808 track. "
         "Works on a full mix, and best on separated stems (run separate first, then this on the Drums and Bass tracks).\n"
         " file or track (the audio); what: drums | bass | both (default both); kit (drum kit name, default Mothwing 808); set_tempo true also sets the session tempo to the detected one; "
         "start_seconds / length_seconds optional. The notes sit at the audio's own times whatever the session tempo is.",
         R"json({"type":"object","properties":{"file":{"type":"string"},"track":{"type":["string","integer"]},"what":{"type":"string","enum":["drums","bass","both"]},"kit":{"type":"string"},
            "set_tempo":{"type":"boolean"},"start_seconds":{"type":"number"},"length_seconds":{"type":"number"}}})json",
         [this] (const juce::var& a) -> ToolResult
         {
             if (session.edit == nullptr) return ToolResult::error ("No session open");
             juce::String err; te::AudioTrack* src = nullptr;
             auto job = referenceJob (a, "file", "track", err, &src);
             if (job == nullptr) return ToolResult::error (err);
             if (! waitFor (job, err)) return ToolResult::error (err);
             const auto& r = job->result;
             double placeAt = 0;
             if (src != nullptr) for (auto c : src->getClips()) if (auto ac = dynamic_cast<te::AudioClipBase*> (c)) if (ac->getAudioFile().getFile() == job->file) { placeAt = ac->getPosition().getStart().inSeconds(); break; }
             if (flag (a, "set_tempo")) { juce::var t (new juce::DynamicObject()); set (t, "bpm", std::round (r.bpm * 100) / 100); call ("set_tempo", t); }
             const double bps = session.edit->tempoSequence.getTempo (0)->getBpm() / 60.0;      // session beats per second
             const auto what = str (a, "what", "both").toLowerCase();
             const auto base = src != nullptr ? src->getName() : job->file.getFileNameWithoutExtension();
             juce::StringArray made;
             auto writeClip = [&] (int track, const juce::String& name, const juce::Array<juce::var>& notes)
             {
                 juce::var cv (new juce::DynamicObject()); set (cv, "track", track); set (cv, "start_seconds", placeAt); set (cv, "length_beats", std::ceil (r.seconds * bps)); set (cv, "name", name); set (cv, "notes", notes);
                 return ! call ("create_midi_clip", cv).isError;
             };
             auto note = [] (int pitch, double startBeat, double lenBeats, int vel)
             {
                 juce::var nv (new juce::DynamicObject()); set (nv, "pitch", pitch); set (nv, "start_beat", startBeat); set (nv, "length_beats", juce::jmax (0.05, lenBeats)); set (nv, "velocity", juce::jlimit (1, 127, vel)); return nv;
             };
             int kicks = 0, snares = 0, hats = 0, hatsBetween = 0, bassNotes = 0;
             if (what != "bass")
             {
                 juce::Array<juce::var> ns;
                 for (size_t b = 0; b < r.drums.size() && b + 1 < r.bars.size(); ++b)
                 {
                     const double step = (r.bars[b + 1] - r.bars[b]) / 16.0;
                     for (auto& x : r.drums[b].hatExtra) { ns.add (note (42, (r.bars[b] + x[0] * step + r.hitLead) * bps, 0.1, juce::roundToInt (40 + 70 * x[1]))); ++hats; ++hatsBetween; }      // a roll's thirty-seconds and triplets
                     for (int i = 0; i < 16; ++i)
                     {
                         const double t = (r.bars[b] + i * step + SqRef::swingShift (r, i, step)) * bps; const auto& d = r.drums[b];      // (2.40: off-beat sixteenths are written as late as they were played)
                         if (d.kick[(size_t) i] > 0)  { ns.add (note (36, (r.bars[b] + i * step + SqRef::kickShift (r, b, i, step)) * bps, 0.25, juce::roundToInt (60 + 67 * d.kick[(size_t) i]))); ++kicks; }      // (2.43: a kick heard late keeps its own place)
                         if (d.snare[(size_t) i] > 0) { ns.add (note (38, t, 0.25, juce::roundToInt (60 + 67 * d.snare[(size_t) i]))); ++snares; }
                         if (d.hat[(size_t) i] > 0)   { ns.add (note (42, t, 0.2, juce::roundToInt (50 + 70 * d.hat[(size_t) i]))); ++hats; }
                     }
                 }
                 if (ns.isEmpty()) made.add ("no drum hits found");
                 else
                 {
                     juce::var t (new juce::DynamicObject()); set (t, "name", base + " drums MIDI"); set (t, "bars", 1); set (t, "kit", str (a, "kit", "Mothwing 808"));
                     const int idx = firstNumber (call ("add_drum_track", t).text.fromFirstOccurrenceOf ("track", false, false));
                     if (idx > 0)
                     {
                         juce::var d (new juce::DynamicObject()); set (d, "track", idx); set (d, "clip", 1); call ("delete_clip", d);
                         if (writeClip (idx, base + " drums", ns)) made.add ("track " + juce::String (idx) + " drums: " + juce::String (kicks) + " kicks, " + juce::String (snares) + " snares, " + juce::String (hats) + " hats" + (hatsBetween > 0 ? " (" + juce::String (hatsBetween) + " of them between the sixteenths, in rolls)" : juce::String()));
                     }
                 }
             }
             if (what != "drums")
             {
                 juce::Array<juce::var> ns;
                 // The Listener now starts an 808 note where its kick lands, so two notes at one pitch are a note struck
                 // twice - which trap does constantly - and are written as two. (This used to join same-pitch neighbours,
                 // when a kick over a held note broke the tracker's run in two; that joined every real re-strike as well.)
                 const std::vector<SqRef::SubNote>& sub = r.sub;
                 for (size_t i = 0; i < sub.size(); ++i)
                 {
                     const auto& n = sub[i];
                     double len = n.lengthSec;
                     if (i + 1 < sub.size() && sub[i + 1].glide) len = sub[i + 1].startSec - n.startSec + 0.06;    // overlap into a glide
                     ns.add (note ((int) std::lround (n.midi), juce::jmax (0.0, n.startSec + r.hitLead) * bps, len * bps, 108)); ++bassNotes;      // (2.40: a bass note starts with its kick, which is written where it starts, not where it peaks)
                 }
                 if (ns.isEmpty()) made.add ("no bass / 808 notes found");
                 else
                 {
                     juce::var t (new juce::DynamicObject()); set (t, "kind", "instrument"); set (t, "name", base + " bass MIDI"); set (t, "instrument", "Moth 808");
                     const int idx = firstNumber (call ("add_track", t).text);
                     if (idx > 0 && writeClip (idx, base + " bass", ns)) made.add ("track " + juce::String (idx) + " bass: " + juce::String (bassNotes) + " notes, " + juce::String (r.subGlides) + " glides");
                 }
             }
             if (ui.refresh) ui.refresh();
             return ToolResult::ok ("Audio to MIDI from " + job->label + " (" + juce::String (r.bpm, 1) + " BPM, " + r.keyName + "): " + made.joinIntoString ("; ")
                                    + ". Hits are placed on the detected 16th grid; a hat roll's in-between hits (thirty-seconds and triplets) are written where they are heard clearly, which is about two in five of them. Off-beat sixteenths are written late by the swing that was measured, when it is 53.5 % or more. Mute the audio to hear the MIDI alone.");
         });
}
