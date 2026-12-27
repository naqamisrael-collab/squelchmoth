#pragma once
// Squelchmoth - building from the reference bank (2.69).
//
// When build_beat is asked for a style by word and nothing about the drums or the chords is written out, it takes
// one reference of that style from the bank (RefBank.h: what was heard, part by part, in reference beats) and
// builds on it: its tempo and key unless others were asked for, the drum rows that recur in it, where its 808 lands,
// how its chords move, and how far under the drums its bass and its music sit. Instruments and tune are written
// fresh. Plain trap and drill are left alone: they passed by ear as the style cards have them.

#include "RefBank.h"
#include "Songbook.h"
#include "RefTone.h"

namespace RefBank
{
    /** The bank's style for the words asked for; empty when the bank has nothing for them. */
    inline juce::String groupFor (const juce::String& styleWords)
    {
        const auto s = styleWords.toLowerCase();
        struct W { const char* word; const char* group; };
        static const W words[] = { { "soul sample", "soul sample" }, { "sample beat", "soul sample" }, { "chipmunk", "soul sample" }, { "soulful rap", "soul sample" }, { "70s soul", "soul sample" },
                                   { "neo soul", "neo soul" }, { "neo-soul", "neo soul" }, { "neosoul", "neo soul" }, { "90s r&b", "90s r&b" }, { "90s rnb", "90s r&b" }, { "2000s r&b", "90s r&b" }, { "new jack", "90s r&b" },
                                   { "amapiano", "amapiano" }, { "afrobeat", "afrobeats" }, { "afroswing", "afrobeats" }, { "afro swing", "afrobeats" }, { "afro r&b", "afrobeats" }, { "afro", "afrobeats" },
                                   { "ny drill", "ny drill" }, { "new york drill", "ny drill" }, { "brooklyn drill", "ny drill" },
                                   { "quiet storm", "quiet storm" }, { "80s soul", "quiet storm" }, { "80s r&b", "quiet storm" }, { "sophisti", "quiet storm" },
                                   { "laid back", "laid back" }, { "laid-back", "laid back" }, { "luxury rap", "laid back" }, { "smooth west coast", "laid back" }, { "cruising", "laid back" },
                                   { "dark west coast", "dark west coast" }, { "stockton", "dark west coast" },
                                   { "chill rap", "chill rap" }, { "lyrical", "chill rap" },
                                   { "pain rap", "pain rap" }, { "pain", "pain rap" }, { "sacramento", "pain rap" }, { "street soul", "pain rap" },
                                   { "jazz rap", "jazz rap" }, { "jazz", "jazz rap" },
                                   { "trap soul", "trap soul" }, { "trapsoul", "trap soul" },
                                   { "r&b", "r&b" }, { "rnb", "r&b" }, { "r and b", "r&b" }, { "slow jam", "r&b" }, { "soul", "r&b" },
                                   { "bay area", "bay area" }, { "mobb", "bay area" }, { "hyphy", "bay area" }, { "oakland", "bay area" }, { "vallejo", "bay area" },
                                   { "g-funk", "g-funk" }, { "g funk", "g-funk" }, { "gfunk", "g-funk" }, { "long beach", "g-funk" },
                                   { "west coast", "west coast" }, { "westcoast", "west coast" },
                                   { "detroit", "detroit" }, { "memphis", "memphis" }, { "dallas", "dallas" }, { "texas", "dallas" }, { "soul trap", "dallas" },
                                   { "melodic", "melodic trap" }, { "dark trap", "dark trap" }, { "cinematic", "dark trap" },
                                   { "reggae", "reggae" }, { "dancehall", "reggae" },
                                   { "boom bap", "hip hop" }, { "boombap", "hip hop" }, { "east coast", "hip hop" }, { "hip hop", "hip hop" }, { "hip-hop", "hip hop" }, { "hiphop", "hip hop" } };
        for (auto& w : words)
            if (s.contains (w.word))
            {
                for (auto& r : table()) if (juce::String (r.group) == w.group) return w.group;
                if (! Songbook::forStyle (w.group).empty()) return w.group;      // 2.70: written loops need no reference to exist
                continue;      // no reference of that style yet: a broader word in the request may still have one
            }
        return {};
    }

    /** The style record a bank style is built on, where the words alone would pick the wrong one ("laid back" is not a
        trap beat with an electric piano). Empty = let the words choose. */
    inline juce::String baseRecordFor (const juce::String& group)
    {
        struct B { const char* group; const char* record; };
        static const B bases[] = { { "laid back", "trap-soul" }, { "chill rap", "trap-soul" }, { "neo soul", "trap-soul" }, { "90s r&b", "trap-soul" }, { "quiet storm", "trap-soul" },
                                   { "soul sample", "boom-bap" }, { "jazz rap", "jazz-rap" }, { "pain rap", "trap-west" }, { "dallas", "trap-detroit" }, { "dark west coast", "trap-detroit" }, { "reggae", "dancehall" } };
        for (auto& b : bases) if (group == b.group) return b.record;
        return {};
    }

    inline std::vector<const Ref*> forGroup (const juce::String& group)
    {
        std::vector<const Ref*> out;
        for (auto& r : table()) if (group == r.group) out.push_back (&r);
        return out;
    }

    /** 2.69: which recorded instrument plays a part in a style the bank knows (empty = keep the style's own sound).
        A few choices a part, turned by the seed, so two beats of one style do not share a band. */
    inline juce::String recordedFor (const juce::String& group, const juce::String& role, int seed)
    {
        struct Row { const char* group; const char* role; std::vector<const char*> names; };
        static const std::vector<Row> rows {
            { "r&b", "chords", { "Reed Electric Piano", "FM Electric Piano", "Grand Piano" } }, { "r&b", "pad", { "String Section" } },
            { "r&b", "melody", { "Vibraphone", "Acoustic Guitar", "Flute", "Harp" } },            { "r&b", "counter", { "Harp", "Pizzicato Strings", "Kalimba" } },
            { "trap soul", "chords", { "FM Electric Piano", "Reed Electric Piano" } },           { "trap soul", "pad", { "String Section" } },
            { "trap soul", "melody", { "Kalimba", "Vibraphone", "Acoustic Guitar" } },           { "trap soul", "counter", { "Harp" } },
            { "west coast", "chords", { "FM Electric Piano", "Reed Electric Piano" } },          { "west coast", "pad", { "String Section" } },
            { "west coast", "counter", { "Trumpet" } },                                           { "west coast", "bass", { "Electric Bass" } },
            { "hip hop", "chords", { "Grand Piano", "Reed Electric Piano" } },                    { "hip hop", "pad", { "String Section" } },
            { "hip hop", "melody", { "Vibraphone", "Flute", "Tenor Saxophone" } },                { "hip hop", "counter", { "Trumpet" } },
            { "hip hop", "bass", { "Upright Bass", "Electric Bass" } },
            { "detroit", "chords", { "Grand Piano" } }, { "detroit", "pad", { "String Section" } }, { "detroit", "counter", { "Pizzicato Strings" } },
            { "memphis", "melody", { "Glockenspiel", "Kalimba" } },
            { "dallas", "chords", { "Grand Piano" } }, { "dallas", "pad", { "String Section" } }, { "dallas", "melody", { "Marimba" } },
            { "melodic trap", "chords", { "Acoustic Guitar", "Grand Piano" } }, { "melodic trap", "pad", { "String Section" } },
            { "melodic trap", "melody", { "Flute", "Kalimba" } }, { "melodic trap", "counter", { "Harp" } },
            { "afrobeats", "chords", { "Acoustic Guitar", "Reed Electric Piano", "Marimba" } }, { "afrobeats", "pad", { "String Section" } },
            { "afrobeats", "melody", { "Kalimba", "Flute", "Tenor Saxophone" } },             { "afrobeats", "counter", { "Marimba", "Harp" } },
            { "amapiano", "chords", { "FM Electric Piano", "Reed Electric Piano" } },         { "amapiano", "pad", { "String Section" } },
            { "amapiano", "melody", { "Flute", "Vibraphone" } },                              { "amapiano", "counter", { "Kalimba" } },
            { "quiet storm", "chords", { "FM Electric Piano", "Reed Electric Piano" } },      { "quiet storm", "pad", { "String Section" } },
            { "quiet storm", "melody", { "Tenor Saxophone", "Vibraphone" } },                 { "quiet storm", "counter", { "Harp" } }, { "quiet storm", "bass", { "Electric Bass" } },
            { "laid back", "chords", { "Reed Electric Piano", "Grand Piano" } },              { "laid back", "pad", { "String Section" } },
            { "laid back", "melody", { "Vibraphone", "Flute", "Acoustic Guitar" } },          { "laid back", "counter", { "Harp" } }, { "laid back", "bass", { "Electric Bass" } },
            { "dark west coast", "chords", { "Grand Piano" } }, { "dark west coast", "pad", { "String Section" } }, { "dark west coast", "counter", { "Pizzicato Strings" } },
            { "chill rap", "chords", { "Reed Electric Piano", "Acoustic Guitar" } },          { "chill rap", "pad", { "String Section" } },
            { "chill rap", "melody", { "Flute", "Vibraphone" } },                             { "chill rap", "counter", { "Harp" } }, { "chill rap", "bass", { "Upright Bass" } },
            { "pain rap", "chords", { "Grand Piano" } }, { "pain rap", "pad", { "String Section" } },
            { "pain rap", "melody", { "Acoustic Guitar", "Flute" } }, { "pain rap", "counter", { "Pizzicato Strings" } },
            { "jazz rap", "chords", { "Reed Electric Piano", "Grand Piano" } }, { "jazz rap", "pad", { "String Section" } }, { "jazz rap", "bass", { "Upright Bass" } },
            { "jazz rap", "melody", { "Tenor Saxophone", "Trumpet", "Vibraphone" } }, { "jazz rap", "counter", { "Flute" } },
            { "neo soul", "chords", { "Reed Electric Piano", "FM Electric Piano" } }, { "neo soul", "pad", { "String Section" } },
            { "neo soul", "melody", { "Vibraphone", "Flute", "Acoustic Guitar" } }, { "neo soul", "counter", { "Harp" } }, { "neo soul", "bass", { "Electric Bass" } },
            { "90s r&b", "chords", { "FM Electric Piano", "Grand Piano" } }, { "90s r&b", "pad", { "String Section" } },
            { "90s r&b", "melody", { "Vibraphone", "Acoustic Guitar" } }, { "90s r&b", "counter", { "Harp", "Pizzicato Strings" } },
            { "soul sample", "chords", { "Reed Electric Piano", "Grand Piano" } }, { "soul sample", "pad", { "String Section" } }, { "soul sample", "bass", { "Electric Bass" } },
            { "soul sample", "melody", { "Tenor Saxophone", "Flute", "Vibraphone" } }, { "soul sample", "counter", { "Trumpet" } },
            { "reggae", "chords", { "Reed Electric Piano" } }, { "reggae", "pad", { "String Section" } }, { "reggae", "bass", { "Electric Bass" } },
            { "reggae", "melody", { "Trumpet" } }, { "reggae", "counter", { "Tenor Saxophone" } } };
        for (auto& r : rows)
            if (group == r.group && role == r.role)
                return r.names[(size_t) (juce::jmax (1, seed) - 1) % r.names.size()];
        return {};
    }

    /** The request with a reference's facts filled in where the caller left them open. note says what was used (no names: there are none). */
    inline juce::var withReference (const juce::var& a, juce::String& note)
    {
        note = {};
        auto has = [&] (const char* k) { return a.isObject() && a.hasProperty (k) && ! a[k].isVoid(); };
        if (! a.isObject()) return a;
        if (has ("reference") && (a["reference"].isBool() ? ! (bool) a["reference"] : (a["reference"].toString() == "off" || a["reference"].toString() == "none"))) return a;
        // the caller's own audio, or the caller's own writing, comes first
        const auto group = groupFor (a["style"].toString());
        // 2.70.3: drum rows the caller wrote are played inside a written song of the style (they used to throw the whole beat
        // back on the style record: another kit, other levels, the 808 an octave higher). Chords or an 808 line of the
        // caller's own still do: a song's tune is written to its chords, its 808 to its kicks.
        const bool written = group.isNotEmpty() && ! Songbook::forStyle (group).empty();
        for (auto k : { "from_reference", "reference_file", "reference_track", "sub_phrase", "chords" }) if (has (k)) return a;
        if (! written) for (auto k : { "kick_phrase", "snare_phrase", "hat_phrase", "perc_phrase", "rim_phrase", "open_phrase" }) if (has (k)) return a;
        if (group.isEmpty()) return a;
        const auto refs = forGroup (group);
        const int seed = juce::jmax (1, (int) a.getProperty ("seed", 1));
        // 2.70: a style with written loops (Songbook.h). The song is the writing - drums, bass, chords, tune; a reference
        // of the style, when the bank has one, gives the tempo, the key and how far under the drums the parts sit.
        if (const auto book = Songbook::forStyle (group); ! book.empty())
        {
            const int songPick = has ("song") ? juce::jlimit (1, (int) book.size(), (int) a["song"]) : 1 + (seed - 1) % (int) book.size();
            const auto& sg = *book[(size_t) songPick - 1];
            auto* o = new juce::DynamicObject(); juce::var out (o);
            for (auto& p : a.getDynamicObject()->getProperties()) o->setProperty (p.name, p.value);
            juce::StringArray took;
            // the references whose tempo suits this song, counted as written, doubled or halved; the seed turns through them
            std::vector<std::pair<const Ref*, double>> fit;
            for (auto* r : refs) for (double m : { 1.0, 2.0, 0.5 }) if (r->bpm * m >= sg.bpmLo - 0.5 && r->bpm * m <= sg.bpmHi + 0.5) { fit.push_back ({ r, std::round (r->bpm * m) }); break; }
            const Ref* r = nullptr; double bpm = sg.bpmLo + ((seed * 7 + 3) % juce::jmax (1, sg.bpmHi - sg.bpmLo + 1));
            // (a piece written whole turns through the tempos with every seed: four pieces at one tempo were four of a kind)
            if (! fit.empty()) { const auto& f = fit[(size_t) ((seed - 1) / (int) book.size() + (sg.manner > 0 ? seed - 1 : 0)) % fit.size()]; r = f.first; bpm = f.second; }
            else if (! refs.empty()) r = refs[(size_t) ((seed - 1) / (int) book.size()) % refs.size()];
            if (! has ("bpm")) { o->setProperty ("bpm", bpm); took.add (juce::String (bpm, 0) + " BPM"); }
            const bool fromHeard = juce::String (sg.name).startsWith ("heard ");
            // 2.70.3: a piece written whole has a home key - where its 808 line lies between D1 and E2 and its tune two octaves
            // over the hand - and goes one key up when the seed comes round again; it does not follow a reference's key
            if (! has ("key") && sg.manner > 0 && sg.keyRoot >= 0) { static const char* const kn[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
                                                                      const int k = (sg.keyRoot + ((seed - 1) / (int) book.size()) % 2) % 12; o->setProperty ("key", juce::String (kn[k])); took.add ("key note " + juce::String (kn[k])); }
            else if (! has ("key") && sg.keyRoot >= 0) { static const char* const kn[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; o->setProperty ("key", juce::String (kn[sg.keyRoot % 12])); took.add ("key note " + juce::String (kn[sg.keyRoot % 12])); }
            else if (! has ("key") && r != nullptr) { o->setProperty ("key", juce::String (r->key)); took.add ("key note " + juce::String (r->key)); }
            // the balance is the Ear's own (bass, chords, tune each in its place under the drums). A single reference's
            // balance, read off a finished mix, moved the music as much as ten decibels from one beat to the next.
            o->setProperty ("ref_group", group); o->setProperty ("song_style", group); o->setProperty ("song_pick", songPick);
            // 2.70.4: write true - the Song Writer composes a new piece for this seed instead of playing a written one
            if (has ("write") && (bool) a["write"])
                if (const auto* w = Songbook::compose (group, (juce::uint32) seed))
                {
                    static const char* const kn[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
                    if (! a.hasProperty ("key")) o->setProperty ("key", juce::String (kn[w->song.keyRoot % 12]));
                    if (! a.hasProperty ("bpm")) o->setProperty ("bpm", (double) juce::jlimit (w->song.bpmLo, w->song.bpmHi, (int) std::round (bpm)));
                    o->setProperty ("song_write", true);
                    note = "Written new by the Song Writer (" + group + ", seed " + juce::String (seed) + "): the harmony, the hand's voicings, the pickups, the tune, its answers, the 808 line and the drums were composed for this seed - it is not one of the pieces written by hand. "
                           + w->summary + "\n  write false plays a written piece instead.";
                    return out;
                }
            note = "Written from the Songbook (" + group + ", loop " + juce::String (songPick) + " of " + juce::String ((int) book.size()) + "" + juce::String (fromHeard ? ": one reference beat of the style heard part by part - its drum pattern, its chord movement, an 808 or bass on its kicks, a new tune on the rhythm of its tune)" : ": drums, bass, chords and tune written by hand in the style)")
                 + (took.isEmpty() ? juce::String() : (fromHeard ? ", at that beat's tempo and key: " : r != nullptr ? ", at the tempo and key of a reference of that style: " : ": ") + took.joinIntoString (", "))
                 + ". song chooses another loop; reference false builds from the style record alone.";
            return out;
        }
        if (refs.empty()) return a;
        const int pick = has ("reference_pick") ? juce::jlimit (1, (int) refs.size(), (int) a["reference_pick"]) - 1 : (seed - 1) % (int) refs.size();
        const Ref& r = *refs[(size_t) pick];

        auto* o = new juce::DynamicObject(); juce::var out (o);
        for (auto& p : a.getDynamicObject()->getProperties()) o->setProperty (p.name, p.value);
        juce::StringArray took;
        if (! has ("bpm")) { o->setProperty ("bpm", r.bpm); took.add (juce::String (r.bpm, 1) + " BPM"); }
        // major or minor comes with the reference's chord movement; with no movement read from it, the key note is taken
        // and the style keeps its own mode (its chord cycles are written for that mode)
        const bool movement = r.chords != nullptr && *r.chords != 0;
        if (! has ("key"))
        {
            o->setProperty ("key", juce::String (r.key));
            if (! has ("minor") && movement) o->setProperty ("minor", r.minor);
            took.add ("key of " + juce::String (r.key) + (movement && ! has ("minor") ? (r.minor ? " minor" : " major") : ""));
        }
        auto row = [&] (const char* k, const char* v, const char* what) { if (v != nullptr && *v != 0) { o->setProperty (k, juce::String (v)); took.add (what); } };
        row ("kick_phrase", r.kick, "kick"); row ("snare_phrase", r.snare, "snare"); row ("hat_phrase", r.hat, "hats"); row ("sub_phrase", r.sub, "where the 808 lands");
        // the reference's drums are the whole kit: nothing the style would add by itself on top
        for (auto k : { "perc_phrase", "rim_phrase", "open_phrase" }) o->setProperty (k, "................");
        // chords move as steps of the reference's own key, so they come only with that key
        if (! has ("key") && ! has ("minor") && movement) { o->setProperty ("chords", juce::String (r.chords)); took.add ("chord movement " + juce::String (r.chords)); }
        if (r.bassUnder >= 0 && ! has ("bass_under"))   { o->setProperty ("bass_under", (double) r.bassUnder);   took.add ("bass " + juce::String (r.bassUnder, 1) + " dB under the drums"); }
        if (r.musicUnder >= 0 && ! has ("music_under")) { o->setProperty ("music_under", (double) r.musicUnder); took.add ("music " + juce::String (r.musicUnder, 1) + " dB under"); }
        o->setProperty ("ref_group", group);
        if (const auto base = baseRecordFor (group); base.isNotEmpty()) o->setProperty ("style_base", base);
        if (r.lowMid > -90.0f && r.mid > -90.0f) { o->setProperty ("ref_low_mid", (double) r.lowMid); o->setProperty ("ref_mid", (double) r.mid); }
        note = "Built on a reference heard part by part (" + group + ", " + juce::String (pick + 1) + " of " + juce::String ((int) refs.size()) + "): " + took.joinIntoString (", ")
             + ". Instruments and tune are Squelchmoth's own. reference_pick chooses another; reference false builds from the style record alone.";
        return out;
    }
}
