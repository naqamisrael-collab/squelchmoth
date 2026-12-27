// Squelchmoth 1.15 - the Beat Architect tools: `build_beat` and `style_card` (Beat Intelligence A1). Included inside the McpTools class body.

static int firstNumber (const juce::String& s)
{
    for (int i = 0; i < s.length(); ++i) if (juce::CharacterFunctions::isDigit (s[i])) return s.substring (i).getIntValue();
    return -1;
}

/** 2.54: one stretch of a built beat's drums as a Beat Maker clip - a row per drum sound, steps on a sixteenth (or a
    thirty-second) grid with each step's velocity and how far off the grid it falls, cut into patterns A to H of 1, 2, 4 or 8
    bars and chained ("A A B A") where bars repeat. The clip is kept only if it plays back exactly the notes it was given
    (same sound, same velocity, the same moment); otherwise nothing is written and the caller writes a MIDI clip. */
te::StepClip* writeDrumSteps (te::AudioTrack& t, const Architect::Clip& c, int startBar, juce::String& chainOut)
{
    return writeDrumStepsAt (t, c, session.barToTime ((double) startBar), session.barToTime ((double) (startBar + c.bars)), chainOut);
}
te::StepClip* writeDrumStepsAt (te::AudioTrack& t, const Architect::Clip& c, te::TimePosition t0, te::TimePosition t1, juce::String& chainOut)
{
    auto& ed = t.edit;
    const double clipBeat = ed.tempoSequence.toBeats (t0).inBeats(), beats = ed.tempoSequence.toBeats (t1).inBeats() - clipBeat;
    if (c.notes.empty() || c.bars <= 0 || std::abs (beats - c.bars * 4.0) > 1.0e-6) { chainOut = "not 4/4 or empty"; return nullptr; }      // 4/4 only
    std::map<int, int> rowOf; for (int i = 0; i < DrumKit::numSounds; ++i) rowOf[DrumKit::sounds[i].note] = i;
    struct Hit { int row, step, vel; double shift, gate; };
    // sixteenths, then thirty-seconds; then the same again letting a sound that is struck twice inside one step (a doubled
    // snare, a flam) have a second row of its own (2.55)
    for (int pass = 0; pass < 4; ++pass)
    {
        const double div = (pass % 2) == 0 ? 0.25 : 0.125; const bool secondRows = pass >= 2;
        std::vector<int> extraPitch;      // rows after the kit's twelve
        const int total = (int) std::lround (beats / div); std::vector<Hit> hits; std::set<std::pair<int, int>> used; bool fits = true;
        for (auto& n : c.notes)
        {
            auto r = rowOf.find (n.pitch); if (r == rowOf.end()) { chainOut = "a note (" + juce::String (n.pitch) + ") that is not one of the kit's twelve sounds"; return nullptr; }
            const int st = (int) std::lround (n.start / div); const double sh = (n.start - st * div) / div;
            int row = r->second; bool placed = st >= 0 && st < total && std::abs (sh) <= 0.5 && n.velocity >= 1 && n.velocity <= 127;
            if (placed && ! used.insert ({ row, st }).second)
            {
                placed = false;
                if (secondRows)
                {
                    for (int k = 0; k < (int) extraPitch.size() && ! placed; ++k) if (extraPitch[(size_t) k] == n.pitch && used.insert ({ DrumKit::numSounds + k, st }).second) { row = DrumKit::numSounds + k; placed = true; }
                    if (! placed && extraPitch.size() < 4) { extraPitch.push_back (n.pitch); row = DrumKit::numSounds + (int) extraPitch.size() - 1; used.insert ({ row, st }); placed = true; }
                }
            }
            if (! placed) { fits = false; chainOut = "at " + juce::String (div == 0.25 ? "1/16" : "1/32") + ", beat " + juce::String (n.start, 3) + " of sound " + juce::String (n.pitch) + " does not sit alone on a step"; break; }
            hits.push_back ({ row, st, n.velocity, sh, juce::jlimit (0.05, 64.0, n.length / div) });      // (2.58: a hit longer than two steps keeps its length - a one-beat crash was cut to half a beat)
        }
        if (! fits) continue;
        const int rowsTotal = DrumKit::numSounds + (int) extraPitch.size();
        std::sort (hits.begin(), hits.end(), [] (const Hit& x, const Hit& y) { return x.step != y.step ? x.step < y.step : x.row < y.row; });
        for (int unitBars : { 1, 2, 4, 8 })
        {
            const int per = (int) std::lround (unitBars * 4.0 / div);
            if (per > 128 || c.bars % unitBars != 0) continue;
            const int units = c.bars / unitBars;
            std::vector<juce::String> keys ((size_t) units);
            for (auto& h : hits) keys[(size_t) (h.step / per)] << h.row << ":" << (h.step % per) << ":" << h.vel << ":" << juce::String (h.shift, 12) << ":" << juce::String (h.gate, 6) << ";";
            std::vector<int> chain, firstUnit; std::vector<juce::String> distinct;
            for (int u = 0; u < units; ++u)
            {
                int idx = -1; for (int k = 0; k < (int) distinct.size(); ++k) if (distinct[(size_t) k] == keys[(size_t) u]) idx = k;
                if (idx < 0) { idx = (int) distinct.size(); distinct.push_back (keys[(size_t) u]); firstUnit.push_back (u); }
                chain.push_back (idx);
            }
            if ((int) distinct.size() > BeatLab::maxPatterns) continue;

            auto clip = dynamic_cast<te::StepClip*> (t.insertNewClip (te::TrackItem::Type::step, c.name, { t0, t1 }, nullptr));
            if (clip == nullptr) { chainOut = "the clip could not be made"; return nullptr; }
            while (clip->getChannels().size() < rowsTotal) clip->insertNewChannel (clip->getChannels().size());
            { auto chans = clip->getChannels(); for (int i = 0; i < juce::jmin (DrumKit::numSounds, chans.size()); ++i) { chans[i]->noteNumber = DrumKit::sounds[i].note; chans[i]->name = DrumKit::sounds[i].name; chans[i]->noteValue = 127; }
              for (int k = 0; k < (int) extraPitch.size() && DrumKit::numSounds + k < chans.size(); ++k)
              {
                  auto* ch = chans[DrumKit::numSounds + k]; ch->noteNumber = extraPitch[(size_t) k]; ch->noteValue = 127;
                  juce::String nm = "Sound"; for (int i = 0; i < DrumKit::numSounds; ++i) if (DrumKit::sounds[i].note == extraPitch[(size_t) k]) nm = DrumKit::sounds[i].name;
                  ch->name = nm + " (2nd hit)";
              } }      // (a row's own level at full: a step's velocity is the note's)
            BeatLab::ensurePatterns (*clip, (int) distinct.size());
            for (int k = 0; k < (int) distinct.size(); ++k)
            {
                auto pt = clip->getPattern (k);
                pt.setNumNotes (per); pt.setNoteLength (te::BeatDuration::fromBeats (div));
                for (int ch = 0; ch < clip->getChannels().size(); ++ch) pt.clearChannel (ch);
                std::vector<std::vector<double>> sh ((size_t) rowsTotal, std::vector<double> ((size_t) per, 0.0)); std::vector<int> off ((size_t) rowsTotal, 0);
                for (auto& h : hits)
                    if (h.step / per == firstUnit[(size_t) k])
                    {
                        const int i = h.step % per;
                        pt.setNote (h.row, i, true); pt.setVelocity (h.row, i, h.vel); pt.setGate (h.row, i, h.gate);
                        sh[(size_t) h.row][(size_t) i] = h.shift; if (h.shift != 0.0) off[(size_t) h.row] = 1;
                    }
                for (int row = 0; row < rowsTotal; ++row)
                {
                    auto rs = pt.state.getChild (row); if (! rs.isValid()) continue;
                    for (auto* prop : { "sqmShifts", "sqmRepeats", "sqmLen" }) rs.removeProperty (prop, nullptr);
                    if (off[(size_t) row] == 0) continue;
                    juce::StringArray vals; for (auto v : sh[(size_t) row]) vals.add (v == 0.0 ? juce::String ("0") : juce::String (v, 15));
                    rs.setProperty ("sqmShifts", vals.joinIntoString (" "), nullptr);
                }
            }
            juce::StringArray ct; for (auto i : chain) ct.add (BeatLab::patternName (i));
            BeatLab::setChain (*clip, ct.joinIntoString (" "));

            // the proof: what the clip plays against what it was given
            struct Ev { int pitch, vel; double at, len; };
            std::vector<Ev> want, got;
            for (auto& n : c.notes) want.push_back ({ n.pitch, n.velocity, n.start, n.length });
            const auto seq = clip->generateMidiSequence (te::MidiList::TimeBase::beats);
            double base = 0.0; bool baseSet = false; int lengthNote = -1;
            for (int i = 0; i < seq.getNumEvents(); ++i) { const auto& m = seq.getEventPointer (i)->message; if (m.isNoteOn()) got.push_back ({ m.getNoteNumber(), (int) m.getVelocity(), m.getTimeStamp(), seq.getEventPointer (i)->noteOffObject != nullptr ? seq.getEventPointer (i)->noteOffObject->message.getTimeStamp() - m.getTimeStamp() : -1.0 }); }
            auto order = [] (const Ev& x, const Ev& y) { return std::abs (x.at - y.at) > 1.0e-9 ? x.at < y.at : x.pitch != y.pitch ? x.pitch < y.pitch : x.vel < y.vel; };      // (two hits of one sound at one moment differ only in velocity)
            std::sort (want.begin(), want.end(), order);
            bool same = got.size() == want.size();
            if (same && ! got.empty())
            {
                // the sequence's clock may start at the clip or at the session: take whichever lines the first note up
                std::vector<Ev> g2 = got; std::sort (g2.begin(), g2.end(), order);
                base = g2.front().at - want.front().at; baseSet = std::abs (base) < 1.0e-6 || std::abs (base - clipBeat) < 1.0e-6;
                for (auto& e : got) e.at -= base;
                std::sort (got.begin(), got.end(), order);
                same = baseSet;
                for (size_t i = 0; same && i < got.size(); ++i) same = got[i].pitch == want[i].pitch && got[i].vel == want[i].vel && std::abs (got[i].at - want[i].at) < 1.0e-9;
                // 2.58: and for as long. A hit is left out of this where its length is not its own to keep: another hit of the
                // same sound overlaps it (one closes the other, in a piano-roll clip too), or it runs to the clip's end.
                for (size_t i = 0; same && i < got.size(); ++i)
                {
                    const double wl = juce::jlimit (0.05 * div, 64.0 * div, want[i].len), end = want[i].at + wl;
                    bool own = end < beats - 0.001;
                    for (size_t k = 0; own && k < want.size(); ++k)      // (no other hit of this sound overlaps it, before or after)
                        own = k == i || want[k].pitch != want[i].pitch || want[k].at >= end + 1.0e-9 || want[k].at + juce::jlimit (0.05 * div, 64.0 * div, want[k].len) <= want[i].at - 1.0e-9;
                    if (own && std::abs (got[i].len - wl) > 1.0e-6) { same = false; lengthNote = (int) i; }
                }
            }
            if (! same)
            {
                chainOut = "the steps did not play back what was written (" + juce::String ((int) got.size()) + " notes for " + juce::String ((int) want.size()) + (got.empty() || want.empty() ? juce::String() : ", first at " + juce::String (got.front().at, 6) + " for " + juce::String (want.front().at, 6) + ", clock offset " + juce::String (base, 6) + ", clip at beat " + juce::String (clipBeat, 3)) + ")";
                for (size_t i = 0; i < juce::jmin (got.size(), want.size()); ++i) if (got[i].pitch != want[i].pitch || got[i].vel != want[i].vel || std::abs (got[i].at - want[i].at) >= 1.0e-9) { chainOut << "; note " << (int) i << ": " << got[i].pitch << "/" << got[i].vel << " at " << juce::String (got[i].at, 9) << " for " << want[i].pitch << "/" << want[i].vel << " at " << juce::String (want[i].at, 9); break; }
                if (lengthNote >= 0) chainOut << "; note " << lengthNote << " (" << want[(size_t) lengthNote].pitch << " at " << juce::String (want[(size_t) lengthNote].at, 4) << ") lasts " << juce::String (got[(size_t) lengthNote].len, 6) << " for " << juce::String (want[(size_t) lengthNote].len, 6);
                clip->removeFromParent(); return nullptr;
            }
            chainOut = ct.joinIntoString (" ") + " (" + juce::String (unitBars) + (unitBars == 1 ? " bar" : " bars") + " each, " + (div == 0.25 ? "1/16" : "1/32") + (extraPitch.empty() ? "" : ", a second row for a doubled hit") + ")";
            return clip;
        }
        if (chainOut.isEmpty()) chainOut = "more than eight different patterns at any length";
    }
    return nullptr;
}

/** 2.56: the tools that work on a MIDI clip's notes, on a Beat Maker clip. The clip's steps are laid out as the notes they
    play, the tool does its work on those, and the result is written back as steps (the same proof as when a beat is built:
    the steps must play exactly the notes). If the changed notes no longer fit a step grid the section becomes a piano-roll
    clip and the answer says so. A pattern the clip belongs to follows either way. */
/** 2.58: a drum hit whose moment falls exactly half way between two samples is rounded up by one kind of clip and down by
    the other, so the same beat built as steps and as notes came out one sample apart on those hits (afrobeats at 100 BPM:
    every swung sixteenth). Such a hit is written a quarter of a sample later, where both kinds agree. */
void offTheSampleEdge (Architect::Plan& plan, int off, double bpm, bool fromBarOne, int repeats = 1)
{
    // 2.59: at the session's rate and at the other common ones (a session can be bounced or reopened at another), and at
    // every place a loop's repeats put the hit.
    std::vector<double> rates { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 };
    if (const double sr = (double) session.edit->state.getProperty ("sqmSampleRate", 0.0); sr > 0.0) rates.push_back (sr);
    const double secPerBeat = 60.0 / juce::jmax (1.0, bpm), nudge = 0.13 / (secPerBeat * 192000.0);
    auto onEdge = [&] (double beat) { for (auto sr : rates) { const double smp = beat * secPerBeat * sr, f = smp - std::floor (smp); if (std::abs (f - 0.5) < 0.01) return true; } return false; };
    for (auto& tr : plan.tracks)
        if (tr.role == "drums")
            for (auto& c : tr.clips)
                for (auto& n : c.notes)
                {
                    const double base = ((fromBarOne ? 1 : c.startBar) - 1 + off) * 4.0;
                    for (int tries = 0; tries < 12; ++tries)
                    {
                        bool edge = false;
                        for (int r = 0; r < repeats && ! edge; ++r) edge = onEdge (base + r * c.bars * 4.0 + n.start);
                        if (! edge) break;
                        n.start += nudge;
                    }
                }
}
std::function<ToolResult (const juce::var&)> drumStepsAsNotes (std::function<ToolResult (const juce::var&)> fn)
{
    return [this, fn] (const juce::var& a) -> ToolResult
    {
        juce::String err; auto* t = trackArg (a, err); if (t == nullptr) return fn (a);
        te::StepClip* sc = nullptr;
        if (has (a, "clip")) sc = dynamic_cast<te::StepClip*> (clipArg (*t, a, err));
        else
        {
            bool anyMidi = false; int n = 0; te::StepClip* only = nullptr;
            for (auto c : t->getClips()) { anyMidi = anyMidi || dynamic_cast<te::MidiClip*> (c) != nullptr; if (auto st = dynamic_cast<te::StepClip*> (c)) { ++n; only = st; } }
            if (! anyMidi && n == 1) sc = only;
        }
        if (sc == nullptr || sc->getChannels().size() < 2) return fn (a);
        auto& ed = t->edit; const auto pos = sc->getPosition();
        const double b0 = ed.tempoSequence.toBeats (pos.getStart()).inBeats(), b1 = ed.tempoSequence.toBeats (pos.getEnd()).inBeats();
        auto* mc = dynamic_cast<te::MidiClip*> (t->insertNewClip (te::TrackItem::Type::midi, sc->getName(), pos.time, nullptr));
        if (mc == nullptr) return fn (a);
        // 2.57: a muted row plays nothing, so its steps would be missing from the notes and lost when they are written back.
        // The rows' mute, solo and share of the swing are set aside, every row is read, and they are put back by name after.
        struct RowSetting { juce::String name; bool mute, solo; juce::var swingMix; }; std::vector<RowSetting> rowSettings;
        for (auto* ch : sc->getChannels())
        {
            rowSettings.push_back ({ ch->name.get(), (bool) ch->state.getProperty ("sqmMute", false), (bool) ch->state.getProperty ("sqmSolo", false), ch->state.getProperty ("sqmSwingMix") });
            ch->state.removeProperty ("sqmMute", nullptr); ch->state.removeProperty ("sqmSolo", nullptr);
        }
        {
            const auto seq = sc->generateMidiSequence (te::MidiList::TimeBase::beats); double base = 0.0; bool first = true;
            for (int i = 0; i < seq.getNumEvents(); ++i)
            {
                auto* ev = seq.getEventPointer (i); const auto& m = ev->message; if (! m.isNoteOn()) continue;
                if (first) { first = false; base = m.getTimeStamp() >= b0 - 0.5 && b0 > 0.5 ? b0 : 0.0; }
                const double len = ev->noteOffObject != nullptr ? ev->noteOffObject->message.getTimeStamp() - m.getTimeStamp() : 0.25;
                mc->getSequence().addNote (m.getNoteNumber(), te::BeatPosition::fromBeats (m.getTimeStamp() - base), te::BeatDuration::fromBeats (juce::jmax (0.01, len)), (int) m.getVelocity(), 0, nullptr);
            }
        }
        const juce::String tempName = "steps as notes " + mc->itemID.toString();      // (a clip is picked by number or name; an id is all digits and would be read as a number)
        mc->setName (tempName);
        auto b = a.clone(); if (auto* o = b.getDynamicObject()) o->setProperty ("clip", tempName);
        auto r = fn (b);
        auto restoreRows = [&rowSettings] (te::StepClip& target)
        {
            for (auto* ch : target.getChannels())
                for (auto& rs : rowSettings)
                    if (rs.name == ch->name.get())
                    {
                        if (rs.mute) ch->state.setProperty ("sqmMute", true, nullptr);
                        if (rs.solo) ch->state.setProperty ("sqmSolo", true, nullptr);
                        if (! rs.swingMix.isVoid()) ch->state.setProperty ("sqmSwingMix", rs.swingMix, nullptr);
                    }
        };
        if (r.isError) { restoreRows (*sc); mc->removeFromParent(); return r; }      // nothing was changed: the steps stay as they were
        Architect::Clip nc; nc.name = sc->getName(); nc.startBar = 1; nc.bars = (int) std::lround ((b1 - b0) / 4.0);
        for (auto n : mc->getSequence().getNotes()) nc.notes.push_back ({ n->getNoteNumber(), n->getStartBeat().inBeats(), n->getLengthBeats().inBeats(), n->getVelocity() });
        Architect::mergeDrumTies (nc.notes);
        const auto id = Rack::clipPatternId (*sc); const auto nm = sc->getName(); const auto col = sc->getColour();
        juce::String chain; te::Clip* kept = writeDrumStepsAt (*t, nc, pos.getStart(), pos.getEnd(), chain);
        if (auto* fresh = dynamic_cast<te::StepClip*> (kept)) restoreRows (*fresh);
        if (kept != nullptr) { mc->removeFromParent(); r.text << " (A Beat Maker clip: the change was made to the notes its steps play and written back as steps, chain " << chain << ".)"; }
        else { kept = mc; r.text << " (After the change this section's drums no longer fit a step grid - " << chain << " - so it is a piano-roll clip now.)"; }
        const int place = sc->state.getParent().indexOf (sc->state);      // the clip keeps its place in the track's list, so "clip 2" is still clip 2
        sc->removeFromParent();
        if (auto parent = kept->state.getParent(); parent.isValid() && place >= 0) parent.moveChild (parent.indexOf (kept->state), juce::jmin (place, parent.getNumChildren() - 1), nullptr);
        kept->setName (nm); kept->setColour (col); if (id.isNotEmpty()) kept->state.setProperty ("sqmPatternId", id, nullptr);
        Rack::clipEdited (*kept);
        if (ui.refresh) ui.refresh();
        return r;
    };
}

/** Inserts the first effect that has a factory preset with one of these names (and that this edition can create) at the
    end of a plug-in list, with that preset loaded. Returns "Plug-in 'Preset'" or nothing. */
juce::String addRolePreset (te::PluginList& list, te::Track* row, const juce::StringArray& wanted)
{
    for (auto& w : wanted)
        for (auto& e : Signature::entries())
        {
            if (juce::String (e.category) == "Instruments") continue;
            for (auto& pr : e.presets)
            {
                if (! juce::String (pr.name).equalsIgnoreCase (w)) continue;
                juce::String why; auto np = session.createPluginByName (e.name, why);
                if (np == nullptr) break;                                   // locked in this edition: try the next plug-in
                list.insertPlugin (np, row != nullptr ? Session::insertEndIndex (list, row) : -1, nullptr);
                Signature::applyPreset (*np, pr);
                return juce::String (e.name) + " '" + pr.name + "'";
            }
        }
    return {};
}


//============================================================================== 2.68: the Ear (SqEar.h)
/** One track rendered alone over a range (or the whole mix when only is null), for the Ear. */
bool earRender (te::TimeRange range, te::Track* only, juce::AudioBuffer<float>& into, double& fs)
{
    if (session.edit == nullptr) return false;
    session.edit->getTransport().stop (false, false);
    BounceExport::Options o; o.format = "wav"; o.bitDepth = 32; o.dither = false; o.range = range; o.masterInserts = only == nullptr;
    auto dest = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Squelchmoth ear " + juce::String (juce::Random::getSystemRandom().nextInt (1000000)) + ".wav");
    auto p = BounceExport::params (session, o, dest);
    juce::Array<te::Track*> render;
    if (only != nullptr) render.add (only); else for (auto t : te::getAllTracks (*session.edit)) render.add (t);
    p.tracksToDo = te::toBitSet (render);
    auto f = SqRender::renderToFile ("Listening", p);
    bool ok = false;
    if (f.existsAsFile())
    {
        juce::WavAudioFormat wav;
        if (auto in = f.createInputStream())
            if (auto rd = std::unique_ptr<juce::AudioFormatReader> (wav.createReaderFor (in.release(), true)))
            {
                into.setSize ((int) rd->numChannels, (int) rd->lengthInSamples);
                rd->read (&into, 0, (int) rd->lengthInSamples, 0, true, true);
                fs = rd->sampleRate; ok = into.getNumSamples() > 0;
            }
        f.deleteFile();
    }
    return ok;
}

struct EarPass { std::vector<SqEar::Heard> parts; juce::Array<te::AudioTrack*> tracks; SqEar::Heard mix; bool haveMix = false; SqEar::Verdict verdict; juce::StringArray moved; };

/** 2.70 How far under the drums the music as a whole sits in the reference beats of a style (the sound bench: the drum
    stem over the music stem of 29 beats, 10 to 23 dB by style, 13 over all), in the Ear's own measure. */
inline double songMusicUnder (const juce::String& style)
{
    // 2.70.3 pain rap: 12 left the music 3.5 dB short through the middle against the owner's eight reference beats, heard part
    // by part the same way. With the answer in its own place under the tune, 9.3 puts the music's share of 300 Hz to 5 kHz
    // at theirs (-5.2 dB) and the drums 10 to 11 dB over the music, as in theirs (11.1) and in the beat that passed (10.5)
    static const struct { const char* style; double under; } t[] = { { "pain rap", 9.3 }, { "bay area", 11.5 }, { "laid back", 15.0 }, { "dallas", 8.5 }, { "neo soul", 8.5 },
                                                                     { "g-funk", 9.5 }, { "chill rap", 15.0 }, { "soul sample", 9.5 } };
    for (auto& e : t) if (style.equalsIgnoreCase (e.style)) return e.under;
    return 11.0;
}

/** 2.70.3 How far under the drums the 808 or the bass of a written beat sits. Pain rap carries its 808 a decibel OVER the
    drums (the owner's references, heard part by part; the beat written to them that passed his ear was mixed there). */
inline double songBassUnder (const juce::String& style) { return style.equalsIgnoreCase ("pain rap") ? -1.0 : 2.0; }

/** 2.70 How dark the music of the reference beats is: the share of the music stem above 2 kHz, in dB against the whole of
    it (the sound bench, 72 beats: -12 to -29 by style; ours stood at -6 to -9, bells and bright keys). */
inline double songMusicHi (const juce::String& style)
{
    static const struct { const char* style; double hi; } t[] = { { "pain rap", -16.2 }, { "bay area", -13.0 }, { "laid back", -15.1 }, { "dallas", -18.0 }, { "neo soul", -24.0 },
                                                                  { "g-funk", -18.3 }, { "chill rap", -22.6 }, { "soul sample", -16.7 }, { "90s r&b", -15.4 }, { "dark west coast", -12.3 },
                                                                  { "jazz rap", -23.4 }, { "melodic trap", -17.7 }, { "quiet storm", -16.6 } };   // medians of 3 to 6 beats a style (72 in all)
    for (auto& e : t) if (style.equalsIgnoreCase (e.style)) return e.hi;
    return -16.0;
}

/** Listens to a range: every named part alone, then the whole. With apply, moves the faders the verdict asks for
    (never the drums: everything is placed against them) and listens to the whole again. */
EarPass earListen (te::TimeRange range, const std::vector<std::pair<te::AudioTrack*, juce::String>>& who, const juce::String& style, bool apply, const juce::StringArray& leave = {}, double bassUnder = -1000.0, double musicUnder = -1000.0, bool remembered = false)
{
    EarPass e;
    for (auto& w : who)
    {
        if (w.first == nullptr) continue;
        juce::AudioBuffer<float> b; double fs = 44100.0;
        SqEar::Heard h;
        if (earRender (range, w.first, b, fs)) h = SqEar::hear (b, fs);
        h.name = w.first->getName(); h.role = w.second;
        if (w.first->getVolumePlugin() != nullptr) h.faderDb = Session::faderDb (*w.first);
        e.parts.push_back (h); e.tracks.add (w.first);
    }
    auto wholeMix = [&] { juce::AudioBuffer<float> b; double fs = 44100.0; e.haveMix = earRender (range, nullptr, b, fs); if (e.haveMix) { e.mix = SqEar::hear (b, fs); e.mix.name = "Mix"; } };
    wholeMix();
    e.verdict = SqEar::judge (e.parts, e.haveMix ? &e.mix : nullptr, style);
    if (apply)
    {
        for (auto& f : e.verdict.findings)
        {
            if (f.part < 0 || std::abs (f.moveDb) < 0.5 || leave.contains (e.parts[(size_t) f.part].role)) continue;
            auto* t = e.tracks[f.part]; auto vp = t->getVolumePlugin(); if (vp == nullptr) continue;
            const double was = Session::faderDb (*t), want = juce::jlimit (-36.0, 6.0, was + f.moveDb);
            if (std::abs (want - was) < 0.5) continue;
            Session::setFaderDb (*t, want);
            e.parts[(size_t) f.part].loud += want - was; e.parts[(size_t) f.part].faderDb = want;      // a fader is a straight gain: no need to render the part again
            { const double g = std::pow (10.0, (want - was) / 10.0); for (auto& pw : e.parts[(size_t) f.part].spec.power) pw *= g; e.parts[(size_t) f.part].peakDb += want - was; }
            e.moved.add (t->getName() + " " + juce::String (was, 1) + " -> " + juce::String (want, 1) + " dB");
        }
        // levels heard in a reference outrank the general places: the bass against the drums, and all the music
        // together against the drums (the parts keep the balance among themselves that the pass above gave them)
        int drums = -1; for (int i = 0; i < (int) e.parts.size(); ++i) if (e.parts[(size_t) i].role == "drums" && ! e.parts[(size_t) i].silent()) drums = i;
        if (drums >= 0 && (bassUnder > -999.0 || musicUnder > -999.0))
        {
            const double ref = e.parts[(size_t) drums].loud;
            auto isBass = [] (const juce::String& r) { return r == "bass" || r == "sub" || r == "808"; };
            double sum = 0.0; for (auto& p : e.parts) if (! p.silent() && p.role != "drums" && ! isBass (p.role)) sum += std::pow (10.0, p.loud / 10.0) * juce::jlimit (0.05, 1.0, p.on);
            const double musicNow = sum > 0.0 ? 10.0 * std::log10 (sum) : -200.0;
            for (int i = 0; i < (int) e.parts.size(); ++i)
            {
                auto& p = e.parts[(size_t) i]; if (p.silent() || i == drums || p.role == "drums") continue;
                double move = 0.0;
                if (isBass (p.role)) { if (bassUnder > -999.0) move = (ref - bassUnder) - p.loud; }
                else if (musicUnder > -999.0 && musicNow > -150.0) move = (ref - musicUnder) - musicNow;
                // levels remembered from the build belong to its fullest section: a verse with one part playing is not
                // pulled up to them
                if (remembered && move > 0.0 && ! isBass (p.role)) { int sounding = 0; for (auto& q : e.parts) if (! q.silent() && q.role != "drums" && ! isBass (q.role) && q.on >= 0.5) ++sounding; if (sounding < 2) move = 0.0; }
                if (std::abs (move) < 0.5) continue;
                auto vp = e.tracks[i]->getVolumePlugin(); if (vp == nullptr) continue;
                const double was = Session::faderDb (*e.tracks[i]), want = juce::jlimit (-40.0, 6.0, was + move);
                Session::setFaderDb (*e.tracks[i], want); p.loud += want - was; p.faderDb = want;
                { const double g = std::pow (10.0, (want - was) / 10.0); for (auto& pw : p.spec.power) pw *= g; }
                e.moved.add (e.tracks[i]->getName() + " " + juce::String (was, 1) + " -> " + juce::String (want, 1) + " dB (as in the reference)");
            }
        }
        if (! e.moved.isEmpty()) { wholeMix(); e.verdict = SqEar::judge (e.parts, e.haveMix ? &e.mix : nullptr, style); }
    }
    // A beat built on a reference is judged against that reference's levels, not the general places: the part-by-part
    // level findings are dropped, and what is said instead is how far the bass and the music (as a group) now sit from
    // where the reference has them.
    if (bassUnder > -999.0 || musicUnder > -999.0)
    {
        e.verdict.findings.erase (std::remove_if (e.verdict.findings.begin(), e.verdict.findings.end(), [] (const SqEar::Finding& f) { return f.part >= 0; }), e.verdict.findings.end());
        int drums = -1; for (int i = 0; i < (int) e.parts.size(); ++i) if (e.parts[(size_t) i].role == "drums" && ! e.parts[(size_t) i].silent()) drums = i;
        if (drums >= 0)
        {
            const double ref = e.parts[(size_t) drums].loud;
            auto isBass = [] (const juce::String& r) { return r == "bass" || r == "sub" || r == "808"; };
            double sum = 0.0, bass = -200.0; int sounding = 0;
            for (auto& p : e.parts) { if (p.silent() || p.role == "drums") continue; if (isBass (p.role)) bass = juce::jmax (bass, p.loud); else { sum += std::pow (10.0, p.loud / 10.0) * juce::jlimit (0.05, 1.0, p.on); if (p.on >= 0.5) ++sounding; } }
            auto say = [&] (const juce::String& what, double under, double want)
            {
                const double off = under - want;      // + = quieter than the reference has it
                if (std::abs (off) < 2.0) return;
                if (remembered && off > 0.0 && what.startsWith ("The music") && sounding < 2) return;      // a thin section is meant to be quieter
                e.verdict.findings.insert (e.verdict.findings.begin(), { what + (off < 0 ? " too loud: " : " too quiet: ") + juce::String (under, 1) + " dB under the drums, where the reference this beat is built on has "
                                                                         + juce::String (want, 1) + " (listen with apply true puts it back)", -1, 0.0 });
            };
            if (musicUnder > -999.0 && sum > 0.0) say ("The music as a whole is", ref - 10.0 * std::log10 (sum), musicUnder);
            if (bassUnder > -999.0 && bass > -150.0) say ("The bass is", ref - bass, bassUnder);
        }
    }
    return e;
}

/** 2.69: after the parts are placed, the whole mix is held against the reference's own middle (200 Hz to 3.15 kHz, as a
    share of the whole). Part levels read through a separation carry its mistakes; the whole mix does not. The music as a
    group is moved, within limits around the level the reference's parts gave, until the middle sits where the
    reference's does. Returns the level the music ended at (dB under the drums), or -1000 if nothing could be measured. */
double earToneStep (EarPass& e, te::TimeRange range, double refLowMid, double refMid, double musicUnderRef, juce::StringArray& moved)
{
    auto isBass = [] (const juce::String& r) { return r == "bass" || r == "sub" || r == "808"; };
    int drums = -1; for (int i = 0; i < (int) e.parts.size(); ++i) if (e.parts[(size_t) i].role == "drums" && ! e.parts[(size_t) i].silent()) drums = i;
    auto musicUnderNow = [&] () -> double
    {
        if (drums < 0) return -1000.0;
        double sum = 0.0; for (auto& p : e.parts) if (! p.silent() && p.role != "drums" && ! isBass (p.role)) sum += std::pow (10.0, p.loud / 10.0) * juce::jlimit (0.05, 1.0, p.on);
        return sum > 0.0 ? e.parts[(size_t) drums].loud - 10.0 * std::log10 (sum) : -1000.0;
    };
    double under = musicUnderNow();
    if (under < -999.0 || ! e.haveMix) return under;
    auto middle = [] (double lowMid, double mid) { return 10.0 * std::log10 (std::pow (10.0, lowMid / 10.0) + std::pow (10.0, mid / 10.0)); };
    const double want = middle (refLowMid, refMid);
    // never louder than 3 dB under the drums (the loudest any reference has its music), and within 6 dB above / 2 dB
    // below the level the reference's own parts gave
    const double loudest = musicUnderRef > -999.0 ? juce::jmax (3.0, musicUnderRef - 6.0) : 3.0, quietest = musicUnderRef > -999.0 ? musicUnderRef + 2.0 : 16.0;
    double total = 0.0;
    for (int pass = 0; pass < 2; ++pass)
    {
        const double have = middle (e.mix.region (1), e.mix.region (2));
        const double d = want - have;                      // + = the middle is too thin: the music comes up
        if (std::abs (d) < 1.5) break;
        const double target = juce::jlimit (loudest, juce::jmax (loudest, quietest), under - d);
        const double move = under - target;
        if (std::abs (move) < 0.5) break;
        for (int i = 0; i < (int) e.parts.size(); ++i)
        {
            auto& p = e.parts[(size_t) i]; if (p.silent() || p.role == "drums" || isBass (p.role)) continue;
            auto vp = e.tracks[i]->getVolumePlugin(); if (vp == nullptr) continue;
            const double was = vp->getVolumeDb(), now = juce::jlimit (-40.0, 6.0, was + move);
            vp->setVolumeDb ((float) now); p.loud += now - was; p.faderDb = now; p.peakDb += now - was;
            { const double g = std::pow (10.0, (now - was) / 10.0); for (auto& pw : p.spec.power) pw *= g; }
        }
        total += move; under = musicUnderNow();
        juce::AudioBuffer<float> b; double fs = 44100.0;
        if (! earRender (range, nullptr, b, fs)) break;
        e.mix = SqEar::hear (b, fs); e.mix.name = "Mix";
    }
    if (std::abs (total) >= 0.5)
        moved.add ("music " + juce::String (total > 0 ? "+" : "") + juce::String (total, 1) + " dB as a group, so the middle of the mix sits where the reference's does (" + juce::String (middle (e.mix.region (1), e.mix.region (2)), 1)
                   + " dB of the whole; the reference " + juce::String (want, 1) + ")");
    return under;
}

void registerArchitectTools()
{
    add ("listen",
         "The Ear: Squelchmoth listens to the session for itself and says what it hears. It renders each track alone and the whole mix over a range (default: the first Hook marker, else bars 1 to 9), "
         "measures each the way a listener takes it in - loudness as the ear weights it (K-weighted, gated), how much of the time it sounds, where its energy sits - and compares that with the beats that passed the owner's ear. "
         "It reports, in words: parts that are too loud or too quiet against the drums (and by how many dB), a muddy, boxy, harsh or dull mix (and which part causes it), parts sitting on top of each other, too many parts sounding at once, no headroom.\n"
         " apply true moves the faders it found wrong (never the drums) and listens again. style (trap, drill, r&b ...) picks the balance to judge against. tracks limits which are judged; roles gives a role to a track by name when its name does not say (drums, bass, chords, pad, melody, other).\n"
         "USE IT: after build_beat (which already runs it), after you change sounds, notes or levels by hand, and before you tell the user a beat is done. Fix what it reports and listen again until it reports nothing. "
         "It does not judge whether a tune or a rhythm is good - only whether what is there can be heard properly.",
         R"json({"type":"object","properties":{"start_bar":{"type":"number"},"end_bar":{"type":"number"},"style":{"type":"string"},"apply":{"type":"boolean"},
            "tracks":{"type":"array","items":{"type":["string","integer"]}},"roles":{"type":"object","description":"{track name: role}"},"bass_under":{"type":"number","description":"With apply: put the bass this many dB under the drums, as heard in a reference."},"music_under":{"type":"number","description":"With apply: put all the music together this many dB under the drums, as heard in a reference."}}})json",
         [this] (const juce::var& a)
         {
             if (session.edit == nullptr) return ToolResult::error ("No session open");
             double b0 = 1.0, b1 = 9.0;
             for (auto* m : session.edit->getMarkerManager().getMarkers()) if (m->getName().startsWithIgnoreCase ("Hook")) { b0 = std::floor (session.timeToBar (m->getPosition().getStart()) + 0.5); b1 = b0 + 8.0; break; }
             if (has (a, "start_bar")) { b0 = num (a, "start_bar", 1.0); b1 = b0 + 8.0; }
             if (has (a, "end_bar")) b1 = num (a, "end_bar", b1);
             if (b1 <= b0) return ToolResult::error ("Empty range");
             const te::TimeRange range { session.barToTime (b0), session.barToTime (b1) };
             std::vector<std::pair<te::AudioTrack*, juce::String>> who;
             juce::StringArray only;
             if (auto* arr = a["tracks"].getArray()) for (auto& v : *arr) if (auto* t = dynamic_cast<te::AudioTrack*> (session.findTrack (v))) only.add (t->getName());
             for (auto* t : te::getAudioTracks (*session.edit))
             {
                 if (! only.isEmpty() && ! only.contains (t->getName())) continue;
                 if (t->isMuted (false) || t->getClips().isEmpty()) continue;
                 juce::String role = SqEar::roleFromName (t->getName());
                 if (auto* ro = a["roles"].getDynamicObject()) if (ro->hasProperty (t->getName())) role = ro->getProperty (t->getName()).toString().toLowerCase();
                 who.push_back ({ t, role });
             }
             if (who.empty()) return ToolResult::error ("Nothing to listen to: no track with clips in bars " + juce::String (b0, 0) + " to " + juce::String (b1, 0));
             // a beat built on a reference remembers that reference's levels (build_beat writes them into the session)
             const auto& est = session.edit->state;
             const double bu = has (a, "bass_under") ? num (a, "bass_under", 5.5) : (double) est.getProperty ("sqmRefBassUnder", -1000.0);
             const double mu = has (a, "music_under") ? num (a, "music_under", 9.0) : (double) est.getProperty ("sqmRefMusicUnder", -1000.0);
             const bool fromMemory = ! has (a, "bass_under") && ! has (a, "music_under") && (bu > -999.0 || mu > -999.0);
             const auto ear = earListen (range, who, str (a, "style"), flag (a, "apply", false), {}, bu, mu, fromMemory);
             if (ui.refresh) ui.refresh();
             return ToolResult::ok ("Bars " + juce::String (b0, 0) + " to " + juce::String (b1, 0) + ".\n" + SqEar::report (ear.verdict, ear.moved));
         });

    add ("style_card",
         "The Beat Architect's style cards: what a style is made of (tempo range, half-time, swing, kit, kick and snare rows, hat rate and rolls, 808 behaviour, key and chord extensions, "
         "chord rhythm, sounds, song form, master loudness). action list (names) or get (style = a name or words like 'dark drill', 'smooth r&b').",
         R"json({"type":"object","properties":{"action":{"type":"string","enum":["list","get"]},"style":{"type":"string"}}})json",
         [this] (const juce::var& a) -> ToolResult
         {
             if (str (a, "action", has (a, "style") ? "get" : "list") == "list")
             {
                 juce::StringArray n; for (auto& c : Architect::cards()) n.add (juce::String (c.name) + " (" + juce::String (c.bpmLo) + "-" + juce::String (c.bpmHi) + " BPM)");
                 return ToolResult::ok ("Style cards: " + n.joinIntoString (", "));
             }
             return ToolResult::ok (juce::JSON::toString (Architect::cardJson (Architect::cardFor (str (a, "style")))));
         });

    add ("make_loop",
         "The loop library: writes a new, original loop as editable MIDI - thousands of them, because every style x part x seed is a different loop. "
         "part: drums | 808 (or bass) | chords | pad | melody | counter | all. style: a style card (style_card list) or words. bars 1-16 (default 4), repeats (default 1), "
         "key ('F#', 'A minor'; default the session key), seed (another number = another loop), start_bar (default 1), track (write onto this existing track; default: a new track with the part's sound). "
         "The loop is built to cycle cleanly (no fill at the end). Parts made with the same style, key and seed fit together. "
         "On its own tracks the loop is a Channel Rack pattern: one clip per part, placed `repeats` times as linked clips, drums as Beat Maker step rows where they fit, and the rack opens "
         "(rack false = one plain clip; steps false = drums as notes; show false = no window).",
         R"json({"type":"object","properties":{"part":{"type":"string"},"style":{"type":"string"},"bars":{"type":"integer"},"repeats":{"type":"integer"},"key":{"type":"string"},"minor":{"type":"boolean"},
            "seed":{"type":"integer"},"start_bar":{"type":"integer"},"track":{"type":["string","integer"]},"rack":{"type":"boolean"},"show":{"type":"boolean"},"steps":{"type":"boolean"}}})json",
         [this] (const juce::var& a) -> ToolResult
         {
             if (session.edit == nullptr) return ToolResult::error ("No session open");
             Architect::Request rq; rq.style = str (a, "style", "trap"); rq.seed = (juce::uint32) juce::jmax (1, (int) num (a, "seed", 1)); rq.loopBars = juce::jlimit (1, 16, (int) num (a, "bars", 4));
             if (has (a, "minor")) rq.minor = flag (a, "minor") ? 1 : 0;
             if (has (a, "key"))
             {
                 auto k = str (a, "key").trim(); const bool m = k.containsIgnoreCase ("min") || (k.endsWithIgnoreCase ("m") && k.length() <= 3);
                 k = k.upToFirstOccurrenceOf (" ", false, false); if (k.endsWithIgnoreCase ("m") && k.length() > 1) k = k.dropLastCharacters (1);
                 static const char* flats[12] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" }; static const char* sharps[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
                 for (int i = 0; i < 12; ++i) if (k.equalsIgnoreCase (flats[i]) || k.equalsIgnoreCase (sharps[i])) rq.keyRoot = i;
                 if (rq.keyRoot < 0) return ToolResult::error ("key: a note name like A, F# or Bb");
                 if (m && ! has (a, "minor")) rq.minor = 1;
             }
             else if (session.edit->state.hasProperty ("sqmKeyRoot"))
             {
                 rq.keyRoot = (int) session.edit->state.getProperty ("sqmKeyRoot");
                 if (! has (a, "minor")) rq.minor = (int) session.edit->state.getProperty ("sqmKeyScale", 2) == 2 ? 1 : 0;
             }
             auto plan = Architect::generate (rq);
             auto want = str (a, "part", "drums").toLowerCase().trim();
             if (want == "bass" || want == "sub") want = "808";
             if (want == "keys") want = "chords"; if (want == "lead") want = "melody";
             const int off = juce::jmax (1, (int) num (a, "start_bar", 1)) - 1, reps = juce::jlimit (1, 64, (int) num (a, "repeats", 1));
             offTheSampleEdge (plan, off, session.edit->tempoSequence.getTempos()[0]->getBpm(), true, reps);
             juce::StringArray made, have;
             // 2.55: a loop made on its own tracks is a Channel Rack pattern - one clip a bar-length long per part, placed
             // `repeats` times as linked clips (drums as Beat Maker steps where they fit). A loop written onto an existing
             // track (track given) or rack false is one plain clip as before.
             const bool asPattern = flag (a, "rack", true) && ! (has (a, "track") && want != "all");
             std::vector<std::pair<te::AudioTrack*, te::Clip*>> loopClips; juce::String drumChain;
             for (auto& tr : plan.tracks)
             {
                 const juce::String role = tr.role == "bass" ? juce::String ("808") : tr.role;
                 have.add (role);
                 if (want != "all" && want != role) continue;
                 int index = -1;
                 if (has (a, "track") && want != "all") { juce::String err; auto t = trackArg (a, err); if (t == nullptr) return ToolResult::error (err); index = session.indexOf (t); }
                 else if (tr.role == "drums")
                 {
                     juce::var t (new juce::DynamicObject()); set (t, "name", juce::String (plan.style) + " drums"); set (t, "bars", 1); set (t, "kit", plan.kit);
                     index = firstNumber (call ("add_drum_track", t).text.fromFirstOccurrenceOf ("track", false, false));
                     if (index > 0) { juce::var d (new juce::DynamicObject()); set (d, "track", index); set (d, "clip", 1); call ("delete_clip", d); }
                 }
                 else
                 {
                     juce::var t (new juce::DynamicObject()); set (t, "kind", "instrument"); set (t, "name", juce::String (plan.style) + " " + tr.name.toLowerCase()); set (t, "instrument", tr.instrument);
                     index = firstNumber (call ("add_track", t).text);
                     if (index > 0 && tr.preset.isNotEmpty()) { juce::var pr (new juce::DynamicObject()); set (pr, "action", "preset"); set (pr, "track", index); set (pr, "name", tr.preset); call ("instrument", pr); }
                     if (index > 0) { juce::var u (new juce::DynamicObject()); set (u, "track", index); set (u, "volume_db", tr.volumeDb); call ("update_track", u); }
                 }
                 if (index <= 0 || tr.clips.empty()) continue;
                 const auto& c = tr.clips.front();
                 if (asPattern)
                 {
                     juce::var ta (new juce::DynamicObject()); set (ta, "track", index); juce::String e5; auto* lt = trackArg (ta, e5);
                     if (lt == nullptr) continue;
                     te::Clip* made1 = nullptr; juce::String chainText;
                     Architect::Clip one = c; one.name = juce::String (plan.style) + " " + role + " loop " + juce::String ((int) plan.seed);
                     if (tr.role == "drums" && flag (a, "steps", true)) { made1 = writeDrumSteps (*lt, one, 1 + off, chainText); if (made1 != nullptr) drumChain = chainText; }
                     if (made1 == nullptr)
                     {
                         juce::var cv1 (new juce::DynamicObject()); set (cv1, "track", index); set (cv1, "start_bar", 1 + off); set (cv1, "length_bars", c.bars); set (cv1, "name", one.name);
                         juce::Array<juce::var> ns1;
                         for (auto& n : c.notes) { juce::var nv (new juce::DynamicObject()); set (nv, "pitch", n.pitch); set (nv, "start_beat", n.start); set (nv, "length_beats", n.length); set (nv, "velocity", n.velocity); ns1.add (nv); }
                         set (cv1, "notes", ns1);
                         if (call ("create_midi_clip", cv1).isError) continue;
                         const auto at = session.barToTime ((double) (1 + off));
                         for (auto cl : lt->getClips()) if (std::abs ((cl->getPosition().getStart() - at).inSeconds()) < 0.002 && dynamic_cast<te::MidiClip*> (cl) != nullptr) made1 = cl;
                     }
                     if (made1 == nullptr) continue;
                     loopClips.push_back ({ lt, made1 });
                     made.add ("track " + juce::String (index) + " " + role + " (" + juce::String ((int) c.notes.size()) + " notes" + (dynamic_cast<te::StepClip*> (made1) != nullptr ? ", Beat Maker steps " + chainText : juce::String()) + ")");
                     continue;
                 }
                 juce::var cv (new juce::DynamicObject()); set (cv, "track", index); set (cv, "start_bar", 1 + off); set (cv, "length_bars", c.bars * reps); set (cv, "name", juce::String (plan.style) + " " + role + " loop " + juce::String ((int) plan.seed));
                 juce::Array<juce::var> ns;
                 for (int r = 0; r < reps; ++r)
                     for (auto& n : c.notes) { juce::var nv (new juce::DynamicObject()); set (nv, "pitch", n.pitch); set (nv, "start_beat", n.start + r * c.bars * 4.0); set (nv, "length_beats", n.length); set (nv, "velocity", n.velocity); ns.add (nv); }
                 set (cv, "notes", ns);
                 if (! call ("create_midi_clip", cv).isError) made.add ("track " + juce::String (index) + " " + role + " (" + juce::String ((int) c.notes.size() * reps) + " notes)");
             }
             juce::String rackLine;
             if (asPattern && ! loopClips.empty())
             {
                 auto& ed = *session.edit; const int bars = plan.tracks.empty() || plan.tracks.front().clips.empty() ? rq.loopBars : plan.tracks.front().clips.front().bars;
                 for (auto& lc : loopClips) Rack::tagAsRackTrack (*lc.first, "instrument", Rack::rootNote (*lc.first));
                 const int pi = Rack::patternHasNotes (ed, 0) ? Rack::numPatterns (ed) : 0; Rack::ensurePatterns (ed, pi + 1);
                 juce::String nm = juce::String (plan.style) + " loop " + juce::String ((int) plan.seed), unique = nm;
                 for (int k = 2; ; ++k) { bool taken = false; for (int q = 0; q < Rack::numPatterns (ed); ++q) taken = taken || (q != pi && Rack::patternName (ed, q) == unique); if (! taken) break; unique = nm + " (" + juce::String (k) + ")"; }
                 Rack::setPatternName (ed, pi, unique); Rack::setPatternDivision (ed, pi, 0.25); Rack::setPatternSteps (ed, pi, bars * 16);
                 const auto id = Rack::pattern (ed, pi) != nullptr ? Rack::patternId (*Rack::pattern (ed, pi)) : juce::String();
                 for (auto& lc : loopClips)
                 {
                     auto* live = lc.second;
                     if (auto slot = Rack::slotFor (*lc.first, pi))
                     {
                         if (auto old = slot->getClip()) old->removeFromParent();
                         auto st = live->state.createCopy(); te::EditItemID::remapIDs (st, nullptr, ed);
                         st.setProperty (te::IDs::start, 0.0, nullptr); st.setProperty (te::IDs::offset, 0.0, nullptr); st.setProperty ("sqmPatternId", id, nullptr);
                         if (auto nc = te::insertClipWithState (*slot, st)) nc->setName (unique);
                     }
                     live->state.setProperty ("sqmPatternId", id, nullptr); live->setName (unique); live->setColour (Rack::patternColour (ed, pi));
                     const auto b0 = ed.tempoSequence.toBeats (live->getPosition().getStart()); const double lenBeats = bars * 4.0;
                     for (int r = 1; r < reps; ++r)
                     {
                         auto st = live->state.createCopy(); te::EditItemID::remapIDs (st, nullptr, ed);
                         const auto t0 = ed.tempoSequence.toTime (b0 + te::BeatDuration::fromBeats (lenBeats * r)), t1 = ed.tempoSequence.toTime (b0 + te::BeatDuration::fromBeats (lenBeats * (r + 1)));
                         st.setProperty (te::IDs::start, t0.inSeconds(), nullptr); st.setProperty (te::IDs::length, (t1 - t0).inSeconds(), nullptr); st.setProperty (te::IDs::offset, 0.0, nullptr);
                         if (auto nc = lc.first->insertClipWithState (st)) nc->state.setProperty ("sqmPatternId", id, nullptr);
                     }
                 }
                 Rack::setCurrentPattern (ed, pi);
                 if (ui.onRackChanged) ui.onRackChanged();
                 if (flag (a, "show", true) && ui.showWindow) ui.showWindow ("rack", true);
                 rackLine = " In the Channel Rack as pattern '" + unique + "' (" + juce::String ((int) loopClips.size()) + " channel" + (loopClips.size() == 1 ? "" : "s") + ", placed " + juce::String (reps) + (reps == 1 ? " time" : " times") + " as linked clips).";
             }
             if (made.isEmpty()) return ToolResult::error ("No '" + want + "' part in " + juce::String (plan.style) + " - this style has: " + have.joinIntoString (", "));
             if (ui.refresh) ui.refresh();
             return ToolResult::ok ("Loop written: " + juce::String (plan.style) + ", " + plan.keyName + ", " + juce::String (rq.loopBars) + " bars x " + juce::String (reps) + ", seed " + juce::String ((int) plan.seed)
                                    + ", chords " + plan.chordNames.joinIntoString (" - ") + ". " + made.joinIntoString ("; ") + "." + rackLine + " Another seed gives another loop; the same style, key and seed give matching parts.");
         });

    add ("build_beat",
         "The Beat Architect: writes a whole arranged, original beat into the session in one call - markers for every section, a drum track (the style's kit) with per-section MIDI "
         "(velocity motion, ghost notes, open hats, hat rolls, fills, a kick drop before each hook), a Moth 808 line on the kick and the chord roots with glides, voice-led chords, a pad, "
         "a motif-based melody and a counter-melody, with starting levels and pans. Every part is editable MIDI.\n"
         " style: a style card name or words ('trap', 'dark drill', 'smooth r&b', 'boom bap', 'afrobeats'...; style_card list). \n"
         " from_reference true: build from the last analyze_reference blueprint instead (or reference_file / reference_track): its tempo, key, swing, section map, kick / snare skeleton, "
         "hat rate, rolls, 808 glides and chord functions, with new parts. \n"
         " The beat is put in the Channel Rack (the FL-style side) as well: each part is a rack channel, each section a named pattern, and the clips on the timeline are those patterns' linked clips; the Channel Rack window opens (rack false = tracks only, show false = do not open the window). The drums are written as Beat Maker step patterns, a row per drum sound with patterns A-H chained, wherever steps play exactly what was composed (steps false = drums as MIDI notes)."
         " Optional: bpm, key ('A', 'F#'...), minor (bool), bars (shorter form), seed (another number = another beat), start_bar (default 1), mix false = no starting mix chains (default: drum-bus glue and keys glue; master_glue true adds a gentle mix-bus glue - leave the master clean until mastering), preview true = return the plan without writing.\n"
         "After it: listen (analyze_mix or analyze_reference compare), then refine like a producer - swap sounds (instrument preset), rewrite a part (add_midi_notes replace), mix with the role chains, master.",
         R"json({"type":"object","properties":{"style":{"type":"string"},"from_reference":{"type":"boolean"},"reference_file":{"type":"string"},"reference_track":{"type":["string","integer"]},
            "bpm":{"type":"number"},"key":{"type":"string"},"minor":{"type":"boolean"},"bars":{"type":"integer"},"seed":{"type":"integer"},"write":{"type":"boolean","description":"true: the Song Writer composes a NEW piece for this seed (harmony, voicings, tune, answers, 808, drums) instead of playing one of the style's written pieces. Styles with a writer so far: pain rap."},"reference":{"type":"boolean","description":"Default true: a style the reference bank knows (r&b, west coast, detroit, memphis, melodic trap, hip hop, reggae...) is built on one reference heard part by part - its tempo, key, drum rows, 808 rhythm, chord movement and levels. false = the style record alone"},"reference_pick":{"type":"integer","description":"Which of the style's references (1-based); default follows the seed"},"song":{"type":"integer","description":"For a style the Songbook has written loops for (pain rap, laid back, chill rap, dallas, dark west coast, melodic trap, neo soul, 90s r&b, jazz rap, soul sample, bay area, g-funk, quiet storm): which loop, 1-based. Left out, the seed chooses."},"reverb":{"type":"boolean","description":"A plate on a bus for the music parts. Default: on, except trap and drill"},"recorded":{"type":"boolean","description":"Play the chords, pad, tunes and bass on recorded instruments (electric pianos, grand piano, strings, guitar, flute, trumpet, sax, vibraphone, harp...) where the style calls for them. Default: on for a beat built on a reference"},"kick_phrase":{"type":"string","description":"The kick written out: bars of 16 steps separated by |, x = a hit, e.g. x.....x...x.....|x.....x......xx. - the phrase repeats"},"hat_phrase":{"type":"string","description":"Closed hats written out, 16 steps a bar, bars separated by |: X accent, x hit, g ghost, r two thirty-seconds in the step"},"perc_phrase":{"type":"string","description":"The kit's percussion sound written out (x = hit)"},"rim_phrase":{"type":"string","description":"Rim written out (x = rim, g = ghost snare)"},"open_phrase":{"type":"string","description":"Open hat written out (x = hit)"},"chord_rhythm":{"type":"integer","description":"0 held, 1 stabs, 2 arpeggio, 3 rolled with a push into the next chord"},"chords":{"type":"string","description":"The chord movement as steps of the key, up to four, e.g. i - VI - III - VII or IV V vi vi (capitals major, small letters minor). Use the movement heard in a reference."},"bass_under":{"type":"number","description":"How many dB under the drums the bass should sit, as heard in a reference (loudness as the ear weights it)."},"music_under":{"type":"number","description":"How many dB under the drums all the music together (everything but drums and bass) should sit, as heard in a reference."},"snare_phrase":{"type":"string","description":"The snare written out the same way as kick_phrase, e.g. ........x.......|............x... for the snare that moves from beat 3 to beat 4 every second bar"},"sub_phrase":{"type":"string","description":"The 808 line written out the same way, a note held until the next one: r root, o octave up, f fifth up, d fifth down, s a tone below, x flat sixth below, t minor third up, a CAPITAL glides into the note, - stops the note"},"start_bar":{"type":"integer"},"mix":{"type":"boolean"},"listen":{"type":"boolean","description":"Default true: after building, Squelchmoth renders every part alone and the whole hook, hears each one (loudness as the ear weights it, how much of the time it sounds, tone), compares that with the beats that passed by ear, reports what is wrong in words and moves the faders to put it right."},"balance":{"type":"boolean"},"master_glue":{"type":"boolean"},"preview":{"type":"boolean"},"rack":{"type":"boolean"},"show":{"type":"boolean"},"steps":{"type":"boolean"}}})json",
         [this] (const juce::var& asAsked) -> ToolResult
         {
             if (session.edit == nullptr) return ToolResult::error ("No session open (new_session first)");
             // 2.69: a style asked for by word is built on one reference of that style from the bank (RefPick.h), unless the
             // caller wrote the drums or the chords out, gave audio, or said reference false
             juce::String referenceNote;
             // a record asked for by its own compound id ("phonk-memphis") is played as written; a plain word that is also an
             // id ("afrobeats") is a style asked for in words
             const juce::var a = (str (asAsked, "style").containsChar ('-') && Atlas::byId (str (asAsked, "style")) != nullptr) ? asAsked
                                                                                   : RefBank::withReference (asAsked, referenceNote);
             Architect::Request rq; rq.style = has (a, "style_base") ? str (a, "style_base") : str (a, "style"); rq.bpm = num (a, "bpm", 0.0); rq.seed = (juce::uint32) juce::jmax (1, (int) num (a, "seed", 1)); rq.bars = (int) num (a, "bars", 0); rq.kickPhrase = str (a, "kick_phrase", ""); rq.subPhrase = str (a, "sub_phrase", ""); rq.snarePhrase = str (a, "snare_phrase", ""); rq.hatPhrase = str (a, "hat_phrase", ""); rq.percPhrase = str (a, "perc_phrase", ""); rq.rimPhrase = str (a, "rim_phrase", ""); rq.openPhrase = str (a, "open_phrase", ""); rq.chordRhythm = (int) num (a, "chord_rhythm", -1.0);
             const SqUnit::Scope unitsFromTheSeed (rq.seed);     // 2.51: the beat's Voltage units come from its seed, so the same request is the same beat
             if (has (a, "minor")) rq.minor = flag (a, "minor") ? 1 : 0;
             if (has (a, "key"))
             {
                 auto k = str (a, "key").trim(); const bool m = k.endsWithIgnoreCase ("m") || k.containsIgnoreCase ("min");
                 k = k.upToFirstOccurrenceOf (" ", false, false); if (k.endsWithIgnoreCase ("m") && k.length() > 1) k = k.dropLastCharacters (1);
                 static const char* flats[12] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" }; static const char* sharps[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
                 for (int i = 0; i < 12; ++i) if (k.equalsIgnoreCase (flats[i]) || k.equalsIgnoreCase (sharps[i])) rq.keyRoot = i;
                 if (rq.keyRoot < 0) return ToolResult::error ("key: a note name like A, F# or Bb (add minor true/false)");
                 if (m && ! has (a, "minor")) rq.minor = 1;
             }
             std::shared_ptr<RefListen::Job> job; juce::String err;
             if (has (a, "reference_file") || has (a, "reference_track"))
             {
                 juce::var b (new juce::DynamicObject());
                 if (has (a, "reference_file")) b.getDynamicObject()->setProperty ("file", a["reference_file"]);
                 if (has (a, "reference_track")) b.getDynamicObject()->setProperty ("track", a["reference_track"]);
                 job = referenceJob (b, "file", "track", err); if (job == nullptr) return ToolResult::error (err);
             }
             else if (flag (a, "from_reference")) { job = RefListen::Store::get().latest(); if (job == nullptr) return ToolResult::error ("No reference analysed yet - analyze_reference first, or pass reference_file / reference_track"); }
             if (job != nullptr) { if (! waitFor (job, err)) return ToolResult::error (err); rq.reference = &job->result; }

             // 1.96: with no reference, the words go to the Atlas first - its style records are richer than the
             // cards and carry the figures the sources stated. A record is played exactly as written.
             const Atlas::Record* record = nullptr;
             if (rq.reference == nullptr && rq.style.isNotEmpty())
                 if ((record = Atlas::find (rq.style)) != nullptr) rq.card = &record->card;

             // 2.68: the chords heard in a reference (or wanted by hand), as steps of the key: "i - VI - III - VII"
             if (has (a, "chords"))
             {
                 const auto txt = str (a, "chords").trim();
                 const bool minorKey = rq.minor >= 0 ? rq.minor != 0 : (txt.isNotEmpty() && juce::CharacterFunctions::isLowerCase (txt.trimCharactersAtStart ("b#")[0]));
                 rq.progression = Architect::progressionFrom (txt, minorKey);
                 if (! rq.progression.empty() && rq.minor < 0) rq.minor = minorKey ? 1 : 0;
             }
             // 2.70: a style the Songbook has written loops for is played from one of them (Songbook.h), moved to the key
             // and tempo the request or the reference gives. The style record is then not used: the song is the writing.
             const Songbook::Song* song = nullptr;
             if (has (a, "song_style") && rq.reference == nullptr)
             {
                 const auto book = Songbook::forStyle (str (a, "song_style"));
                 if (! book.empty()) { song = book[(size_t) juce::jlimit (0, (int) book.size() - 1, (int) num (a, "song_pick", 1.0) - 1)]; record = nullptr; }
                 if (song != nullptr && flag (a, "song_write", false)) if (const auto* w = Songbook::compose (str (a, "song_style"), rq.seed)) song = &w->song;      // 2.70.4: a new piece, composed for this seed
             }
             Songbook::Rows ownRows { rq.kickPhrase, rq.snarePhrase, rq.hatPhrase, rq.openPhrase, rq.percPhrase, rq.rimPhrase };
             auto plan = song != nullptr ? Songbook::write (*song, rq.bpm, rq.keyRoot >= 0 ? rq.keyRoot : (int) ((rq.seed * 7u) % 12u), rq.seed, rq.bars, ownRows.any() ? &ownRows : nullptr) : Architect::generate (rq);
             if (flag (a, "preview")) return ToolResult::ok ((referenceNote.isNotEmpty() ? referenceNote + "\n" : juce::String()) + (record != nullptr ? "Atlas record: " + record->id + "\n" : juce::String())
                                                             + Architect::describe (plan));

             const int off = juce::jmax (1, (int) num (a, "start_bar", 1)) - 1;
             offTheSampleEdge (plan, off, plan.bpm, false);
             auto J = [] (const juce::String& json) { return juce::JSON::parse (json); };
             juce::StringArray problems;
             auto run = [&] (const juce::String& tool, const juce::var& args) -> juce::String { auto r = call (tool, args); if (r.isError) problems.addIfNotAlreadyThere (tool + ": " + r.text.substring (0, 120)); return r.text; };

             { juce::var t (new juce::DynamicObject()); set (t, "bpm", plan.bpm); run ("set_tempo", t); }
             session.edit->state.setProperty ("sqmKeyRoot", plan.keyRoot, &session.edit->getUndoManager());
             session.edit->state.setProperty ("sqmKeyScale", plan.minor ? 2 : 1, &session.edit->getUndoManager());
             for (auto& m : plan.sections) { juce::var t (new juce::DynamicObject()); set (t, "name", m.name); set (t, "bar", m.bar + off); set (t, "length_bars", m.bars); run ("add_marker", t); }

             juce::StringArray made, mixed; std::vector<std::pair<te::AudioTrack*, const Architect::Track*>> built; int drumStepClips = 0, drumMidiClips = 0; juce::StringArray drumChains, drumWhyNot;
             for (auto& tr : plan.tracks)
             {
                 int index = -1;
                 if (tr.role == "drums")
                 {
                     juce::var t (new juce::DynamicObject()); set (t, "name", tr.name); set (t, "bars", 1); set (t, "kit", plan.kit);
                     index = firstNumber (run ("add_drum_track", t).fromFirstOccurrenceOf ("track", false, false));
                     if (index > 0) { juce::var d (new juce::DynamicObject()); set (d, "track", index); set (d, "clip", 1); call ("delete_clip", d); }   // the starter step pattern
                 }
                 else
                 {
                     juce::var t (new juce::DynamicObject()); set (t, "kind", "instrument"); set (t, "name", tr.name); set (t, "instrument", tr.instrument);
                     index = firstNumber (run ("add_track", t));
                     if (index > 0 && tr.preset.isNotEmpty()) { juce::var pr (new juce::DynamicObject()); set (pr, "action", "preset"); set (pr, "track", index); set (pr, "name", tr.preset); run ("instrument", pr); }
                 }
                 if (index <= 0) { problems.add ("Couldn't add " + tr.name); continue; }
                 int notes = 0;
                 for (auto& c : tr.clips)
                 {
                     // 2.54: drums go in as Beat Maker step patterns wherever the steps play back exactly the notes written
                     if (tr.role == "drums" && flag (a, "steps", true) && flag (a, "rack", true))
                     {
                         juce::var ta (new juce::DynamicObject()); set (ta, "track", index); juce::String e4, chainText;
                         if (auto* dt = trackArg (ta, e4))
                             if (writeDrumSteps (*dt, c, c.startBar + off, chainText) != nullptr) { notes += (int) c.notes.size(); ++drumStepClips; drumChains.add (c.name + ": " + chainText); continue; }
                         ++drumMidiClips; drumWhyNot.add (c.name + ": " + chainText);
                     }
                     juce::var cv (new juce::DynamicObject()); set (cv, "track", index); set (cv, "start_bar", c.startBar + off); set (cv, "length_bars", c.bars); set (cv, "name", c.name);
                     juce::Array<juce::var> ns;
                     for (auto& n : c.notes) { juce::var nv (new juce::DynamicObject()); set (nv, "pitch", n.pitch); set (nv, "start_beat", n.start); set (nv, "length_beats", n.length); set (nv, "velocity", n.velocity); ns.add (nv); }
                     set (cv, "notes", ns); run ("create_midi_clip", cv); notes += (int) c.notes.size();
                 }
                 { juce::var u (new juce::DynamicObject()); set (u, "track", index); set (u, "volume_db", tr.volumeDb); set (u, "pan", tr.pan); run ("update_track", u); }
                 if (flag (a, "mix", true))
                 {
                     juce::var ta (new juce::DynamicObject()); set (ta, "track", index); juce::String e2;
                     if (auto* t = trackArg (ta, e2))
                     {
                         juce::String chain;
                         if (tr.role == "drums") chain = addRolePreset (t->pluginList, t, { "Drum Bus Glue", "Drums | Kit Glue", "Drum Bus" });
                         else if (tr.role == "chords") chain = addRolePreset (t->pluginList, t, { "Keys | Piano Glue" });
                         if (chain.isNotEmpty()) mixed.add (tr.name + ": " + chain);
                     }
                 }
                 made.add (juce::String (index) + " " + tr.name + " (" + juce::String (notes) + " notes)");
                 { juce::var ta (new juce::DynamicObject()); set (ta, "track", index); juce::String e3; if (auto* bt = trackArg (ta, e3)) built.push_back ({ bt, &tr }); }
             }
             // 2.53: the beat lives in the Channel Rack (the FL-style side) as well as on the tracks. Every part is a rack
             // channel; every stretch of the arrangement is a pattern, named after its section, and the clips on the
             // timeline are that pattern's linked clips - so the same beat can be worked on as patterns in the rack and as
             // an arrangement in the playlist. Two stretches with the same notes in every part share one pattern. Nothing
             // about the sound changes: the clips are the ones just written, tagged.
             juce::StringArray patternNames; int rackChannels = 0;
             if (flag (a, "rack", true) && ! built.empty())
             {
                 auto& ed = *session.edit;
                 std::vector<std::pair<int, int>> ranges;      // (start bar, bars), in order
                 for (auto& bt : built) for (auto& c : bt.second->clips) { const std::pair<int, int> r { c.startBar, c.bars }; if (std::find (ranges.begin(), ranges.end(), r) == ranges.end()) ranges.push_back (r); }
                 std::sort (ranges.begin(), ranges.end());
                 for (auto& bt : built) { Rack::tagAsRackTrack (*bt.first, "instrument", Rack::rootNote (*bt.first)); ++rackChannels; }
                 std::map<juce::String, int> seen; int nextPattern = Rack::patternHasNotes (ed, 0) ? Rack::numPatterns (ed) : 0;
                 for (auto& r : ranges)
                 {
                     juce::String key; key << r.second << "|";
                     for (auto& bt : built)
                     {
                         key << bt.second->name << ":";
                         for (auto& c : bt.second->clips) if (c.startBar == r.first && c.bars == r.second) for (auto& n : c.notes) key << n.pitch << "," << juce::String (n.start, 4) << "," << juce::String (n.length, 4) << "," << n.velocity << ";";
                         key << "|";
                     }
                     int pi = -1; const bool isNew = seen.find (key) == seen.end();
                     if (isNew)
                     {
                         pi = nextPattern++; seen[key] = pi; Rack::ensurePatterns (ed, pi + 1);
                         juce::String nm; for (auto& m : plan.sections) if (m.bar == r.first) nm = m.name;
                         if (nm.isEmpty()) for (auto& bt : built) for (auto& c : bt.second->clips) if (nm.isEmpty() && c.startBar == r.first && c.bars == r.second) nm = c.name;
                         if (nm.isEmpty()) nm = "Bars " + juce::String (r.first + off);
                         juce::String unique = nm; for (int k = 2; patternNames.contains (unique); ++k) unique = nm + " " + juce::String (k);
                         Rack::setPatternName (ed, pi, unique); patternNames.add (unique);
                         Rack::setPatternDivision (ed, pi, 0.25); Rack::setPatternSteps (ed, pi, r.second * 16);
                     }
                     else pi = seen[key];
                     const auto id = Rack::pattern (ed, pi) != nullptr ? Rack::patternId (*Rack::pattern (ed, pi)) : juce::String();
                     const auto at = session.barToTime ((double) (r.first + off));
                     for (auto& bt : built)
                     {
                         te::Clip* live = nullptr;
                         for (auto c : bt.first->getClips()) if (std::abs ((c->getPosition().getStart() - at).inSeconds()) < 0.002 && (dynamic_cast<te::MidiClip*> (c) != nullptr || dynamic_cast<te::StepClip*> (c) != nullptr)) live = c;
                         if (live == nullptr) continue;
                         if (isNew)
                             if (auto slot = Rack::slotFor (*bt.first, pi))
                             {
                                 if (auto old = slot->getClip()) old->removeFromParent();
                                 auto st = live->state.createCopy(); te::EditItemID::remapIDs (st, nullptr, ed);
                                 st.setProperty (te::IDs::start, 0.0, nullptr); st.setProperty (te::IDs::offset, 0.0, nullptr); st.setProperty ("sqmPatternId", id, nullptr);
                                 if (auto nc = te::insertClipWithState (*slot, st)) nc->setName (Rack::patternName (ed, pi));
                             }
                         live->state.setProperty ("sqmPatternId", id, nullptr); live->setName (Rack::patternName (ed, pi)); live->setColour (Rack::patternColour (ed, pi));
                     }
                 }
                 if (! patternNames.isEmpty()) Rack::setCurrentPattern (ed, juce::jmin (Rack::numPatterns (ed) - 1, patternNames.size() > 1 ? 1 : 0));
                 if (ui.onRackChanged) ui.onRackChanged();
                 if (flag (a, "show", true) && ui.showWindow) ui.showWindow ("rack", true);
             }
             juce::ignoreUnused (J);
             if (flag (a, "master_glue", false))
             {
                 bool has = false; for (auto pl : Session::getInserts (session.edit->getMasterPluginList(), nullptr)) { juce::ignoreUnused (pl); has = true; }
                 if (! has) { const auto chain = addRolePreset (session.edit->getMasterPluginList(), nullptr, { "Mix Bus | Gentle Glue", "Mix Bus Gentle" }); if (chain.isNotEmpty()) mixed.add ("Master: " + chain); }
             }
             // 2.62 (from the owner's listening test: every beat scored 1 to 3, "a big mess", "no harmony", "weak"): the faders
             // are set by measuring what each part actually puts out. They were fixed numbers per part, written for
             // instruments of ordinary level, and the instrument used for chords, pad and melody comes out 20 to 45 dB
             // under the drums at those numbers: a built beat was drums and sub with the music all but inaudible (trap:
             // drums -16 dBFS, chords -39, melody -44). Each part is now rendered alone over the first hook and its fader
             // moved so that it sits a set distance under the drums.
             if (flag (a, "mix", true) && flag (a, "balance", true))
             {
                 const Architect::Marker* sec = nullptr;
                 for (auto& m : plan.sections) if (sec == nullptr && m.name.startsWithIgnoreCase ("Hook")) sec = &m;
                 if (sec == nullptr && ! plan.sections.empty()) sec = &plan.sections[plan.sections.size() / 2];
                 if (sec != nullptr)
                 {
                     const te::TimeRange range { session.barToTime ((double) (sec->bar + off)), session.barToTime ((double) (sec->bar + off + juce::jmin (8, sec->bars))) };
                     auto trackNamed = [&] (const juce::String& n) { te::AudioTrack* found = nullptr; for (auto* t : te::getAudioTracks (*session.edit)) if (t->getName() == n) found = t; return found; };
                     auto level = [&] (te::AudioTrack* t)
                     {
                         juce::Array<te::Track*> one; one.add (t);
                         const auto st = te::Renderer::measureStatistics ("Balance", *session.edit, range, te::toBitSet (one), 512);
                         return (double) juce::Decibels::gainToDecibels (st.average, -120.0f);
                     };
                     double drumsDb = -120.0;
                     for (auto& tr : plan.tracks) if (tr.role == "drums") if (auto* t = trackNamed (tr.name)) drumsDb = level (t);
                     juce::StringArray moved;
                     if (drumsDb > -60.0)
                         for (auto& tr : plan.tracks)
                         {
                             const double under = tr.role == "drums" ? 0.0 : (tr.role == "sub" || tr.role == "bass" || tr.role == "808") ? (plan.style.containsIgnoreCase ("trap") || plan.style.containsIgnoreCase ("drill") ? 0.0 : 3.0) :   /* 2.65: in trap the 808 is as loud as the drums */ tr.role == "chords" ? 7.0 : tr.role == "melody" ? 8.0 : tr.role == "pad" ? 13.0 : 14.0;
                             if (tr.role == "drums") continue;
                             auto* t = trackNamed (tr.name); if (t == nullptr) continue;
                             auto vp = t->getVolumePlugin(); if (vp == nullptr) continue;
                             const double now = level (t); if (now < -100.0) continue;      // silent in the hook: left where it is
                             const double was = vp->getVolumeDb(), want = juce::jlimit (-30.0, 6.0, was + (drumsDb - under) - now);
                             if (std::abs (want - was) < 0.5) continue;
                             vp->setVolumeDb ((float) want);
                             moved.add (tr.name + " " + juce::String (was, 1) + " -> " + juce::String (want, 1) + " dB");
                         }
                     if (! moved.isEmpty()) mixed.add ("Balanced by measurement against the drums (" + moved.joinIntoString (", ") + ")");
                 }
             }
             // headroom: the glue chains drive close to full scale, so a fresh session's master comes down 6 dB (left alone
             // when the user has already set it)
             // 2.69: in a style built on a reference, the parts that are real instruments on such records are played by the
             // recorded library (SqFactory::library) instead of the synth presets. recorded false keeps the style's own sounds.
             juce::StringArray recordedUsed;
             if (flag (a, "recorded", referenceNote.isNotEmpty()) && ! SqFactory::library().empty())
             {
                 const auto group = has (a, "ref_group") ? str (a, "ref_group") : RefBank::groupFor (str (a, "style"));
                 for (auto& tr : plan.tracks)
                 {
                     const auto want = song != nullptr ? tr.recorded : RefBank::recordedFor (group, tr.role, (int) rq.seed);   // a written song names its own band
                     if (want.isEmpty() || SqFactory::libraryNamed (want) == nullptr) continue;
                     { juce::var v (new juce::DynamicObject()); set (v, "track", tr.name); set (v, "action", "insert"); set (v, "name", "Chrysalis 2"); if (call ("instrument", v).isError) continue; }
                     { juce::var v (new juce::DynamicObject()); set (v, "track", tr.name); set (v, "action", "preset"); set (v, "name", "Recorded | " + want); run ("instrument", v); }
                     recordedUsed.add (tr.name + " on " + want);
                 }
             }
             if (flag (a, "mix", true)) if (auto mv = session.edit->getMasterVolumePlugin()) if (std::abs (mv->getVolumeDb()) < 0.05f) { mv->setVolumeDb (-6.0f); mixed.add ("Master fader -6 dB for headroom"); }
             // 2.68: then it listens to what it made (SqEar.h). Trap and drill passed the owner's ear at the balance above, so
             // there the Ear reports and moves nothing; every other style is placed by it, part by part, against the drums.
             juce::String earReport;
             {   // the levels this beat is held to from here on (listen reads them): a reference's, or none
                 auto& est = session.edit->state;
                 // 2.70: a written beat is held to its style's levels afterwards too, so listen (apply) sets the same balance again
                 // when an instrument on it is changed for another
                 if (has (a, "bass_under"))  est.setProperty ("sqmRefBassUnder", num (a, "bass_under", 5.5), nullptr);   else if (song != nullptr) est.setProperty ("sqmRefBassUnder", songBassUnder (plan.style), nullptr); else est.removeProperty ("sqmRefBassUnder", nullptr);
                 if (has (a, "music_under")) est.setProperty ("sqmRefMusicUnder", num (a, "music_under", 9.0), nullptr); else if (song != nullptr) est.setProperty ("sqmRefMusicUnder", songMusicUnder (plan.style), nullptr); else est.removeProperty ("sqmRefMusicUnder", nullptr);
             }
             if (flag (a, "mix", true) && flag (a, "listen", true))
             {
                 const Architect::Marker* sec = nullptr;
                 for (auto& m : plan.sections) if (sec == nullptr && m.name.startsWithIgnoreCase ("Hook")) sec = &m;
                 if (sec == nullptr && ! plan.sections.empty()) sec = &plan.sections[plan.sections.size() / 2];
                 if (sec != nullptr)
                 {
                     const te::TimeRange range { session.barToTime ((double) (sec->bar + off)), session.barToTime ((double) (sec->bar + off + juce::jmin (8, sec->bars))) };
                     std::vector<std::pair<te::AudioTrack*, juce::String>> who;
                     for (auto& tr : plan.tracks) for (auto* t : te::getAudioTracks (*session.edit)) if (t->getName() == tr.name) { who.push_back ({ t, tr.role }); break; }
                     // a beat built from an Atlas record carries no style name of its own: the record's family is the style
                     const juce::String earStyle = record != nullptr ? juce::String (record->family) : juce::String (plan.style);
                     const bool passed = earStyle.containsIgnoreCase ("trap") || earStyle.containsIgnoreCase ("drill");
                     const bool asReference = has (a, "bass_under") || has (a, "music_under");
                     // 2.70.3: the levels this beat is held to, the same through every later pass (the passes after the first used
                     // to put the bass of every written beat 2 dB under the drums, whatever its style carries)
                     const double bassWant = has (a, "bass_under") ? num (a, "bass_under", 5.5) : (song != nullptr ? songBassUnder (plan.style) : 2.0);
                     const double musicWant = has (a, "music_under") ? num (a, "music_under", 9.0) : songMusicUnder (plan.style);
                     // a piece written whole is finished the way the one that passed the owner's ear was: its own kit and its own
                     // top (no shelf on the drums, no tone bands on the master), the answer darkened by 5 dB at most, a limiter
                     const bool wholePiece = song != nullptr && song->manner > 0;
                     auto ear = earListen (range, who, earStyle, (! passed || asReference || song != nullptr) && flag (a, "balance", true), {}, has (a, "bass_under") ? num (a, "bass_under", 5.5) : (song != nullptr ? songBassUnder (plan.style) : -1000.0),   /* 2.70: a written beat with an 808 carries it close under the drums, as the records of those styles do */
                                         has (a, "music_under") ? num (a, "music_under", 9.0) : (song != nullptr ? songMusicUnder (plan.style) : -1000.0));   /* 2.70: the music as a whole where the reference beats of the style carry it */
                     if (asReference && has (a, "ref_low_mid") && has (a, "ref_mid") && flag (a, "balance", true))
                     {
                         const double reached = earToneStep (ear, range, num (a, "ref_low_mid", -10.0), num (a, "ref_mid", -12.0), has (a, "music_under") ? num (a, "music_under", 9.0) : -1000.0, ear.moved);
                         if (reached > -999.0) session.edit->state.setProperty ("sqmRefMusicUnder", reached, nullptr);      // what listen holds this beat to from here on
                         ear.verdict = SqEar::judge (ear.parts, ear.haveMix ? &ear.mix : nullptr, earStyle);
                         ear.verdict.findings.erase (std::remove_if (ear.verdict.findings.begin(), ear.verdict.findings.end(), [] (const SqEar::Finding& f) { return f.part >= 0; }), ear.verdict.findings.end());
                     }
                     // 2.70 air. A written beat played by recorded instruments over a soft kit came out with a fifth of the
                     // top a finished beat of its style has (the Ear: "Dull ... the hats and the air are missing"). When the
                     // top of the mix is short of the style's, a shelf lifts it: most on the drums (the hats), less on the
                     // parts that carry the tune. Then the Ear listens again, so the report is of what is there now.
                     // 2.70 room for a quiet instrument. A recorded bass or piano can stand at the top of its fader and still be
                     // under its place; the Ear then said "too quiet" and could do nothing. Now everything else comes down by
                     // what is missing (the level of the whole is set at the bounce and at mastering, the balance is set here).
                     if (song != nullptr && flag (a, "balance", true))
                     {
                         double missing = 0.0; std::vector<int> stuck;
                         for (auto& f : ear.verdict.findings)
                             if (f.part >= 0 && f.part < ear.tracks.size() && f.moveDb > 1.5)
                                 if (auto vp = ear.tracks[f.part]->getVolumePlugin()) if (vp->getVolumeDb() > 5.5f) { missing = juce::jmax (missing, juce::jmin (8.0, f.moveDb)); stuck.push_back (f.part); }
                         if (missing > 0.0)
                         {
                             for (int i = 0; i < ear.tracks.size(); ++i)
                                 if (std::find (stuck.begin(), stuck.end(), i) == stuck.end())
                                     if (auto vp = ear.tracks[i]->getVolumePlugin()) vp->setVolumeDb ((float) juce::jlimit (-40.0, 6.0, (double) vp->getVolumeDb() - missing));
                             const auto movedSoFar = ear.moved;
                             ear = earListen (range, who, earStyle, false, {}, bassWant);
                             ear.moved = movedSoFar; ear.moved.add ("every other part -" + juce::String (missing, 1) + " dB, so a part at the top of its fader reaches its place");
                         }
                     }
                     // 2.70 dark. Heard part by part, the music of the reference beats carries little above 2 kHz; ours - bells,
                     // bright electric pianos - carried five to twenty times as much. Each music part that is brighter than the
                     // style's music is shelved down to it, then the balance is set again.
                     if (song != nullptr && flag (a, "balance", true))
                     {
                         const double wantHi = songMusicHi (plan.style); juce::StringArray darkened;
                         for (int i = 0; i < (int) ear.parts.size() && i < ear.tracks.size(); ++i)
                         {
                             auto& pt = ear.parts[(size_t) i]; if (pt.silent() || pt.role == "drums" || pt.role == "bass" || pt.role == "sub" || pt.role == "808") continue;
                             const double over = (pt.spec.regionDb (13, 23) - pt.spec.regionDb (0, 23)) - wantHi;
                             if (over < 2.0) continue;
                             const double cut = -juce::jmin (wholePiece ? 5.0 : 14.0, over * 1.25); const auto name = ear.tracks[i]->getName();   // a shelf takes less than its gain off the octave it starts in
                             juce::var v (new juce::DynamicObject()); set (v, "track", name); set (v, "action", "add");
                             if (call ("spectra_eq", v).isError) continue;
                             juce::var bnd (new juce::DynamicObject()); set (bnd, "track", name); set (bnd, "action", "band"); set (bnd, "shape", "high shelf"); set (bnd, "freq", 1500.0); set (bnd, "gain", cut); set (bnd, "q", 0.707);
                             if (! call ("spectra_eq", bnd).isError) darkened.add (name + " " + juce::String (cut, 1) + " dB");
                         }
                         if (! darkened.isEmpty())
                         {
                             const auto movedSoFar = ear.moved;
                             ear = earListen (range, who, earStyle, true, {}, bassWant, musicWant);
                             auto all = movedSoFar; all.add ("dark: " + darkened.joinIntoString (", ") + " above 1.5 kHz, as dark as the music of the style's reference beats"); all.addArray (ear.moved); ear.moved = all;
                         }
                     }
                     if (song != nullptr && ear.haveMix && ! ear.mix.silent() && flag (a, "balance", true))
                     {
                         const auto* styleTone = RefTone::forStyle (plan.style);
                         const double wanted = styleTone != nullptr ? (double) styleTone->top : (earStyle.containsIgnoreCase ("trap") || earStyle.containsIgnoreCase ("dallas") ? -14.5 : -17.0), lack = wanted - ear.mix.region (3);
                         // 2.70 and the other way: short, clicky drums over quiet music came out 2 to 9 dB brighter above 3 kHz
                         // than the reference beats of the style. The top is the hats and the snare, so it comes off the drums.
                         if (styleTone != nullptr && lack < -2.0 && ! wholePiece)
                             for (auto& tr : plan.tracks) if (tr.role == "drums")
                             {
                                 const double cut = -juce::jmin (9.0, -lack - 1.0);
                                 juce::var v (new juce::DynamicObject()); set (v, "track", tr.name); set (v, "action", "add");
                                 if (call ("spectra_eq", v).isError) break;
                                 juce::var bnd (new juce::DynamicObject()); set (bnd, "track", tr.name); set (bnd, "action", "band"); set (bnd, "shape", "high shelf"); set (bnd, "freq", 5500.0); set (bnd, "gain", cut); set (bnd, "q", 0.707);
                                 if (call ("spectra_eq", bnd).isError) break;
                                 const auto movedSoFar = ear.moved;
                                 ear = earListen (range, who, earStyle, false, {}, bassWant);
                                 ear.moved = movedSoFar; ear.moved.add ("top: " + tr.name + " " + juce::String (cut, 1) + " dB above 5.5 kHz, as dark as the style's reference beats");
                                 break;
                             }
                         if (lack > 1.5)
                         {
                             juce::StringArray lifted;
                             auto shelf = [&] (const juce::String& track, double freq, double gain)
                             {
                                 juce::var v (new juce::DynamicObject()); set (v, "track", track); set (v, "action", "add");
                                 if (call ("spectra_eq", v).isError) return;
                                 juce::var bnd (new juce::DynamicObject()); set (bnd, "track", track); set (bnd, "action", "band"); set (bnd, "shape", "high shelf"); set (bnd, "freq", freq); set (bnd, "gain", gain); set (bnd, "q", 0.707);
                                 if (! call ("spectra_eq", bnd).isError) lifted.add (track + " +" + juce::String (gain, 1) + " dB above " + juce::String (freq / 1000.0, 0) + " kHz");
                             };
                             for (auto& tr : plan.tracks)
                             {
                                 if (tr.role == "drums") shelf (tr.name, 7000.0, juce::jmin (6.0, lack));
                                 else if (styleTone == nullptr && (tr.role == "chords" || tr.role == "melody" || tr.role == "counter")) shelf (tr.name, 5000.0, juce::jmin (4.5, lack * 0.7));   // a style with measured music keeps its music dark: the air comes from the drums
                             }
                             if (! lifted.isEmpty())
                             {
                                 const auto movedSoFar = ear.moved;
                                 ear = earListen (range, who, earStyle, false, {}, bassWant);
                                 ear.moved = movedSoFar; ear.moved.add ("air: " + lifted.joinIntoString (", "));
                             }
                         }
                     }
                     // 2.70 the finish, from the reference beats (RefTone.h: the median of every heard beat of the style). The owner
                     // on round eleven: "isnt heavy enough", "not dark enough". Measured like for like, the reference beats are
                     // 3 to 8 dB denser than a raw mix (peak over RMS 7 to 12 dB; ours 15) and sit darker or brighter by style.
                     // So the master gets the style's tone (three gentle bands) and a limiter driven until the mix is as dense
                     // as that style's beats. finish false leaves the mix raw.
                     if (song != nullptr && ear.haveMix && ! ear.mix.silent() && flag (a, "finish", true))
                         if (auto* tone = RefTone::forStyle (plan.style))
                         {
                             juce::StringArray done;
                             auto band = [&] (const char* shape, double freq, double q, double gain)
                             {
                                 if (std::abs (gain) < 1.0) return;
                                 juce::var v (new juce::DynamicObject()); set (v, "track", "master"); set (v, "action", "band"); set (v, "shape", shape); set (v, "freq", freq); set (v, "gain", gain); set (v, "q", q);
                                 if (! call ("spectra_eq", v).isError) done.add (juce::String (gain > 0 ? "+" : "") + juce::String (gain, 1) + " dB at " + (freq >= 1000.0 ? juce::String (freq / 1000.0, 1) + " kHz" : juce::String (juce::roundToInt (freq)) + " Hz"));
                             };
                             { juce::var v (new juce::DynamicObject()); set (v, "track", "master"); set (v, "action", "add");
                               if (! wholePiece && ! call ("spectra_eq", v).isError)
                               {
                                   band ("bell", 320.0, 0.8, juce::jlimit (-4.0, 3.0, (double) tone->lowMid - ear.mix.region (1)));
                                   band ("bell", 1200.0, 0.7, juce::jlimit (-5.0, 3.0, (double) tone->mid - ear.mix.region (2)));
                                   band ("high shelf", 5000.0, 0.707, juce::jlimit (-4.0, 4.0, (double) tone->top - ear.mix.region (3)));
                               } }
                             double masterWas = 0.0; if (auto mv = session.edit->getMasterVolumePlugin()) { masterWas = mv->getVolumeDb(); mv->setVolumeDb (0.0f); }
                             const double wantLufs = -1.0 - juce::jlimit (8.0, 14.0, (double) tone->crest) + 0.5, drive = juce::jlimit (0.0, 28.0, wantLufs - (ear.mix.loud - masterWas));   // short drums over quiet music leave the raw mix 20 dB and more under its place (the limiter takes 30)
                             { juce::var v (new juce::DynamicObject()); set (v, "track", "master"); set (v, "action", "add");
                               if (! call ("summit_limiter", v).isError)
                               {
                                   juce::var st (new juce::DynamicObject()); set (st, "track", "master"); set (st, "action", "set"); set (st, "algorithm", wholePiece ? "Modern" : "Punch"); set (st, "input", drive); set (st, "ceiling", -1.0); set (st, "true_peak", true);
                                   if (! call ("summit_limiter", st).isError) done.add ("a limiter driven " + juce::String (drive, 1) + " dB to " + juce::String (wantLufs, 1) + " LUFS");
                               } }
                             if (! done.isEmpty())
                             {
                                 const auto movedSoFar = ear.moved;
                                 ear = earListen (range, who, earStyle, false, {}, bassWant);
                                 // 2.70.1: the limiter takes the drum peaks off, so the mix lands under its place (on the owner's
                                 // Mac 1.0 and 1.2 LU under). Listen, give it what is missing, listen again - twice at most.
                                 double driven = drive;
                                 for (int pass = 0; pass < 2 && ear.haveMix && ! ear.mix.silent(); ++pass)
                                 {
                                     const double shortBy = wantLufs - ear.mix.loud;
                                     if (shortBy < 0.4 || driven >= 27.9) break;
                                     driven = juce::jmin (28.0, driven + shortBy * 1.2);
                                     juce::var st (new juce::DynamicObject()); set (st, "track", "master"); set (st, "action", "set"); set (st, "input", driven);
                                     if (call ("summit_limiter", st).isError) break;
                                     ear = earListen (range, who, earStyle, false, {}, bassWant);
                                 }
                                 if (driven > drive + 0.05) for (auto& d : done) if (d.startsWith ("a limiter driven")) d = "a limiter driven " + juce::String (driven, 1) + " dB to " + juce::String (wantLufs, 1) + " LUFS";
                                 ear.moved = movedSoFar; ear.moved.add ("finished like the " + juce::String (tone->beats) + " reference beats of the style (master: " + done.joinIntoString (", ") + ")");
                             }
                         }
                     earReport = SqEar::report (ear.verdict, ear.moved) + (passed && ! asReference ? "\n  (This style passed by ear at the balance it has, so nothing was moved.)" : "");
                     if (! ear.moved.isEmpty()) mixed.add ("Balanced by ear against the drums (" + ear.moved.joinIntoString (", ") + ")");
                 }
             }
             // 2.69: a room for the music. One plate on a bus, the chords, the pad and the tunes sent to it; the drums and the 808
             // stay dry. Trap and drill passed dry, so they get it only when asked (reverb true).
             if (flag (a, "mix", true))
             {
                 const juce::String roomStyle = record != nullptr ? juce::String (record->family) : juce::String (plan.style);
                 const bool dryStyle = roomStyle.containsIgnoreCase ("trap") || roomStyle.containsIgnoreCase ("drill");
                 // drill passed dry, so drill built on a reference stays dry too unless asked
                 if (flag (a, "reverb", ! dryStyle || (referenceNote.isNotEmpty() && ! roomStyle.containsIgnoreCase ("drill"))))
                 {
                     struct Send { const char* role; double db; };
                     static const Send sends[] = { { "chords", -12.0 }, { "pad", -14.0 }, { "melody", -10.0 }, { "counter", -12.0 }, { "answer", -12.0 } };
                     juce::String bus; int sent = 0;
                     for (auto& sd : sends)
                         for (auto& tr : plan.tracks)
                             if (tr.role == sd.role)
                             {
                                 juce::var s (new juce::DynamicObject()); set (s, "track", tr.name); set (s, "level_db", sd.db);
                                 if (bus.isEmpty()) { set (s, "bus", "new"); set (s, "bus_name", "Room"); bus = "Room"; } else set (s, "bus", bus);
                                 run ("add_send", s); ++sent;
                             }
                     if (sent > 0)
                     {
                         { juce::var v (new juce::DynamicObject()); set (v, "track", bus); set (v, "action", "add"); run ("atrium_verb", v); }
                         { juce::var v (new juce::DynamicObject()); set (v, "track", bus); set (v, "action", "set"); set (v, "space", "Plate"); set (v, "decay", 1.5); set (v, "predelay", 20);
                           set (v, "low_cut", 300); set (v, "high_cut", 7000); set (v, "mix", 100); run ("atrium_verb", v); }
                         mixed.add ("Room: a plate on a bus (1.5 s), " + juce::String (sent) + " music parts sent to it, drums and 808 dry");
                     }
                 }
             }
             // 2.70.3 the lifts: a part that plays alone for a section (the keys and the tune of a ballad's intro and outro) is
             // carried up there, as an engineer rides it. Written last, as volume automation over the level the balance gave;
             // a fader move afterwards moves the whole curve (Session::setFaderDb).
             if (flag (a, "mix", true) && ! plan.lifts.empty())
             {
                 juce::StringArray rode;
                 for (auto& lf : plan.lifts)
                     for (auto* t : te::getAudioTracks (*session.edit))
                     {
                         if (t->getName() != lf.track || t->getVolumePlugin() == nullptr) continue;
                         const double base = Session::faderDb (*t), top = juce::jmin (6.0, base + lf.db), from = lf.bar + off, to = lf.bar + off + lf.bars;
                         auto& curve = t->getVolumePlugin()->volParam->getCurve(); auto* um = &session.edit->getUndoManager();
                         auto point = [&] (double bar, double db) { curve.addPoint (session.barToTime (bar), te::decibelsToVolumeFaderPosition ((float) db), 0.0f, um); };
                         if (lf.rampIn) { point (from, base); point (from + 1.0, top); } else { if (from > 1.01) point (from - 0.1, base); point (from, top); }
                         point (to - 0.1, top); point (to, base);
                         rode.addIfNotAlreadyThere (lf.track);
                         break;
                     }
                 if (! rode.isEmpty()) mixed.add ("Rides: " + rode.joinIntoString (" and ") + " carried up where they play alone (volume automation)");
             }
             if (ui.refresh) ui.refresh();
             juce::String out = (referenceNote.isNotEmpty() ? referenceNote + "\n" : juce::String()) + (record != nullptr ? "Atlas record: " + record->id + " (" + record->family + ", " + record->era + ")"
                                 + (record->researched ? "" : ", one of Squelchmoth's own earlier style cards") + "\n" : juce::String())
                              + Architect::describe (plan) + "\nWritten: tracks " + made.joinIntoString (", ") + ".";
             if (rackChannels > 0) out << "\nIn the Channel Rack: " << rackChannels << " channels, " << patternNames.size() << " patterns (" << patternNames.joinIntoString (", ")
                                       << "), placed on the timeline as linked pattern clips. Work on it there: rack (channels, steps, notes), pattern (select, clone, place, sync), beat_lab on a drum track. "
                                          "After changing a pattern's notes, pattern action sync pushes them to every place it is used.";
             if (drumMidiClips > 0) out << "\nDrums left as piano roll in " << drumMidiClips << " sections (" << drumWhyNot.joinIntoString ("; ").substring (0, 900) << ").";
             if (drumStepClips > 0) out << "\nDrums in the Beat Maker: " << drumStepClips << " of " << (drumStepClips + drumMidiClips) << " sections are step patterns, a row per drum sound (" << drumChains.joinIntoString ("; ")
                                        << ")" << (drumMidiClips > 0 ? "; the rest hold notes no step grid can place, so they stay piano roll" : "") << ". Edit them with beat_lab (clip picks the section) or double-click the clip.";
             if (! recordedUsed.isEmpty()) out << "\nRecorded instruments: " << recordedUsed.joinIntoString (", ") << " (the sampler Chrysalis 2, presets \"Recorded | ...\"; recorded false keeps the style's own synth sounds).";
             if (! mixed.isEmpty()) out << "\nMix chains: " << mixed.joinIntoString ("; ") << " (starting points: check the meters and adjust).";
             if (! problems.isEmpty()) out << "\nProblems: " << problems.joinIntoString ("; ");
             out << "\nNext: play it; " << (plan.fromReference ? "analyze_reference action compare to see the gaps against the reference; " : "analyze_mix to check levels; ")
                 << "then refine sounds, parts and the mix (target " << juce::String (plan.lufs, 0) << " LUFS at mastering). Another seed gives a different beat.";
             if (earReport.isNotEmpty()) out << "\n" << earReport;
             return ToolResult::ok (out);
         });
}
