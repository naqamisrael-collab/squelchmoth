#pragma once
// Squelchmoth 1.90 - the Reference Library: the user's OWN music, measured once and kept as numbers.
//
// He points Squelchmoth at folders of music he already has. Every file is listened to in the background by the same
// Reference Listener the chat uses (about 1 s of processor per minute of audio) and only the MEASUREMENTS are kept:
// tempo, key, swing, bar lines, sections, drum feel, sub behaviour, band balance. The audio itself is never copied,
// never uploaded and never put inside the product - it stays where it is on his disk.
//
// What the index is for:
//   - finding things     "a soulful loop near 70 BPM in F minor"  ->  the files that measure that way
//   - building from them "like the stuff in my Drill folder"      ->  the blueprint nearest that folder's middle
//   - SAMPLING           bar lines and key make "two bars from 1:14, fitted to my session" exact (see SampleTake.h)
//
// OURS: the index format, the search and its ranking, the folder walk. The measuring is SqRef (1.15, tested there).

#include <JuceHeader.h>
#include "SqReferenceDsp.h"
#include "ReferenceListener.h"
#include "Tasks.h"
#include <atomic>
#include <mutex>
#include <vector>

namespace RefLib
{
    inline constexpr int indexVersion = 1;

    /** Tests only: puts the whole library somewhere else so a real one is never touched. */
    inline juce::File& testFolder() { static juce::File f; return f; }

    inline juce::File folder()
    {
        if (testFolder() != juce::File()) { testFolder().createDirectory(); return testFolder(); }
        const auto over = juce::SystemStats::getEnvironmentVariable ("SQUELCH_LIBRARY", {});
        auto f = over.isNotEmpty() ? juce::File (over)
                                   : juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Squelchmoth").getChildFile ("Reference Library");
        f.createDirectory(); return f;
    }
    inline juce::File indexFile() { return folder().getChildFile ("index.json"); }

    inline bool isMusicFile (const juce::File& f)
    {
        const auto e = f.getFileExtension().toLowerCase();
        return e == ".wav" || e == ".aif" || e == ".aiff" || e == ".flac" || e == ".mp3" || e == ".ogg" || e == ".m4a" || e == ".wma";
    }

    struct Section { juce::String name; double startSec = 0; int bars = 0, elements = 0; };

    /** One file, as measured. Everything here is a number or a name - no audio. */
    struct Entry
    {
        juce::String path, name, folderName;
        juce::int64 size = 0, modified = 0;
        double seconds = 0, sampleRate = 0;
        int channels = 0;
        bool analysed = false; juce::String error;
        double bpm = 0, bpmConfidence = 0, swing = 0.5;
        int keyRoot = 0; bool minor = false; float keyConfidence = 0; juce::String keyName;
        float subPresence = 0, hatDensity = 0, pumpDb = 0;
        std::array<float, 6> bandDb {};
        std::array<float, 3> width {};
        std::vector<double> bars;            // bar start times in seconds: what makes a sample land on the beat
        std::vector<Section> sections;
        juce::String chordLoop;              // the first section's chords, as roman numerals
        juce::String source, note;           // 1.93: where it came from, and what the user was told about using it

        /** Whether the measurement still belongs to the file on disk. */
        bool matches (const juce::File& f) const { return f.getSize() == size && f.getLastModificationTime().toMilliseconds() == modified; }
        double barSeconds() const { return bpm > 0 ? 240.0 / bpm : 0.0; }   // a 4/4 bar
    };

    inline juce::String noteNames (int root, bool minor)
    {
        static const char* const n[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return juce::String (n[((root % 12) + 12) % 12]) + (minor ? " minor" : " major");
    }
    /** "F#m", "Bb", "C minor", "f# minor" -> root 0-11 and minor; false when it is not a key.
        What follows the note must be a mode word and nothing else, so an ordinary word that happens to start with a
        note letter ("drill", "bass") is NOT read as a key. */
    inline bool parseKey (const juce::String& text, int& root, bool& minor)
    {
        auto s = text.trim(); if (s.isEmpty()) return false;
        static const char* const letters = "C D EF G A B";      // index = semitone
        int base = -1; for (int i = 0; i < 12; ++i) if (letters[i] != ' ' && juce::CharacterFunctions::toUpperCase (s[0]) == (juce::juce_wchar) letters[i]) { base = i; break; }
        if (base < 0) return false;
        s = s.substring (1);
        while (s.isNotEmpty() && (s[0] == '#' || s[0] == 'b' || s[0] == 's' || s[0] == 'S' || s[0] == juce::juce_wchar (0x266f) || s[0] == juce::juce_wchar (0x266d)))
        {
            base = (base + (s[0] == 'b' || s[0] == juce::juce_wchar (0x266d) ? 11 : 1)) % 12;
            s = s.substring (1);
        }
        s = s.trim().toLowerCase();
        if (s.startsWithChar ('-') || s.startsWithChar ('/')) s = s.substring (1).trim();
        if (s == "" || s == "maj" || s == "major") { root = base; minor = false; return true; }
        if (s == "m" || s == "min" || s == "minor") { root = base; minor = true; return true; }
        return false;
    }

    //==========================================================================
    /** Reading and writing the index. */
    inline juce::var toVar (const Entry& e)
    {
        auto o = new juce::DynamicObject();
        auto set = [o] (const char* k, const juce::var& v) { o->setProperty (k, v); };
        set ("path", e.path); set ("size", (double) e.size); set ("modified", (double) e.modified);
        set ("seconds", e.seconds); set ("rate", e.sampleRate); set ("channels", e.channels);
        set ("analysed", e.analysed); if (e.error.isNotEmpty()) set ("error", e.error);
        set ("bpm", e.bpm); set ("bpmConfidence", e.bpmConfidence); set ("swing", e.swing);
        set ("keyRoot", e.keyRoot); set ("minor", e.minor); set ("keyConfidence", (double) e.keyConfidence);
        set ("sub", (double) e.subPresence); set ("hats", (double) e.hatDensity); set ("pump", (double) e.pumpDb);
        juce::Array<juce::var> bands; for (auto v : e.bandDb) bands.add ((double) v); set ("bands", bands);
        juce::Array<juce::var> w; for (auto v : e.width) w.add ((double) v); set ("width", w);
        juce::Array<juce::var> bars; for (auto v : e.bars) bars.add (v); set ("bars", bars);
        juce::Array<juce::var> secs;
        for (auto& s : e.sections) { auto so = new juce::DynamicObject(); so->setProperty ("name", s.name); so->setProperty ("at", s.startSec); so->setProperty ("bars", s.bars); so->setProperty ("elements", s.elements); secs.add (juce::var (so)); }
        set ("sections", secs);
        if (e.chordLoop.isNotEmpty()) set ("chords", e.chordLoop);
        if (e.source.isNotEmpty()) set ("source", e.source);
        if (e.note.isNotEmpty()) set ("note", e.note);
        return juce::var (o);
    }
    inline Entry fromVar (const juce::var& v)
    {
        Entry e;
        e.path = v["path"].toString(); const juce::File f (e.path); e.name = f.getFileNameWithoutExtension(); e.folderName = f.getParentDirectory().getFileName();
        e.size = (juce::int64) (double) v["size"]; e.modified = (juce::int64) (double) v["modified"];
        e.seconds = v["seconds"]; e.sampleRate = v["rate"]; e.channels = (int) v["channels"];
        e.analysed = (bool) v["analysed"]; e.error = v["error"].toString();
        e.bpm = v["bpm"]; e.bpmConfidence = v["bpmConfidence"]; e.swing = v["swing"];
        e.keyRoot = (int) v["keyRoot"]; e.minor = (bool) v["minor"]; e.keyConfidence = (float) (double) v["keyConfidence"];
        e.keyName = noteNames (e.keyRoot, e.minor);
        e.subPresence = (float) (double) v["sub"]; e.hatDensity = (float) (double) v["hats"]; e.pumpDb = (float) (double) v["pump"];
        if (auto a = v["bands"].getArray()) for (int i = 0; i < juce::jmin (6, a->size()); ++i) e.bandDb[(size_t) i] = (float) (double) (*a)[i];
        if (auto a = v["width"].getArray()) for (int i = 0; i < juce::jmin (3, a->size()); ++i) e.width[(size_t) i] = (float) (double) (*a)[i];
        if (auto a = v["bars"].getArray()) for (auto& b : *a) e.bars.push_back ((double) b);
        if (auto a = v["sections"].getArray()) for (auto& s : *a) e.sections.push_back ({ s["name"].toString(), (double) s["at"], (int) s["bars"], (int) s["elements"] });
        e.chordLoop = v["chords"].toString();
        e.source = v["source"].toString(); e.note = v["note"].toString();
        return e;
    }

    //==========================================================================
    class Index
    {
    public:
        static Index& get() { static Index i; i.loadOnce(); return i; }

        juce::StringArray folders()
        {
            std::lock_guard<std::mutex> lk (lock); return folderList;
        }
        /** Adds a folder to watch. Returns how many music files are in it (including the ones already known). */
        int addFolder (const juce::File& f, juce::String& err)
        {
            if (! f.isDirectory()) { err = f.getFullPathName() + " is not a folder."; return 0; }
            {
                std::lock_guard<std::mutex> lk (lock);
                if (folderList.contains (f.getFullPathName())) { err = "That folder is already in the library."; return 0; }
                folderList.add (f.getFullPathName());
            }
            save();
            return countMusicIn (f);
        }
        bool removeFolder (const juce::String& path, bool forgetFiles)
        {
            bool had = false;
            {
                std::lock_guard<std::mutex> lk (lock);
                for (int i = folderList.size(); --i >= 0;)
                    if (folderList[i] == path || folderList[i].equalsIgnoreCase (path) || juce::File (folderList[i]).getFileName().equalsIgnoreCase (path))
                    { const auto gone = folderList[i]; folderList.remove (i); had = true;
                      if (forgetFiles) for (int k = (int) entries.size(); --k >= 0;) if (entries[(size_t) k].path.startsWith (gone)) entries.erase (entries.begin() + k); }
            }
            if (had) save();
            return had;
        }
        static int countMusicIn (const juce::File& f)
        {
            int n = 0;
            for (const auto& it : juce::RangedDirectoryIterator (f, true, "*", juce::File::findFiles)) if (isMusicFile (it.getFile())) ++n;
            return n;
        }

        std::vector<Entry> all() { std::lock_guard<std::mutex> lk (lock); return entries; }
        int size()               { std::lock_guard<std::mutex> lk (lock); return (int) entries.size(); }
        int numAnalysed()        { std::lock_guard<std::mutex> lk (lock); int n = 0; for (auto& e : entries) if (e.analysed) ++n; return n; }

        /** The measurement for one file, or nothing when it has not been listened to (or has changed since). */
        std::optional<Entry> find (const juce::File& f)
        {
            std::lock_guard<std::mutex> lk (lock);
            for (auto& e : entries) if (e.path == f.getFullPathName() && e.matches (f)) return e;
            return {};
        }
        void put (const Entry& e)
        {
            {
                std::lock_guard<std::mutex> lk (lock);
                bool replaced = false;
                for (auto& x : entries) if (x.path == e.path) { x = e; replaced = true; break; }
                if (! replaced) entries.push_back (e);
            }
            save();
        }
        void clear() { { std::lock_guard<std::mutex> lk (lock); entries.clear(); } save(); }
        /** Forgets one file's measurements (the file itself is left alone). True when it was there. */
        bool forget (const juce::String& path)
        {
            bool had = false;
            {
                std::lock_guard<std::mutex> lk (lock);
                for (int i = (int) entries.size(); --i >= 0;)
                    if (entries[(size_t) i].path == path) { entries.erase (entries.begin() + i); had = true; }
            }
            if (had) save();
            return had;
        }

        void save()
        {
            juce::Array<juce::var> arr; juce::StringArray fl;
            { std::lock_guard<std::mutex> lk (lock); for (auto& e : entries) arr.add (toVar (e)); fl = folderList; }
            auto o = new juce::DynamicObject();
            o->setProperty ("version", indexVersion);
            juce::Array<juce::var> fv; for (auto& f : fl) fv.add (f);
            o->setProperty ("folders", fv); o->setProperty ("files", arr);
            indexFile().replaceWithText (juce::JSON::toString (juce::var (o), false));
        }
        void reload() { loaded = false; loadOnce(); }

    private:
        void loadOnce()
        {
            if (loaded.exchange (true)) return;
            const auto v = juce::JSON::parse (indexFile());
            std::lock_guard<std::mutex> lk (lock);
            folderList.clear(); entries.clear();
            if (auto a = v["folders"].getArray()) for (auto& f : *a) folderList.add (f.toString());
            if (auto a = v["files"].getArray()) for (auto& e : *a) entries.push_back (fromVar (e));
        }
        std::atomic<bool> loaded { false };
        std::mutex lock;
        juce::StringArray folderList;
        std::vector<Entry> entries;
    };

    //==========================================================================
    /** Measures one file and puts it in the index. Slow (about 1 s a minute of audio); call it off the message thread. */
    inline Entry measure (const juce::File& f, double mostSeconds = 480.0)
    {
        Entry e; e.path = f.getFullPathName(); e.name = f.getFileNameWithoutExtension(); e.folderName = f.getParentDirectory().getFileName();
        e.size = f.getSize(); e.modified = f.getLastModificationTime().toMilliseconds();
        std::vector<float> L, R; double fs = 44100;
        if (! RefListen::readStereo (f, 0.0, mostSeconds, L, R, fs, e.error)) return e;
        e.sampleRate = fs; e.channels = 2; e.seconds = (double) L.size() / juce::jmax (1.0, fs);
        const auto r = SqRef::analyse (L.data(), R.data(), (int) L.size(), fs);
        if (! r.ok) { e.error = r.error.isNotEmpty() ? r.error : juce::String ("Could not be measured"); return e; }
        e.analysed = true;
        e.bpm = r.bpm; e.bpmConfidence = r.bpmConfidence; e.swing = r.swing;
        e.keyRoot = r.keyRoot; e.minor = r.minor; e.keyConfidence = r.keyConfidence; e.keyName = noteNames (r.keyRoot, r.minor);
        e.subPresence = r.subPresence; e.hatDensity = r.hatDensity; e.pumpDb = r.pumpDb;
        e.bandDb = r.bandDb; e.width = r.widthBands;
        e.bars = r.bars;
        for (auto& s : r.sections)
        {
            const double at = s.startBar >= 0 && s.startBar < (int) r.bars.size() ? r.bars[(size_t) s.startBar] : 0.0;
            e.sections.push_back ({ s.name, at, s.bars, s.elements });
        }
        e.chordLoop = RefListen::loopUnit (RefListen::chordLoop (r, 0, 8, true)).joinIntoString (" ");
        return e;
    }

    //==========================================================================
    /** The background scan: walks the folders and measures what is new or changed. One file at a time. */
    class Scan : private juce::Thread
    {
    public:
        static Scan& get() { static Scan s; return s; }
        Scan() : juce::Thread ("Library scan") {}
        ~Scan() override { stopThread (4000); }

        bool running() const { return isThreadRunning(); }
        int done() const     { return finished.load(); }
        int total() const    { return toDo.load(); }
        juce::String nowOn() { std::lock_guard<std::mutex> lk (m); return current; }

        /** Starts a scan. again = measure files already in the index too. Returns how many files are queued. */
        int start (bool again = false)
        {
            if (isThreadRunning()) return -1;
            queue.clear(); finished = 0;
            auto& idx = Index::get();
            for (auto& fp : idx.folders())
            {
                const juce::File dir (fp); if (! dir.isDirectory()) continue;
                for (const auto& it : juce::RangedDirectoryIterator (dir, true, "*", juce::File::findFiles))
                {
                    const auto f = it.getFile();
                    if (! isMusicFile (f)) continue;
                    if (! again) { const auto e = idx.find (f); if (e && (e->analysed || e->error.isNotEmpty())) continue; }
                    queue.add (f.getFullPathName());
                }
            }
            toDo = queue.size();
            if (queue.isEmpty()) return 0;
            startThread (juce::Thread::Priority::low);
            return queue.size();
        }
        void stop() { signalThreadShouldExit(); }

    private:
        void run() override
        {
            const int task = Tasks::List::get().begin ("Listen to the Reference Library",
                                                       [this] { return toDo.load() > 0 ? (float) finished.load() / (float) toDo.load() : -1.0f; },
                                                       [this] { return juce::String (finished.load()) + " of " + juce::String (toDo.load()); }, true);
            const Tasks::Current cur (task);
            juce::String err;
            for (auto& p : queue)
            {
                if (threadShouldExit() || Tasks::stopAsked()) { err = "Stopped"; break; }
                { std::lock_guard<std::mutex> lk (m); current = juce::File (p).getFileName(); }
                Index::get().put (measure (juce::File (p)));
                ++finished;
            }
            { std::lock_guard<std::mutex> lk (m); current = {}; }
            Tasks::List::get().end (task, err);
        }
        juce::StringArray queue;
        std::atomic<int> finished { 0 }, toDo { 0 };
        std::mutex m; juce::String current;
    };

    //==========================================================================
    // Searching
    struct Query
    {
        juce::String text;                    // words that must all appear in the name, folder or key
        double bpm = 0, bpmTolerance = 6;     // 0 = any; a half/double match counts as a match
        bool haveKey = false; int keyRoot = 0; bool minor = false, keyMinorGiven = false;
        double minSeconds = 0, maxSeconds = 0;
        juce::String section;                 // only files that have a section of this name
        int limit = 20;
    };
    struct Hit { Entry entry; double score = 0; juce::String why; };

    /** How far apart two tempos are in a musical sense: half and double time count as near. */
    inline double tempoDistance (double a, double b)
    {
        if (a <= 0 || b <= 0) return 1e9;
        double best = 1e9;
        for (double m : { 0.5, 1.0, 2.0 }) best = juce::jmin (best, std::abs (a * m - b));
        return best;
    }

    inline std::vector<Hit> search (const std::vector<Entry>& entries, const Query& q)
    {
        juce::StringArray words; words.addTokens (q.text.toLowerCase(), " ", "\"");
        words.removeEmptyStrings();
        std::vector<Hit> hits;
        for (auto& e : entries)
        {
            if (! e.analysed) continue;
            if (q.minSeconds > 0 && e.seconds < q.minSeconds) continue;
            if (q.maxSeconds > 0 && e.seconds > q.maxSeconds) continue;
            const auto hay = (e.name + " " + e.folderName + " " + e.keyName + " " + e.chordLoop).toLowerCase();
            bool allWords = true; for (auto& w : words) if (! hay.contains (w)) { allWords = false; break; }
            if (! allWords) continue;
            if (q.section.isNotEmpty()) { bool has = false; for (auto& s : e.sections) if (s.name.equalsIgnoreCase (q.section)) has = true; if (! has) continue; }
            double score = 0; juce::String why;
            if (q.bpm > 0)
            {
                const double d = tempoDistance (e.bpm, q.bpm);
                if (d > q.bpmTolerance) continue;
                score += 100.0 - d * (90.0 / juce::jmax (0.5, q.bpmTolerance));
                why << juce::String (e.bpm, 1) << " BPM";
            }
            if (q.haveKey)
            {
                const bool sameRoot = ((e.keyRoot % 12) + 12) % 12 == ((q.keyRoot % 12) + 12) % 12;
                const bool sameMode = ! q.keyMinorGiven || e.minor == q.minor;
                // the relative major / minor shares every note, so it is a near match
                const int rel = q.minor ? (q.keyRoot + 3) % 12 : (q.keyRoot + 9) % 12;
                const bool relative = ((e.keyRoot % 12) + 12) % 12 == rel && e.minor != q.minor;
                if (sameRoot && sameMode) { score += 100.0; why << (why.isNotEmpty() ? ", " : "") << e.keyName; }
                else if (relative)        { score += 55.0;  why << (why.isNotEmpty() ? ", " : "") << e.keyName + " (relative)"; }
                else continue;
            }
            score += 20.0 * e.keyConfidence + 20.0 * e.bpmConfidence;
            if (! words.isEmpty()) score += 30.0;
            hits.push_back ({ e, score, why });
        }
        std::sort (hits.begin(), hits.end(), [] (const Hit& a, const Hit& b) { return a.score != b.score ? a.score > b.score : a.entry.name < b.entry.name; });
        if ((int) hits.size() > juce::jmax (1, q.limit)) hits.resize ((size_t) juce::jmax (1, q.limit));
        return hits;
    }

    /** Where downloaded references and samples are kept: a folder inside the first watched folder, or a library
        folder of its own, so a scan finds them like anything else. */
    inline juce::File downloadFolder()
    {
        auto f = folder().getChildFile ("Downloaded");
        f.createDirectory(); return f;
    }

    /** Sites whose audio is not ours to take, whatever a link looks like. The rule is the owner's own, from the start
        of this project: original work, nothing of theirs copied, and no downloader for streaming sites. */
    inline juce::String refuseSource (const juce::String& url)
    {
        static const char* const closed[] = { "youtube.com", "youtu.be", "googlevideo.com", "spotify.com", "scdn.co",
                                              "soundcloud.com", "sndcdn.com", "apple.com/music", "music.apple.com",
                                              "deezer.com", "tidal.com", "audiomack.com", "bandcamp.com", "datpiff.com",
                                              "mixtapemonkey.com", "my-free-mp3", "mp3juice", "y2mate", "savefrom",
                                              "ytmp3", "320kbps", "mp3download" };
        const auto u = url.toLowerCase();
        for (auto c : closed)
            if (u.contains (c))
                return juce::String ("That is a streaming or sharing site (") + c + "). Squelchmoth does not take audio from those: the records there belong to whoever made them, "
                       "and a sample copied out of one cannot be released. Fetch only files a site offers you outright - your own uploads, a maker's free download, a sample pack you bought, "
                       "or music published under a licence that allows it. Anything already on this computer can simply be added with library action add_folder.";
        return {};
    }

    /** One line describing a file, the way the tool and the window both say it. */
    inline juce::String line (const Entry& e)
    {
        juce::String s;
        s << e.name << "  -  " << (e.bpm > 0 ? juce::String (e.bpm, 1) + " BPM" : juce::String ("tempo unknown"))
          << ", " << e.keyName << ", " << juce::String (juce::roundToInt (e.seconds / 60.0)) << ":" << juce::String (juce::roundToInt (std::fmod (e.seconds, 60.0))).paddedLeft ('0', 2);
        if (! e.sections.empty()) { s << ", " << (int) e.sections.size() << " sections"; }
        if (e.chordLoop.isNotEmpty()) s << ", " << e.chordLoop;
        s << "\n      " << e.path;
        if (e.source.isNotEmpty()) s << "\n      from " << e.source << (e.note.isNotEmpty() ? "  (" + e.note + ")" : juce::String());
        return s;
    }
}
