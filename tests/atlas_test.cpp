// Squelchmoth 1.96 - Atlas known-answer test. Three things are checked here, none of which need the engine:
//   1. every record is legal and plays: its kit and presets are spelled the way the program spells them, its
//      rows are 16 steps, its tempo range and traits are inside sane bounds, and the Architect builds a
//      complete beat from it whose tempo, feel and section map are the record's;
//   2. the resolver picks the record a plain request must pick - a table of requests with the answer written
//      down, so a change that moves one of them fails here;
//   3. nothing that ships carries a name. The Atlas is checked against a list of artist, producer and product
//      names: a record that names one fails the test. (The roster lives only in docs/internal.)
#include <JuceHeader.h>
#include "BeatArchitect.h"
#include "Atlas.h"
#include <cstdio>
#include <set>

static int passed = 0, failed = 0;
static void check (bool ok, const juce::String& what) { std::printf ("  %s %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8()); ok ? ++passed : ++failed; }

// The kits the drum engine knows (Source/KitInfo.h) and the Pollen presets the earlier style cards already use.
// A record may only point at these, because anything else would silently leave a default sound in the beat.
static const char* kits[] = {
    "Mothwing 808", "Hive 909", "Chrome Trap", "Velvet Lo-Fi", "Dust Acoustic", "Neon Trap", "Drill Smoke",
    "Afro Sun", "Amapiano Log", "Dembow Heat", "Jersey Bounce", "Phonk Cowbell", "Boom Bap Crates", "House Silk",
    "Techno Steel", "R&B Velvet", "Rock Room", "Memphis Tape", "Plugg Pillow", "Rage Red", "Hyperpop Pink",
    "Garage Swing", "Grime Concrete", "Baile Funk", "Bossa Brush", "Gospel Live", "Neo-Soul Dust" };

int main()
{
    std::printf ("== Atlas ==\n");
    auto& rs = Atlas::records();
    check (rs.size() >= 25, "the Atlas holds " + juce::String ((int) rs.size()) + " style records (" + Atlas::count() + ")");

    // ---- 1. every record is legal ------------------------------------------------------------------------
    {
        juce::String bad; std::set<juce::String> ids;
        std::set<juce::String> presets;                       // every preset any card (Atlas or not) asks for
        for (auto& c : Architect::cards())
            for (auto* p : { c.chordPreset, c.padPreset, c.leadPreset, c.counterPreset }) presets.insert (p);

        for (auto& r : rs)
        {
            if (! ids.insert (r.id.toLowerCase()).second) bad << r.id << ": the id is used twice. ";
            if (r.id.containsAnyOf (" _") || r.id != r.id.toLowerCase()) bad << r.id << ": an id is lower case with dashes. ";
            if (r.card.bpmLo < 40 || r.card.bpmHi > 220 || r.card.bpmLo > r.card.bpmHi)
                bad << r.id << ": tempo range " << r.card.bpmLo << "-" << r.card.bpmHi << ". ";
            if (r.card.swing < 0.4 || r.card.swing > 0.75) bad << r.id << ": swing " << r.card.swing << ". ";
            if (r.card.hatRate != 4 && r.card.hatRate != 8 && r.card.hatRate != 16 && r.card.hatRate != 32)
                bad << r.id << ": hat rate 1/" << r.card.hatRate << ". ";
            if (r.card.rollProb < 0.0 || r.card.rollProb > 1.0 || r.card.glideProb < 0.0 || r.card.glideProb > 1.0
                || r.card.octaveProb < 0.0 || r.card.octaveProb > 1.0) bad << r.id << ": a probability is outside 0 to 1. ";
            if (r.card.form.empty()) bad << r.id << ": no arrangement. ";
            int formBars = 0; for (auto& s : r.card.form) { if (s.bars < 2 || s.bars > 32) bad << r.id << ": a section of " << s.bars << " bars. "; formBars += s.bars; }
            if (formBars < 32) bad << r.id << ": the arrangement is only " << formBars << " bars. ";

            bool kitOk = false; for (auto* k : kits) if (juce::String (k) == r.card.kit) kitOk = true;
            if (! kitOk) bad << r.id << ": kit \"" << r.card.kit << "\" is not one the drum engine knows. ";
            for (auto* p : { r.card.chordPreset, r.card.padPreset, r.card.leadPreset, r.card.counterPreset })
                if (presets.find (p) == presets.end()) bad << r.id << ": preset \"" << p << "\" is spelled no way the program knows. ";

            for (auto* row : r.card.kicks) if (juce::String (row).length() != 16) bad << r.id << ": a kick row is not 16 steps. ";
            for (auto* row : { r.card.snare, r.card.rim, r.card.openHat, r.card.perc })
                if (juce::String (row).length() != 16) bad << r.id << ": a drum row is not 16 steps. ";
            if (r.card.kicks.empty()) bad << r.id << ": no kick row. ";
            if (r.card.progressions.empty()) bad << r.id << ": no chord progression. ";

            if (r.traits.chordsPerLoop > 0 && (r.traits.chordsPerLoop < 1 || r.traits.chordsPerLoop > 8)) bad << r.id << ": chords a loop " << r.traits.chordsPerLoop << ". ";
            if (r.traits.lufs > Atlas::unknown && (r.traits.lufs < -24.0 || r.traits.lufs > -3.0)) bad << r.id << ": loudness " << r.traits.lufs << " LUFS. ";
            if (r.researched && r.learnt.isEmpty()) bad << r.id << ": researched with no note reference. ";
        }
        check (bad.isEmpty(), "every record is legal: unique lower-case id, sane tempo / swing / hat rate / "
                              "probabilities, a 32-bar-or-longer arrangement, a kit and four presets the program "
                              "knows, 16-step rows, a progression" + (bad.isEmpty() ? juce::String() : " -- " + bad));
    }

    // ---- 2. every record plays, and plays itself ---------------------------------------------------------
    {
        juce::String bad; int built = 0;
        for (auto& r : rs)
        {
            Architect::Request rq; rq.card = &r.card; rq.seed = 11;
            auto p = Architect::generate (rq);
            if (p.bpm < r.card.bpmLo || p.bpm > r.card.bpmHi) { bad << r.id << ": built at " << p.bpm << " BPM, outside its own range. "; continue; }
            if (p.tracks.size() < 4) { bad << r.id << ": only " << (int) p.tracks.size() << " tracks. "; continue; }
            int bars = 0; for (auto& s : r.card.form) bars += s.bars;
            if (p.totalBars != bars) { bad << r.id << ": " << p.totalBars << " bars built against " << bars << " asked. "; continue; }
            if (p.minor != r.card.minorKey) { bad << r.id << ": built " << (p.minor ? "minor" : "major") << " against its own record. "; continue; }
            bool drums = false, bass = false;
            for (auto& t : p.tracks) { if (t.role == "drums") drums = true; if (t.role == "bass" || t.role == "808") bass = true; }
            if (! drums) { bad << r.id << ": no drum track. "; continue; }
            if (! bass && r.card.sub) { bad << r.id << ": a record with a sub built no bass track. "; continue; }
            ++built;
        }
        check (bad.isEmpty() && built == (int) rs.size(),
               juce::String (built) + " of " + juce::String ((int) rs.size()) + " records build a complete beat at "
               "their own tempo, in their own mode, with their own section map" + (bad.isEmpty() ? juce::String() : " -- " + bad));
    }

    // ---- 3. the resolver: a table of plain requests with the answer written down --------------------------
    {
        struct Want { const char* request; const char* id; };
        static const Want table[] = {
            { "uk drill",                       "drill-uk" },
            { "dark uk drill 142",              "drill-uk" },
            { "london drill",                   "drill-uk" },
            { "brooklyn drill",                 "drill-ny" },
            { "new york drill beat",            "drill-ny" },
            { "ny drill",                       "drill-ny" },
            { "chicago drill",                  "drill-chicago" },
            { "sample drill",                   "drill-sample" },
            { "jersey drill",                   "drill-jersey" },
            { "jersey club",                    "jersey-club" },
            { "drill",                          "drill-uk" },
            { "plugg",                          "plugg-classic" },
            { "pluggnb",                        "pluggnb" },
            { "jazzy pluggnb with rhodes",      "pluggnb" },
            { "rage beat",                      "rage" },
            { "opium",                          "rage" },
            { "detroit trap",                   "trap-detroit" },
            { "no melody detroit slide",        "trap-detroit" },
            { "jerk",                           "trap-jerk" },
            { "west coast trap",                "trap-west" },
            { "dark trap",                      "trap-dark" },
            { "menacing dark trap",             "trap-dark" },
            { "mainstream trap banger",         "trap-mainstream" },
            { "melodic trap sad guitar",        "melodic-trap" },
            { "boom bap",                       "boom-bap" },
            { "golden era boom bap",            "boom-bap" },
            { "lo-fi study beat",               "lo-fi" },
            { "sleepy lofi",                    "lo-fi" },
            { "amapiano log drum",              "amapiano" },
            { "afrobeats lagos",                "afrobeats" },
            { "reggaeton perreo",               "reggaeton" },
            { "neo-soul",                       "neo-soul" },
            { "slow jam for a singer",          "r-b" },
            { "house four on the floor",        "house" },
            { "memphis phonk",                  "phonk-memphis" },
            { "classic phonk tape hiss",        "phonk-memphis" },
            { "drift phonk",                    "phonk-drift" },
            { "cowbell drift",                  "phonk-drift" },
            { "aggressive gym phonk",           "phonk-drift" },
            { "brazilian phonk",                "phonk-brazilian" },
            { "tamborzao funk phonk",           "phonk-brazilian" },
            { "russian phonk choir",            "phonk-russian" },
            { "dark horror phonk",              "phonk-dark" },
            { "cinematic phonk orchestral",     "phonk-cinematic" },
            { "raver phonk hardstyle",          "phonk-raver" },
            { "hardphonk",                      "phonk-raver" },
            { "2 step garage",                  "garage-2step" },
            { "uk garage shuffle",              "garage-2step" },
            { "garage chops rhodes",            "garage-2step" },
            { "speed garage reese",             "garage-speed" },
            { "future garage atmospheric",      "garage-future" },
            { "moody future garage",            "garage-future" },
            { "dubstep",                        "dubstep" },
            { "half time dubstep sub bass",     "dubstep" },
            { "g-funk west coast",              "west-coast" },
            // batch 3
            { "trap soul",                      "trap-soul" },
            { "slow moody rhodes singer",       "trap-soul" },
            { "grime",                          "grime" },
            { "eski london mc",                 "grime" },
            { "latin trap",                     "latin-trap" },
            { "spanish rap flamenco",           "latin-trap" },
            { "afro house",                     "afro-house" },
            { "amapiano conga shaker",          "afro-house" },
            { "dancehall",                      "dancehall" },
            { "dembow riddim island",           "dancehall" },
            { "hyperpop",                       "hyperpop" },
            { "clipped glitch maximal",         "hyperpop" },
            { "gospel",                         "gospel" },
            { "church choir praise organ",      "gospel" },
            { "drum and bass",                  "drum-and-bass" },
            { "dnb 174 rolling",                "drum-and-bass" },
            { "baile funk",                     "baile-funk" },
            { "brazilian favela tamborzao",     "baile-funk" },
            { "techno",                         "techno" },
            { "warehouse hypnotic driving",     "techno" },
            // batch 4
            { "trance",                         "trance" },
            { "uplifting euphoric breakdown",   "trance" },
            { "hardstyle",                      "hardstyle" },
            { "reverse bass hard dance",        "hardstyle" },
            { "sexy drill",                     "drill-sexy" },
            { "flirty soulful drill",           "drill-sexy" },
            { "country trap",                   "country-trap" },
            { "banjo dobro twang",              "country-trap" },
            { "afro drill",                     "drill-afro" },
            { "drumless",                       "drumless" },
            { "no drums loop only",             "drumless" },
            { "jazz rap",                       "jazz-rap" },
            { "jazzhop vibraphone upright",     "jazz-rap" },
            { "cloud rap",                      "cloud-rap" },
            { "hazy washed ethereal",           "cloud-rap" },
            { "emo rap",                        "emo-rap" },
            { "sad guitar loop melancholy",     "emo-rap" },
        };
        juce::String bad; int right = 0;
        for (auto& w : table)
        {
            auto* r = Atlas::find (w.request);
            if (r != nullptr && r->id == w.id) ++right;
            else bad << "\"" << w.request << "\" -> " << (r != nullptr ? r->id : juce::String ("nothing")) << " (wanted " << w.id << "). ";
        }
        // source strength must be stated, and a weak single source must be called weak in the record's own words
        {
            juce::String wrong; int weak = 0, strong = 0;
            for (auto& r : Atlas::records())
            {
                if (! r.researched) continue;
                const auto words = Atlas::describe (r);
                if (r.weakSource)
                {
                    ++weak;
                    if (! words.contains ("Source strength: WEAK") || ! words.contains ("unverified"))
                        wrong << r.id << " does not call its weak source weak. ";
                    if (r.sources > 1) wrong << r.id << " is marked weak but claims more than one source. ";
                }
                else if (r.sources >= 2)
                {
                    ++strong;
                    if (! words.contains (juce::String (r.sources) + " independent sources"))
                        wrong << r.id << " does not report its source count. ";
                }
            }
            check (wrong.isEmpty() && weak > 0 && strong > 0,
                   juce::String (strong) + " records report two or more independent sources and "
                   + juce::String (weak) + " say in their own words that their one source is weak and unverified"
                   + (wrong.isEmpty() ? juce::String() : " -- " + wrong));
        }
        check (bad.isEmpty(), juce::String (right) + " of " + juce::String ((int) (sizeof (table) / sizeof (Want)))
               + " plain requests reach the record they must" + (bad.isEmpty() ? juce::String() : " -- " + bad));

        check (Atlas::find ("")->id.isNotEmpty() && Atlas::find ("qzxwv nonsense")->id.isNotEmpty(),
               "an empty request and a request of nonsense both still answer with a record, never nothing");
        check (Atlas::byId ("drill-uk") != nullptr && Atlas::byId ("DRILL-UK") != nullptr && Atlas::byId ("no-such") == nullptr,
               "a record can be fetched by its id whatever the case, and an unknown id answers nothing");
    }

    // ---- 4. nothing that ships carries a name ------------------------------------------------------------
    {
        // A sample of the roster and of the products Squelchmoth is measured against. If any of these appears in
        // a record's id, aliases, era, family, palette, provenance or conflict note, the Atlas has leaked a name.
        // Only names that are NOT also ordinary production words. "future" (future bass, future house), "young",
        // "lil", "chop" (chopped samples), "reason" and "massive" are all words a style record may legitimately
        // use, so they are not on this list; the ban on them is enforced by review, not by this check.
        static const char* names[] = {
            "melo", "metro boomin", "zaytoven", "wheezy", "tay keith", "mustard", "timbaland", "pharrell",
            "kanye", "carti", "uzi", "durk", "pop smoke", "central cee", "headie", "fivio", "sosa", "keef",
            "gunna", "three 6", "zirk", "tommy wright", "playa fly", "young chop", "todd edwards", "kode9",
            "fl studio", "ableton", "logic pro", "pro tools", "cubase", "omnisphere", "kontakt", "serum",
            "regroove", "monotone", "wurlitzer",
            "splice", "tracklib", "beatstars", "youtube", "spotify", "soundcloud" };
        juce::String leaked;
        for (auto& r : rs)
        {
            auto hay = (r.id + " " + r.family + " " + r.aliases + " " + r.era + " " + r.learnt + " " + r.conflict + " "
                        + r.card.kit + " " + r.card.chordPreset + " " + r.card.padPreset + " " + r.card.leadPreset
                        + " " + r.card.counterPreset).toLowerCase();
            for (auto* n : names)
            {
                // whole word only: "dre" must not fire on "hundred", "lil" must not fire on "still"
                juce::StringArray words; words.addTokens (hay.replace ("-", " ").replace (",", " ").replace (".", " "), " ", "");
                const juce::String name (n);
                if (name.contains (" ")) { if (hay.contains (name)) leaked << r.id << " names \"" << name << "\". "; }
                else if (words.contains (name)) leaked << r.id << " names \"" << name << "\". ";
            }
        }
        check (leaked.isEmpty(), "no record carries an artist, producer or product name"
               + (leaked.isEmpty() ? juce::String() : " -- " + leaked));

        juce::String noProvenance;
        for (auto& r : rs) if (r.researched && ! r.learnt.startsWith ("P12")) noProvenance << r.id << " ";
        check (noProvenance.isEmpty(), "every researched record points at the section of the research note it was "
               "written from" + (noProvenance.isEmpty() ? juce::String() : " -- " + noProvenance));
    }

    // ---- 5. the record in words and as data --------------------------------------------------------------
    {
        auto* uk = Atlas::byId ("drill-uk");
        const auto words = Atlas::describe (*uk);
        check (words.contains ("140 to 150 BPM") && words.contains ("half-time felt") && words.contains ("Drill Smoke")
               && words.contains ("Where the sources disagreed:"),
               "the record in words carries its own figures and says where the sources disagreed");

        auto* card = Atlas::byId ("modern-trap");
        const auto cardWords = Atlas::describe (*card);
        check (cardWords.contains ("no sources were read for this record"),
               "a record brought in from an earlier style card says plainly that no sources were read for it");

        const auto j = Atlas::json (*uk);
        check ((int) j["bpm_low"] == 140 && (bool) j["half_time"] && j["source_conflicts"].toString().isNotEmpty()
               && (bool) j["researched"] && j["form"].isArray(),
               "the record as data carries its tempo, feel, conflicts and arrangement");

        check (Atlas::number (Atlas::unknown).contains ("not stated"),
               "a figure no source stated reads as \"not stated by the sources\", never as a number");
    }

    std::printf ("== %d passed, %d failed ==\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
