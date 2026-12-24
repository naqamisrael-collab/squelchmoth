#pragma once
// Squelchmoth - building from the reference bank (2.69).
//
// When build_beat is asked for a style by word and nothing about the drums or the chords is written out, it takes
// one reference of that style from the bank (RefBank.h: what was heard, part by part, in reference beats) and
// builds on it: its tempo and key unless others were asked for, the drum rows that recur in it, where its 808 lands,
// how its chords move, and how far under the drums its bass and its music sit. Instruments and tune are written
// fresh. Plain trap and drill are left alone: they passed by ear as the style cards have them.

#include "RefBank.h"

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
                                   { "west coast", "west coast" }, { "westcoast", "west coast" }, { "bay area", "west coast" }, { "g-funk", "west coast" }, { "g funk", "west coast" }, { "hyphy", "west coast" },
                                   { "detroit", "detroit" }, { "memphis", "memphis" }, { "dallas", "dallas" },
                                   { "melodic", "melodic trap" }, { "dark trap", "dark trap" }, { "cinematic", "dark trap" },
                                   { "reggae", "reggae" }, { "dancehall", "reggae" },
                                   { "boom bap", "hip hop" }, { "boombap", "hip hop" }, { "east coast", "hip hop" }, { "hip hop", "hip hop" }, { "hip-hop", "hip hop" }, { "hiphop", "hip hop" } };
        for (auto& w : words)
            if (s.contains (w.word))
            {
                for (auto& r : table()) if (juce::String (r.group) == w.group) return w.group;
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
        for (auto k : { "from_reference", "reference_file", "reference_track", "kick_phrase", "snare_phrase", "hat_phrase", "sub_phrase", "perc_phrase", "rim_phrase", "open_phrase", "chords" })
            if (has (k)) return a;
        const auto group = groupFor (a["style"].toString());
        if (group.isEmpty()) return a;
        const auto refs = forGroup (group);
        if (refs.empty()) return a;
        const int seed = juce::jmax (1, (int) a.getProperty ("seed", 1));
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
