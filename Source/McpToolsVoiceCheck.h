// Squelchmoth 2.3 - the `voice_check` tool: measure the singer and the room BEFORE the session.
// Included inside the McpTools class body.

void registerVoiceCheckTools()
{
    add ("voice_check",
         "Before you record: twenty seconds of the singer going up and down their range, and this reports what it "
         "heard - the range, the part of it where the voice is loudest and steadiest, the tone, the room's noise "
         "floor, mains hum, how much the room fills the gaps between notes, plosives, sibilance and how close the "
         "mic was - then names the keys that put the HOOK in the strong part of the voice (a different question "
         "from which keys can be reached) and lists only the things a measurement says to fix before the take.\n"
         "track: the track holding the warm-up, or path: an audio file. It changes nothing.",
         R"json({"type":"object","properties":{"track":{"type":["string","integer"]},"path":{"type":"string"}}})json",
         [this] (const juce::var& a) -> ToolResult
         {
             juce::File f;
             if (has (a, "path")) f = juce::File (str (a, "path"));
             else
             {
                 juce::String err; auto* t = trackArg (a, err);
                 if (t == nullptr) return ToolResult::error (err.isNotEmpty() ? err : juce::String ("Give it a track or a path"));
                 double longest = 0;
                 for (auto c : t->getClips())
                     if (auto* wc = dynamic_cast<te::WaveAudioClip*> (c))
                     {
                         const double len = wc->getPosition().getLength().inSeconds();
                         if (len > longest) { longest = len; f = te::AudioFile (wc->getPlaybackFile()).getFile(); }
                     }
                 if (f == juce::File()) return ToolResult::error ("No audio clip on \"" + t->getName() + "\" to measure. Record a warm-up first.");
             }
             if (! f.existsAsFile()) return ToolResult::error ("No file at \"" + f.getFullPathName() + "\"");

             juce::AudioFormatManager fm; fm.registerBasicFormats();
             std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
             if (r == nullptr) return ToolResult::error ("\"" + f.getFileName() + "\" is not audio this program can read");
             const int n = (int) juce::jmin ((juce::int64) (r->sampleRate * 300.0), (juce::int64) r->lengthInSamples);
             if (n < (int) (r->sampleRate * 2.0))
                 return ToolResult::error ("That is under two seconds. Record twenty seconds of the singer going up and down their range.");
             juce::AudioBuffer<float> buf ((int) juce::jmax (1u, r->numChannels), n);
             r->read (&buf, 0, n, 0, true, true);
             std::vector<float> mono ((size_t) n);
             for (int i = 0; i < n; ++i)
             {
                 double s = 0; for (int ch = 0; ch < buf.getNumChannels(); ++ch) s += buf.getSample (ch, i);
                 mono[(size_t) i] = (float) (s / juce::jmax (1, buf.getNumChannels()));
             }
             const auto res = VoiceCheck::analyse (mono.data(), n, r->sampleRate);
             if (! res.ok) return ToolResult::error ("Not enough singing in that to measure. It needs someone actually "
                                                     "singing up and down their range, not a spoken count-in.");
             return ToolResult::ok (VoiceCheck::describe (res));
         });
}
