// Squelchmoth 2.2 - the `master_report` tool: what mastering actually did, measured.
// Included inside the McpTools class body.

void registerMasterReportTools()
{
    add ("master_report",
         "What mastering DID to the song, measured: loudness and true peak, the dynamics it traded for them, where "
         "the tone moved band by band, and what happened to the stereo picture and to the low end in mono.\n"
         "before / after: two audio files - your mix and your master, two versions of a master, or your master "
         "against a reference you are chasing. It never says which is better: it says what changed, flags a ceiling "
         "that will distort on a lossy encoder, a crest collapse, a correlation that will thin out on a phone and a "
         "low end that disappears in mono, and tells you to match loudness before judging.",
         R"json({"type":"object","properties":{"before":{"type":"string"},"after":{"type":"string"}},"required":["before","after"]})json",
         [this] (const juce::var& a) -> ToolResult
         {
             juce::ignoreUnused (this);
             const juce::File bf (str (a, "before")), af (str (a, "after"));
             if (! bf.existsAsFile()) return ToolResult::error ("No file at \"" + bf.getFullPathName() + "\"");
             if (! af.existsAsFile()) return ToolResult::error ("No file at \"" + af.getFullPathName() + "\"");

             auto read = [] (const juce::File& f, MasterCompare::Picture& out, juce::String& err) -> bool
             {
                 juce::AudioFormatManager fm; fm.registerBasicFormats();
                 std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
                 if (r == nullptr) { err = "\"" + f.getFileName() + "\" is not audio this program can read"; return false; }
                 const int n = (int) juce::jmin ((juce::int64) (r->sampleRate * 1200.0), (juce::int64) r->lengthInSamples);
                 if (n < 1024) { err = "\"" + f.getFileName() + "\" is too short to measure"; return false; }
                 juce::AudioBuffer<float> buf ((int) juce::jmax (1u, r->numChannels), n);
                 r->read (&buf, 0, n, 0, true, true);
                 const float* L = buf.getReadPointer (0);
                 const float* R = buf.getNumChannels() > 1 ? buf.getReadPointer (1) : nullptr;
                 out = MasterCompare::measure (L, R, n, r->sampleRate);
                 const auto fl = measureFile (f);                      // the engine's own R128 measurement
                 if (fl.ok) { out.lufs = fl.integrated; out.lra = fl.range; out.truePeakDb = fl.truePeak; }
                 return out.ok;
             };

             MasterCompare::Picture pb, pa; juce::String err;
             if (! read (bf, pb, err)) return ToolResult::error (err);
             if (! read (af, pa, err)) return ToolResult::error (err);
             auto words = MasterCompare::describe (pb, pa, bf.getFileNameWithoutExtension(), af.getFileNameWithoutExtension());
             if (std::abs (pb.seconds - pa.seconds) > 1.0)
                 words << "\nNote: they are different lengths (" << juce::String (pb.seconds, 1) << " s against "
                       << juce::String (pa.seconds, 1) << " s). Loudness and dynamics compare fairly anyway, but a "
                          "band-by-band comparison assumes the same music - check you are comparing the same stretch.\n";
             return ToolResult::ok (words);
         });
}
