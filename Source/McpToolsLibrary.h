// Squelchmoth 1.90 - the Reference Library and sampling. Included inside the McpTools class body.
void registerLibraryTools()
{
    add ("library",
         "The Reference Library: the user's OWN music on his computer, measured once and kept as numbers (tempo, key, swing, bar lines, sections, chords, mix balance) so it can be searched, built from and SAMPLED. The audio is never copied or moved. "
         "Actions: add_folder (path) - watch a folder and everything under it; remove_folder (path, forget true also drops its measurements); folders; "
         "scan (again true re-measures everything) - listen to what is new, in the background (Task Manager shows it and can stop it); status; "
         "measure (path) - one file now, and wait for it; find (text, bpm, bpm_tolerance, key 'F#m', min_seconds, max_seconds, section 'Hook', limit) - the files that measure that way, nearest first; "
         "entry (path) - everything measured about one file, including its bar lines; "
         "find_free (text, limit up to 30, sellable_only true by default, most_megabytes) - searches the Internet Archive's two million licensed audio items and hands back direct download addresses with each one's licence in plain words, ready for fetch. Items with no licence are never offered. "
         "fetch (url, or urls[] up to 50; optional folder and note) - downloads sound files a site offers DIRECTLY, puts them in the library and measures them at once, remembering the address each came from. "
         "It refuses streaming and sharing sites (their records are not ours to take and a sample from one cannot be released): fetch only the user's own uploads, a maker's free download, a pack they bought, or music published under a licence that allows it. "
         "Anything already on this computer needs no fetching - add_folder covers it. forget (path) drops one file's measurements; forget_all drops them all. "
         "Use find before sample: it gives the path, the tempo, the key and the bar numbers that make a sample land in time.",
         R"json({"type":"object","properties":{"action":{"type":"string","enum":["add_folder","remove_folder","folders","scan","status","measure","find","entry","find_free","fetch","forget","forget_all"]},
            "limit_free":{"type":"integer"},"sellable_only":{"type":"boolean"},"most_megabytes":{"type":"number"},
            "url":{"type":"string"},"urls":{"type":"array","items":{"type":"string"}},"folder":{"type":"string"},"note":{"type":"string"},
            "path":{"type":"string"},"forget":{"type":"boolean"},"again":{"type":"boolean"},"text":{"type":"string"},"bpm":{"type":"number"},"bpm_tolerance":{"type":"number"},"key":{"type":"string"},
            "min_seconds":{"type":"number"},"max_seconds":{"type":"number"},"section":{"type":"string"},"limit":{"type":"integer","minimum":1,"maximum":100}},"required":["action"]})json",
         [this] (const juce::var& a) -> ToolResult
         {
             const auto action = str (a, "action");
             auto& idx = RefLib::Index::get();

             if (action == "add_folder")
             {
                 const juce::File f (str (a, "path")); juce::String err;
                 const int n = idx.addFolder (f, err);
                 if (err.isNotEmpty()) return ToolResult::error (err);
                 return ToolResult::ok ("Watching " + f.getFullPathName() + ": " + juce::String (n) + " music file" + (n == 1 ? "" : "s") + " in it and under it. Run library action scan to listen to them (about 1 second of work per minute of audio).");
             }
             if (action == "remove_folder")
                 return idx.removeFolder (str (a, "path"), flag (a, "forget", false)) ? ToolResult::ok ("Stopped watching it." + juce::String (flag (a, "forget", false) ? " Its measurements are forgotten." : " Its measurements are kept."))
                                                                                      : ToolResult::error ("That folder is not in the library. library action folders lists them.");
             if (action == "folders")
             {
                 auto fl = idx.folders();
                 if (fl.isEmpty()) return ToolResult::ok ("No folders yet. library action add_folder path <a folder of your music> starts it.");
                 juce::String s = juce::String (fl.size()) + " folder" + (fl.size() == 1 ? "" : "s") + ":\n";
                 for (auto& f : fl) s << "  - " << f << "  (" << RefLib::Index::countMusicIn (juce::File (f)) << " music files)\n";
                 return ToolResult::ok (s.trimEnd());
             }
             if (action == "forget")
             {
                 const juce::File f (str (a, "path"));
                 return idx.forget (f.getFullPathName()) ? ToolResult::ok ("Forgotten: " + f.getFileName() + ". The file itself is untouched; a scan would measure it again.")
                                                         : ToolResult::error (f.getFileName() + " is not in the library.");
             }
             if (action == "forget_all") { idx.clear(); return ToolResult::ok ("Every measurement is forgotten. The folders are still watched; scan measures them again."); }

             if (action == "find_free")
             {
                 juce::String err; juce::int64 total = 0;
                 const int want = juce::jlimit (1, 30, has (a, "limit") ? (int) a["limit"] : 10);
                 const bool sellable = flag (a, "sellable_only", true);
                 const juce::int64 cap = (juce::int64) juce::jlimit (1.0, 300.0, num (a, "most_megabytes", 60.0)) * 1024 * 1024;
                 auto hits = FreeMusic::search (str (a, "text"), want, sellable, cap, err, total);
                 if (hits.empty()) return ToolResult::error (err.isNotEmpty() ? err : juce::String ("Nothing was found."));
                 juce::String s;
                 s << hits.size() << " of " << total << " licensed audio items at the Internet Archive"
                   << (sellable ? " that may be sampled in music you sell" : "") << ":\n";
                 int n = 0; for (auto& it : hits) s << FreeMusic::describe (it, ++n) << "\n";
                 s << "\nlibrary action fetch with those download addresses brings them in and measures them. "
                   << "Give the user the licence of anything you fetch, and the item page as its credit. "
                   << "This searches the Internet Archive only; ccMixter refuses programs and Openverse publishes no usable documentation.";
                 return ToolResult::ok (s);
             }
             if (action == "fetch")
             {
                 juce::StringArray urls;
                 if (auto arr = a["urls"].getArray()) for (auto& u : *arr) urls.add (u.toString().trim());
                 if (has (a, "url")) urls.add (str (a, "url").trim());
                 urls.removeEmptyStrings(); urls.removeDuplicates (true);
                 if (urls.isEmpty()) return ToolResult::error ("Give url (one address) or urls (a list) of sound files a site offers directly.");
                 if (urls.size() > 50) return ToolResult::error ("50 files at a time at most (" + juce::String (urls.size()) + " asked for).");
                 const auto note = str (a, "note");
                 juce::File into = RefLib::downloadFolder();
                 if (has (a, "folder")) { const juce::File f (str (a, "folder")); if (! f.isDirectory()) return ToolResult::error (f.getFullPathName() + " is not a folder."); into = f; }
                 juce::String got, refused; int ok = 0;
                 for (auto& u : urls)
                 {
                     const auto no = RefLib::refuseSource (u);
                     if (no.isNotEmpty()) { refused << "\n  - " << u.substring (0, 90) << "\n    " << no; continue; }
                     juce::var d (new juce::DynamicObject());
                     set (d, "url", u); set (d, "into", into.getFullPathName());
                     const auto r = Web::run ("web_download", d);
                     if (r.isError) { refused << "\n  - " << u.substring (0, 90) << "\n    " << r.text; continue; }
                     const auto path = r.text.fromFirstOccurrenceOf ("Saved ", false, false).upToFirstOccurrenceOf (" (", false, false).trim();
                     const juce::File f (path);
                     if (! f.existsAsFile()) { refused << "\n  - " << u.substring (0, 90) << "\n    the file did not arrive"; continue; }
                     if (! RefLib::isMusicFile (f)) { refused << "\n  - " << f.getFileName() << "\n    not a sound file, so it was left out of the library"; continue; }
                     auto e = RefLib::measure (f);
                     e.source = u; e.note = note;
                     idx.put (e);
                     ++ok;
                     got << "\n  " << (e.analysed ? RefLib::line (e) : f.getFullPathName() + "  (saved, but could not be measured: " + e.error + ")");
                 }
                 juce::String s = juce::String (ok) + " of " + juce::String (urls.size()) + " fetched into " + into.getFullPathName() + " and measured.";
                 if (got.isNotEmpty()) s << got;
                 if (refused.isNotEmpty()) s << "\n\nNot fetched:" << refused;
                 if (ok > 0) s << "\n\nTell the user where each one came from, and that what they may do with it is set by that source's licence.";
                 if (! into.isAChildOf (RefLib::folder()) && ! idx.folders().contains (into.getFullPathName())) s << "\nThat folder is not watched yet (library action add_folder) - the files are measured and findable all the same.";
                 return ok > 0 ? ToolResult::ok (s) : ToolResult::error (s);
             }

             if (action == "scan")
             {
                 const int n = RefLib::Scan::get().start (flag (a, "again", false));
                 if (n < 0) return ToolResult::error ("A scan is already running (library action status, or stop it in the Task Manager).");
                 if (n == 0) return ToolResult::ok ("Nothing new to listen to: every file in the watched folders is already measured.");
                 return ToolResult::ok ("Listening to " + juce::String (n) + " file" + (n == 1 ? "" : "s") + " in the background. library action status says how far it is; the Task Manager can stop it.");
             }
             if (action == "status")
             {
                 auto& sc = RefLib::Scan::get();
                 juce::String s;
                 s << idx.numAnalysed() << " of " << idx.size() << " files measured, in " << idx.folders().size() << " folder(s).";
                 if (sc.running()) s << "\nScanning: " << sc.done() << " of " << sc.total() << (sc.nowOn().isNotEmpty() ? " - now on " + sc.nowOn() : juce::String());
                 else s << "\nNo scan is running.";
                 return ToolResult::ok (s);
             }
             if (action == "measure")
             {
                 const juce::File f (str (a, "path"));
                 if (! f.existsAsFile()) return ToolResult::error ("No file at " + f.getFullPathName());
                 if (! RefLib::isMusicFile (f)) return ToolResult::error (f.getFileName() + " is not a sound file (WAV, AIFF, FLAC, MP3, OGG, M4A).");
                 auto e = RefLib::measure (f);
                 idx.put (e);
                 if (! e.analysed) return ToolResult::error ("Could not measure " + f.getFileName() + ": " + e.error);
                 return ToolResult::ok (RefLib::line (e) + "\n      swing " + juce::String (juce::roundToInt (e.swing * 100)) + " %, " + juce::String ((int) e.bars.size()) + " bars found");
             }
             if (action == "find")
             {
                 RefLib::Query q;
                 q.text = str (a, "text");
                 q.bpm = num (a, "bpm", 0.0); q.bpmTolerance = num (a, "bpm_tolerance", 6.0);
                 if (has (a, "key")) { int root = 0; bool minor = false; if (! RefLib::parseKey (str (a, "key"), root, minor)) return ToolResult::error ("'" + str (a, "key") + "' is not a key. Write it like F#m, Bb, or 'C minor'."); q.haveKey = true; q.keyRoot = root; q.minor = minor; q.keyMinorGiven = true; }
                 q.minSeconds = num (a, "min_seconds", 0.0); q.maxSeconds = num (a, "max_seconds", 0.0);
                 q.section = str (a, "section");
                 q.limit = has (a, "limit") ? (int) a["limit"] : 20;
                 auto hits = RefLib::search (idx.all(), q);
                 if (hits.empty()) return ToolResult::ok ("Nothing in the library matches that." + juce::String (idx.numAnalysed() == 0 ? " Nothing has been measured yet: library action add_folder, then scan." : ""));
                 juce::String s = juce::String ((int) hits.size()) + " of " + juce::String (idx.numAnalysed()) + " measured files:\n";
                 for (auto& h : hits) s << "  " << RefLib::line (h.entry) << "\n";
                 return ToolResult::ok (s.trimEnd());
             }
             if (action == "entry")
             {
                 const juce::File f (str (a, "path"));
                 auto e = idx.find (f);
                 if (! e) return ToolResult::error (f.getFileName() + " has not been measured (library action measure path ...).");
                 juce::String s = RefLib::line (*e);
                 s << "\n  swing " << juce::String (juce::roundToInt (e->swing * 100)) << " %, sub " << juce::String (juce::roundToInt (e->subPresence * 100)) << " %, hats " << juce::String (e->hatDensity, 2)
                   << "/beat, pump " << juce::String (e->pumpDb, 1) << " dB, key confidence " << juce::String (juce::roundToInt (e->keyConfidence * 100)) << " %";
                 s << "\n  sections: "; for (auto& x : e->sections) s << x.name << " at " << juce::String (x.startSec, 1) << " s (" << x.bars << " bars)  ";
                 s << "\n  " << (int) e->bars.size() << " bars found";
                 if (! e->bars.empty()) { s << ", bar 1 at " << juce::String (e->bars[0], 2) << " s"; if (e->bars.size() > 1) s << ", a bar lasts " << juce::String (e->bars[1] - e->bars[0], 3) << " s"; }
                 return ToolResult::ok (s);
             }
             return ToolResult::error ("Unknown action. Use add_folder, remove_folder, folders, scan, status, measure, find, entry or forget_all.");
         });

    add ("sample",
         "Takes a sample out of ANY sound file on this computer - one of the user's own records, a stem, a bounce - and fits it to the open session. "
         "path (the file); where: start_seconds, or start_bar + bars when the Reference Library has measured that file (then it lands exactly on its bar lines); length_seconds if you are not using bars. "
         "part (optional): vocals, drums, bass, other, guitar, piano, instrumental or acapella - Prism Split isolates it from that region alone. "
         "fit_tempo (default true) stretches the source's tempo to the session's (half and double time are understood); fit_key pitches it to the session key; semitones adds a shift of your own. "
         "chop N cuts it into N equal slices, chop -1 cuts it at its own hits. "
         "to: 'file' (default - the WAV path comes back), 'track' (imports it at start_bar_in_session on a new or named track), 'slicer' (loads it into Mandible on a track), 'sampler' (adds it as a Chrysalis zone). "
         "The samples are the user's own: Squelchmoth only reads what is already on his computer. Clearing a sample for release is his business, so say the source once in your answer.",
         R"json({"type":"object","properties":{"path":{"type":"string"},"start_seconds":{"type":"number"},"start_bar":{"type":"integer","minimum":1},"bars":{"type":"number"},"length_seconds":{"type":"number"},
            "part":{"type":"string"},"fit_tempo":{"type":"boolean"},"fit_key":{"type":"boolean"},"semitones":{"type":"number"},"normalise":{"type":"boolean"},"chop":{"type":"integer","minimum":-1,"maximum":128},
            "to":{"type":"string","enum":["file","track","slicer","sampler"]},"track":{"type":["string","integer"]},"start_bar_in_session":{"type":"number"},"name":{"type":"string"},"deck":{"type":"string"},"root":{"type":"integer"}},"required":["path"]})json",
         [this] (const juce::var& a) -> ToolResult
         {
             SampleTake::Request r;
             r.source = juce::File (str (a, "path"));
             r.startSec = num (a, "start_seconds", 0.0);
             r.startBar = has (a, "start_bar") ? (int) a["start_bar"] : -1;
             r.bars = num (a, "bars", 0.0);
             r.lengthSec = num (a, "length_seconds", 0.0);
             r.stem = str (a, "part");
             r.fitTempo = flag (a, "fit_tempo", true);
             r.fitKey = flag (a, "fit_key", false);
             r.extraSemitones = num (a, "semitones", 0.0);
             r.normalise = flag (a, "normalise", true);
             r.chop = has (a, "chop") ? (int) a["chop"] : 0;
             r.name = str (a, "name");
             r.destFolder = SampleTake::samplesFolder (session.getFile());

             auto& e = edit();
             r.destRate = TimeFmt::sampleRate (e);
             r.toBpm = e.tempoSequence.getTempo (0)->getBpm();
             if (r.fitKey)
             {
                 if (! e.state.hasProperty ("sqmKeyRoot")) return ToolResult::error ("fit_key needs the session's key. Set it (build_beat, chords or detect_key) or give semitones instead.");
                 r.toKeyRoot = (int) e.state.getProperty ("sqmKeyRoot");
                 r.toMinor = (int) e.state.getProperty ("sqmKeyScale", 2) == 2;
             }

             const int task = Tasks::List::get().begin ("Take a sample: " + r.source.getFileName(), {}, [] { return juce::String(); }, false);
             auto res = SampleTake::take (r);
             Tasks::List::get().end (task, res.error);
             if (! res.ok) return ToolResult::error (res.error);

             juce::String s = res.what + "\n" + res.file.getFullPathName();
             if (const auto known = RefLib::Index::get().find (r.source); known && known->source.isNotEmpty())
                 s << "\nThat file came from " << known->source << (known->note.isNotEmpty() ? "  (" + known->note + ")" : juce::String())
                   << "\nSay so to the user: what may be done with this sample is set by where it came from.";
             for (auto& sl : res.slices) s << "\n  " << sl.getFileName();

             const auto to = str (a, "to", "file");
             if (to == "track")
             {
                 juce::var t (new juce::DynamicObject());
                 int idx = 0;
                 if (has (a, "track")) { juce::String err; auto tr = trackArg (a, err); if (tr == nullptr) return ToolResult::error (err); idx = session.indexOf (tr); }
                 if (idx <= 0)
                 {
                     juce::var nt (new juce::DynamicObject()); set (nt, "kind", "audio"); set (nt, "name", r.source.getFileNameWithoutExtension().substring (0, 30) + (r.stem.isNotEmpty() ? " " + r.stem : juce::String()));
                     idx = firstNumber (call ("add_track", nt).text);
                     if (idx <= 0) return ToolResult::ok (s + "\n(Could not add a track for it - import it yourself with import_audio.)");
                 }
                 juce::var im (new juce::DynamicObject()); set (im, "track", idx); set (im, "path", res.file.getFullPathName());
                 if (has (a, "start_bar_in_session")) set (im, "start_bar", (double) a["start_bar_in_session"]); else set (im, "start_seconds", 0.0);
                 auto ir = call ("import_audio", im);
                 if (ir.isError) return ToolResult::ok (s + "\n(It is written, but the import failed: " + ir.text + ")");
                 s << "\nOn track " << idx << ".";
                 if (ui.refresh) ui.refresh();
             }
             else if (to == "slicer")
             {
                 juce::var sl (new juce::DynamicObject()); set (sl, "action", "load"); set (sl, "file", res.file.getFullPathName());
                 if (has (a, "track")) set (sl, "track", a["track"]);
                 set (sl, "deck", str (a, "deck", "A"));
                 if (res.outBars > 0) set (sl, "bars", res.outBars);
                 auto sr2 = call ("slicer", sl);
                 s << "\n" << (sr2.isError ? "(Written, but the slicer refused it: " + sr2.text + ")" : sr2.text);
             }
             else if (to == "sampler")
             {
                 juce::var sa (new juce::DynamicObject()); set (sa, "action", "add"); set (sa, "file", res.file.getFullPathName());
                 if (has (a, "track")) set (sa, "track", a["track"]);
                 set (sa, "root", has (a, "root") ? (int) a["root"] : 60);
                 auto sr2 = call ("sampler", sa);
                 s << "\n" << (sr2.isError ? "(Written, but the sampler refused it: " + sr2.text + ")" : sr2.text);
             }
             return ToolResult::ok (s);
         });
}
