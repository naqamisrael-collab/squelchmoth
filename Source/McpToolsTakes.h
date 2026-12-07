// Squelchmoth 2.1 - the `takes` tool: which vocal take is best, and which phrase belongs to which take.
// Included inside the McpTools class body.

void registerTakesTools()
{
    add ("takes",
         "Rank the takes on a track and propose a comp, measured rather than guessed.\n"
         " action rank (default): every clip on the track is measured as a take - how far the pitch sits from the "
         "nearest note (cents), how much of it is within 25 cents, how steady it holds a note, peak and clipping, how "
         "loud the room is between phrases, harmonic-to-noise, how even the phrases are, and timing against the beat "
         "grid. The order is a suggestion; the figures are the evidence.\n"
         " action comp: the same measurements phrase by phrase, and which take sang each phrase best, with the margin "
         "over the runner-up so you can see which choices are real and which are a coin toss.\n"
         " action apply: builds the comp it proposed, through the same mechanism the playlists tool uses, so every "
         "phrase is an ordinary clip and Undo takes it back. This is the only action that changes anything.\n"
         "Takes are read from the track's take list when the clips have one (loop recording, or playlists add_take), "
         "and otherwise from the separate audio clips on the track. track: the track to measure.",
         R"json({"type":"object","properties":{"action":{"type":"string","enum":["rank","comp","apply"]},"track":{"type":"string"}},"required":["track"]})json",
         [this] (const juce::var& a) -> ToolResult
         {
             juce::String err; auto* t = trackArg (a, err);
             if (t == nullptr) return ToolResult::error (err);
             const auto action = str (a, "action", "rank").toLowerCase();

             // the beat grid, so timing can be measured against the session's own tempo
             juce::Array<double> grid;
             { const double bpm = edit().tempoSequence.getTempos()[0]->getBpm();
               if (bpm > 0) for (double s = 0; s < 600.0; s += 60.0 / bpm) grid.add (s); }

             juce::Array<TakeRank::Report> reports;
             juce::StringArray skipped;
             auto analyseFile = [&] (const juce::File& f, const juce::String& label, double timelineOffset) -> bool
             {
                 std::unique_ptr<juce::AudioFormatReader> reader (session.getEngine().getAudioFileFormatManager().readFormatManager.createReaderFor (f));
                 if (reader == nullptr) { skipped.add (label + " (no audio file)"); return false; }
                 const int n = (int) juce::jmin ((juce::int64) (reader->sampleRate * 600.0), (juce::int64) reader->lengthInSamples);
                 if (n <= 0) { skipped.add (label + " (empty)"); return false; }
                 juce::AudioBuffer<float> buf ((int) juce::jmax (1u, reader->numChannels), n);
                 reader->read (&buf, 0, n, 0, true, true);
                 std::vector<float> mono ((size_t) n);
                 for (int i = 0; i < n; ++i)
                 {
                     double sum = 0; for (int ch = 0; ch < buf.getNumChannels(); ++ch) sum += buf.getSample (ch, i);
                     mono[(size_t) i] = (float) (sum / juce::jmax (1, buf.getNumChannels()));
                 }
                 auto r = TakeRank::analyse (mono.data(), n, reader->sampleRate, label, grid);
                 r.timelineOffset = timelineOffset;
                 reports.add (r);
                 return true;
             };

             // the engine's own takes first: one clip holding several recordings of the same part is what a loop
             // record leaves behind, and it is what the comp can actually be applied to
             auto takeClips = EditOps::takeClipsOn (*t);
             bool fromTakeList = false;
             if (! takeClips.empty())
             {
                 auto* wc = takeClips.front();
                 auto files = EditOps::takeFiles (*wc);
                 const double at = wc->getPosition().getStart().inSeconds();
                 for (int i = 0; i < files.size(); ++i)
                 {
                     juce::File f (files[i]);
                     analyseFile (f, "take " + juce::String (i + 1) + (f.exists() ? " (" + f.getFileNameWithoutExtension() + ")" : juce::String()), at);
                 }
                 fromTakeList = ! reports.isEmpty();
             }
             for (auto c : fromTakeList ? juce::Array<te::Clip*>() : [&] { juce::Array<te::Clip*> v; for (auto cl : t->getClips()) v.add (cl); return v; }())
             {
                 auto* wc = dynamic_cast<te::WaveAudioClip*> (c);
                 if (wc == nullptr) { skipped.add (c->getName() + " (not audio)"); continue; }
                 te::AudioFile af (wc->getPlaybackFile());
                 analyseFile (af.getFile(), c->getName(), wc->getPosition().getStart().inSeconds());
             }
             if (reports.isEmpty())
                 return ToolResult::error ("No takes to measure on \"" + t->getName() + "\". Each take is one audio clip on the track."
                                           + (skipped.isEmpty() ? juce::String() : " Skipped: " + skipped.joinIntoString (", ")));

             juce::Array<int> order;
             for (int i = 0; i < reports.size(); ++i) order.add (i);
             std::sort (order.begin(), order.end(), [&] (int x, int y) { return reports[x].score > reports[y].score; });

             juce::String out;
             if (action == "comp")
             {
                 auto plan = TakeRank::comp (reports);
                 if (plan.isEmpty()) return ToolResult::error ("No phrases were found in those takes (is there singing on them?).");
                 out << "A comp of " << reports.size() << " takes, phrase by phrase. Nothing has been edited.\n\n";
                 for (auto& c : plan)
                 {
                     const auto margin = c.runnerUp > -1e8 ? c.score - c.runnerUp : 0.0;
                     out << "Phrase " << (c.phrase + 1) << "  " << juce::String (c.start, 2) << "-" << juce::String (c.end, 2) << " s: "
                         << "\"" << reports[c.take].name << "\"";
                     if (margin < 4.0 && reports.size() > 1) out << "  (barely ahead - " << juce::String (margin, 1) << " points; your ear should pick this one)";
                     else out << "  (ahead by " << juce::String (margin, 1) << ")";
                     const auto& ph = reports.getReference (c.take).phrases.getReference (c.phrase);
                     out << "\n           " << juce::String (ph.centsOff, 1) << " cents off, wobble " << juce::String (ph.wobbleCents, 1)
                         << ", " << juce::String (ph.rmsDb, 1) << " dB" << (ph.clipped ? ", CLIPPED" : "") << "\n";
                 }
                 out << "\nPhrases are runs of singing separated by 350 ms or more of silence, matched between takes by "
                        "order. A take that breathes in a different place will not line up, and the figures above will "
                        "show it.\n";
                 return ToolResult::ok (out);
             }

             if (action == "apply")
             {
                 if (! fromTakeList)
                     return ToolResult::error ("Those takes are separate clips, so there is nothing to comp into. Put them on one "
                                               "clip first (playlists action add_take, or record them with Loop Record), then takes "
                                               "action apply. takes action comp still tells you which phrase belongs to which take.");
                 auto plan = TakeRank::comp (reports);
                 if (plan.isEmpty()) return ToolResult::error ("No phrases were found in those takes (is there singing on them?).");
                 const double at = reports[0].timelineOffset;
                 // each phrase owns the timeline up to the midpoint of the silence before the next one, so the comp
                 // covers the whole part with no seams inside a sung phrase
                 juce::String done; int applied = 0;
                 for (int i = 0; i < plan.size(); ++i)
                 {
                     const double startS = i == 0 ? 0.0 : (plan[i - 1].end + plan[i].start) * 0.5;
                     const double endS   = i + 1 < plan.size() ? (plan[i].end + plan[i + 1].start) * 0.5 : 1.0e6;
                     const te::TimeRange range (te::TimePosition::fromSeconds (at + startS),
                                                te::TimePosition::fromSeconds (endS >= 1.0e5 ? 1.0e6 : at + endS));
                     const auto e2 = EditOps::compUseTake (*t, plan[i].take, range);
                     if (e2.isNotEmpty())
                         return ToolResult::error ("Phrase " + juce::String (i + 1) + " (" + juce::String (range.getStart().inSeconds(), 2)
                                                   + "-" + juce::String (range.getEnd().inSeconds(), 2) + " s): " + e2);
                     ++applied;
                     done << "  phrase " << (i + 1) << "  " << juce::String (at + startS, 2) << " s on: take "
                          << (plan[i].take + 1) << " (\"" << reports[plan[i].take].name << "\")\n";
                 }
                 if (ui.refresh) ui.refresh();
                 return ToolResult::ok ("Comped " + juce::String (applied) + " phrases from " + juce::String (reports.size())
                                        + " takes on \"" + t->getName() + "\":\n" + done
                                        + "Each phrase is an ordinary clip now, so trims, fades and Undo all work on it. "
                                          "Undo takes the whole comp back in one step.\n"
                                          "What the numbers cannot judge is whether a take means it - play it through, and if a "
                                          "phrase sounds better on another take, takes action comp shows you the margins.");
             }

             out << reports.size() << " takes on \"" << t->getName() << "\", best first by the numbers:\n\n";
             for (int k = 0; k < order.size(); ++k)
             {
                 const auto& r = reports.getReference (order[k]);
                 out << (k + 1) << ". \"" << r.name << "\"  score " << juce::String (r.score, 1) << "\n"
                     << "     tuning: " << juce::String (r.centsOff, 1) << " cents from the nearest note, "
                     << juce::String (r.inTuneShare * 100.0, 0) << " % of the singing within 25 cents\n"
                     << "     steadiness: " << juce::String (r.wobbleCents, 1) << " cents of movement while holding a note\n"
                     << "     level: peak " << juce::String (r.peakDb, 1) << " dBFS, average " << juce::String (r.rmsDb, 1) << " dBFS"
                     << (r.clippedSamples > 0 ? ", CLIPPED (" + juce::String (r.clippedSamples) + " samples)" : "") << "\n"
                     << "     room between phrases: " << juce::String (r.noiseFloorDb, 1) << " dBFS; harmonic to noise "
                     << juce::String (r.hnrDb, 1) << " dB\n"
                     << "     " << r.phrases.size() << " phrases, " << juce::String (r.levelSpreadDb, 1) << " dB between the loudest and quietest";
                 if (r.timingMs >= 0) out << "; phrases start " << juce::String (r.timingMs, 0) << " ms from the nearest beat";
                 out << "\n     sibilance: " << juce::String (r.sibilantShare * 100.0, 0) << " % of the singing\n";
             }
             if (order.size() >= 2)
             {
                 const double top = reports[order[0]].score, second = reports[order[1]].score;
                 if (top - second < 4.0)
                     out << "\nThe top two are within " << juce::String (top - second, 1) << " points. On the numbers they are the "
                            "same take: pick the one that sounds more like the record.\n";
             }
             out << "\nWhat this cannot measure: whether a take means it. Tuning, timing and noise are the floor, not the "
                    "performance - if a lower-ranked take moves you more, use it, and takes action comp will tell you "
                    "which phrases of the others are worth flying in.\n";
             if (! skipped.isEmpty()) out << "Skipped: " << skipped.joinIntoString (", ") << "\n";
             return ToolResult::ok (out);
         });
}
