#pragma once
// Squelchmoth - the Pro Tools edit commands, shared by the Edit window, the menus, the keyboard map
// and Claude's tools: Separate, Clear/Delete (with Shuffle gap closing), Cut/Copy/Paste, Duplicate,
// Repeat, Fade, Trim to selection, Nudge, Strip Silence, Consolidate, Normalise, Heal, Spot...

#include "EditState.h"
#include "RenderGuard.h"
#include <set>
#include "Signature.h"
#include "PluginCatalog.h"

/** 1.74: the play start marker (Dynamic Transport) is kept in the session itself, so it comes back when the session is opened. -1: none yet. */
inline double sqmPlayStart (Session& s) { return s.edit != nullptr ? (double) s.edit->state.getProperty ("sqmPlayStart", -1.0) : -1.0; }
inline void sqmSetPlayStart (Session& s, double seconds) { if (s.edit != nullptr) s.edit->state.setProperty ("sqmPlayStart", juce::jmax (0.0, seconds), nullptr); }

namespace EditOps
{
    using Clips = std::vector<te::Clip::Ptr>;

    //==========================================================================
    // Which tracks / clips does a command act on?
    inline juce::Array<te::AudioTrack*> targetTracks (Session& session, const TimelineState& st)
    {
        juce::Array<te::AudioTrack*> out;
        for (auto t : session.getTracks())
            if (st.isTrackSelected (t)) out.add (t);

        if (out.isEmpty())
            for (auto& c : st.selectedClips)
                if (auto at = dynamic_cast<te::AudioTrack*> (c->getClipTrack()))
                    out.addIfNotAlreadyThere (at);

        if (out.isEmpty() && st.selectedTrack != nullptr) out.add (st.selectedTrack);
        return out;
    }

    inline Clips clipsIn (te::AudioTrack& t, te::TimeRange r)
    {
        Clips out;
        for (auto c : t.getClips())
            if (c->getPosition().time.overlaps (r) && c->getPosition().getEnd() > r.getStart() && c->getPosition().getStart() < r.getEnd())
                out.push_back (c);
        return out;
    }

    inline te::SelectableList toList (const Clips& clips)
    {
        te::SelectableList l;
        for (auto& c : clips) if (c != nullptr) l.add (c.get());
        return l;
    }

    inline void tinyFades (te::Clip* c)
    {
        if (! Prefs::autoFadesOnEdits()) return;
        if (auto ac = dynamic_cast<te::AudioClipBase*> (c))
        {
            if (ac->getFadeIn() < te::TimeDuration::fromSeconds (0.002))  ac->setFadeIn  (te::TimeDuration::fromSeconds (0.004));
            if (ac->getFadeOut() < te::TimeDuration::fromSeconds (0.002)) ac->setFadeOut (te::TimeDuration::fromSeconds (0.004));
        }
    }

    /** Moves every clip on the track whose start is >= from by delta (Shuffle behaviour). */
    inline void shiftClipsAfter (te::AudioTrack& t, te::TimePosition from, te::TimeDuration delta, te::Clip* except = nullptr)
    {
        if (delta == te::TimeDuration()) return;
        auto clips = t.getClips();
        // move in an order that never makes clips overlap each other mid-operation
        if (delta > te::TimeDuration())
            for (int i = clips.size(); --i >= 0;) { auto c = clips[i]; if (c != except && c->getPosition().getStart() >= from - 0.0005s) c->setStart (c->getPosition().getStart() + delta, false, true); }
        else
            for (auto c : clips) if (c != except && c->getPosition().getStart() >= from - 0.0005s) c->setStart (juce::jmax (te::TimePosition(), c->getPosition().getStart() + delta), false, true);
    }

    /** Pro Tools: one clip sounds at a time on a track. 'top' (the clip just moved, pasted, trimmed, imported or
        recorded) covers whatever lies underneath it: those clips are trimmed, split around it, or removed. Undoable. */
    inline int resolveOverlaps (te::Clip& top)
    {
        auto t = dynamic_cast<te::ClipTrack*> (top.getClipTrack());
        if (t == nullptr || ! t->isAudioTrack()) return 0;
        const auto r = top.getPosition().time;
        if (r.getLength() <= te::TimeDuration()) return 0;
        juce::Array<te::Clip*> under;
        for (auto c : t->getClips())
            if (c != &top && c->getPosition().getStart() < r.getEnd() - 0.00001s && c->getPosition().getEnd() > r.getStart() + 0.00001s)
                under.add (c);
        for (auto c : under)
            for (auto piece : te::deleteRegion (*c, r))
                tinyFades (piece);
        return under.size();
    }

    inline int resolveOverlaps (const Clips& tops)
    {
        int n = 0;
        for (auto& c : tops) if (c != nullptr && c->getClipTrack() != nullptr) n += resolveOverlaps (*c);
        return n;
    }

    //==========================================================================
    /** Separate (Cmd+E): at the Edit selection's edges on the selected tracks, or at the playhead. */
    inline int separate (Session& session, TimelineState& st)
    {
        if (session.edit == nullptr) return 0;
        int n = 0;
        auto& e = *session.edit;

        auto splitAt = [&] (te::AudioTrack& t, te::TimePosition at)
        {
            for (auto c : t.getClips())
                if (c->getPosition().getStart() + 0.001s < at && c->getPosition().getEnd() - 0.001s > at)
                {
                    te::Clip::Ptr keep (c);
                    auto newClip = t.splitClip (*c, at);
                    if (newClip != nullptr) { tinyFades (c); tinyFades (newClip); ++n; }
                }
        };

        if (st.timeSelection && st.timeSelection->getLength() > te::TimeDuration::fromSeconds (0.001))
        {
            for (auto t : targetTracks (session, st))
            {
                splitAt (*t, st.timeSelection->getStart());
                splitAt (*t, st.timeSelection->getEnd());
            }
            // select the pieces inside the range
            st.deselectClips();
            for (auto t : targetTracks (session, st))
                for (auto& c : clipsIn (*t, *st.timeSelection))
                    if (c->getPosition().getStart() >= st.timeSelection->getStart() - 0.002s && c->getPosition().getEnd() <= st.timeSelection->getEnd() + 0.002s)
                        st.selectClip (c, true);
        }
        else
        {
            auto at = e.getTransport().getPosition();
            Clips targets = st.selectedClips;
            if (targets.empty())
                for (auto t : targetTracks (session, st)) for (auto& c : clipsIn (*t, { at, at + 0.001s })) targets.push_back (c);
            for (auto& c : targets)
                if (auto t = dynamic_cast<te::ClipTrack*> (c->getClipTrack()))
                    if (c->getPosition().getStart() + 0.001s < at && c->getPosition().getEnd() - 0.001s > at)
                    {
                        auto nc = t->splitClip (*c, at);
                        if (nc) { tinyFades (c.get()); tinyFades (nc); ++n; }
                    }
        }
        return n;
    }

    /** Clear (Delete/Backspace with the Selector) / Delete with the Grabber. In Shuffle mode the gap closes. */
    inline int deleteSelection (Session& session, TimelineState& st, bool forceCloseGap = false)
    {
        if (session.edit == nullptr) return 0;
        bool closeGap = forceCloseGap || st.editMode == EditMode::shuffle;
        int n = 0;

        if (st.timeSelection && st.timeSelection->getLength() > te::TimeDuration::fromSeconds (0.001))
        {
            auto range = *st.timeSelection;
            for (auto t : targetTracks (session, st))
            {
                auto before = t->getClips().size();
                t->deleteRegion (range, nullptr);
                n += juce::jmax (0, before - t->getClips().size()) + 1;
                if (closeGap) shiftClipsAfter (*t, range.getEnd(), -range.getLength());
            }
            if (closeGap) st.timeSelection = te::TimeRange (range.getStart(), range.getStart());
            st.deselectClips();
            return n;
        }

        auto clips = st.selectedClips;
        st.deselectClips();
        for (auto& c : clips)
        {
            if (c == nullptr || c->getClipTrack() == nullptr) continue;
            auto t = dynamic_cast<te::AudioTrack*> (c->getClipTrack());
            auto pos = c->getPosition();
            c->removeFromParent();
            ++n;
            if (closeGap && t != nullptr) shiftClipsAfter (*t, pos.getEnd(), -pos.getLength());
        }
        return n;
    }

    //==========================================================================
    inline bool canPaste (Session& session)
    {
        return session.edit != nullptr && te::Clipboard::getInstance()->getContentWithType<te::Clipboard::Clips>() != nullptr;
    }

    inline bool copy (Session& session, TimelineState& st)
    {
        if (session.edit == nullptr) return false;
        auto content = std::make_unique<te::Clipboard::Clips>();
        Clips clips = st.selectedClips;
        te::TimeRange range;

        if (st.timeSelection && st.timeSelection->getLength() > 0.001s)
        {
            clips.clear();
            range = *st.timeSelection;
            for (auto t : targetTracks (session, st))
                for (auto& c : clipsIn (*t, range)) clips.push_back (c);
        }
        else if (! clips.empty())
        {
            range = clips.front()->getPosition().time;
            for (auto& c : clips) range = range.getUnionWith (c->getPosition().time);
        }

        if (clips.empty()) return false;
        content->addSelectedClips (toList (clips), range, te::Clipboard::Clips::AutomationLocked::no);
        te::Clipboard::getInstance()->setContent (std::move (content));
        return true;
    }

    inline bool cut (Session& session, TimelineState& st)
    {
        if (! copy (session, st)) return false;
        deleteSelection (session, st);
        return true;
    }

    inline bool paste (Session& session, TimelineState& st)
    {
        if (session.edit == nullptr) return false;
        auto& e = *session.edit;
        auto content = te::Clipboard::getInstance()->getContentWithType<te::Clipboard::Clips>();
        if (content == nullptr || content->clips.empty()) return false;

        te::Track::Ptr target;
        auto tracks = targetTracks (session, st);
        if (! tracks.isEmpty()) target = tracks.getFirst();
        else if (! session.getTracks().isEmpty()) target = session.getTracks().getFirst();
        if (target == nullptr) return false;

        auto at = st.timeSelection ? st.timeSelection->getStart() : e.getTransport().getPosition();
        te::EditInsertPoint ip (e);
        te::Clipboard::ContentType::EditPastingOptions opts (e, ip, nullptr);
        opts.startTrack = target;
        opts.startTime = at;
        opts.silent = true;

        if (st.editMode == EditMode::shuffle)
        {
            te::TimeDuration len;
            for (auto& ci : content->clips)
            {
                auto s = te::TimePosition::fromSeconds ((double) ci.state[te::IDs::start]);
                auto l = te::TimeDuration::fromSeconds ((double) ci.state[te::IDs::length]);
                len = juce::jmax (len, (s + l) - te::TimePosition());
            }
            if (auto at2 = dynamic_cast<te::AudioTrack*> (target.get()))
                shiftClipsAfter (*at2, at, len);
        }

        return content->pasteIntoEdit (opts);
    }

    //==========================================================================
    /** Duplicate (Cmd+D): copies the selection to immediately after itself. */
    inline int duplicate (Session& session, TimelineState& st, int times = 1)
    {
        if (session.edit == nullptr) return 0;
        int n = 0;

        if (st.timeSelection && st.timeSelection->getLength() > 0.001s)
        {
            auto range = *st.timeSelection;
            if (! copy (session, st)) return 0;
            auto content = te::Clipboard::getInstance()->getContentWithType<te::Clipboard::Clips>();
            for (int i = 0; i < times; ++i)
            {
                auto at = range.getEnd() + range.getLength() * (double) i;
                for (auto t : targetTracks (session, st))
                {
                    te::EditInsertPoint ip (*session.edit);
                    te::Clipboard::ContentType::EditPastingOptions opts (*session.edit, ip, nullptr);
                    opts.startTrack = t; opts.startTime = at; opts.silent = true;
                    // paste only this track's clips: rebuild a per-track clipboard
                    te::Clipboard::Clips one;
                    for (auto& c : clipsIn (*t, range)) { auto sl = toList ({ c }); one.addSelectedClips (sl, range, te::Clipboard::Clips::AutomationLocked::no); }
                    if (! one.clips.empty() && one.pasteIntoEdit (opts)) ++n;
                }
            }
            st.timeSelection = te::TimeRange (range.getEnd(), range.getEnd() + range.getLength() * (double) times);
            return n;
        }

        Clips newSel;
        for (auto& c : st.selectedClips)
        {
            if (auto t = dynamic_cast<te::ClipTrack*> (c->getClipTrack()))
            {
                auto at = c->getPosition().getEnd();
                if (st.editMode == EditMode::shuffle)
                    if (auto at2 = dynamic_cast<te::AudioTrack*> (t)) shiftClipsAfter (*at2, at, c->getPosition().getLength() * (double) times, c.get());
                for (int i = 0; i < times; ++i)
                {
                    auto stt = c->state.createCopy();
                    te::EditItemID::remapIDs (stt, nullptr, c->edit);
                    if (auto nc = t->insertClipWithState (stt))
                    {
                        nc->setStart (at + c->getPosition().getLength() * (double) i, false, true);
                        newSel.push_back (nc);
                        ++n;
                    }
                }
            }
        }
        if (! newSel.empty()) { st.deselectClips(); for (auto& c : newSel) st.selectClip (c, true); }
        return n;
    }

    //==========================================================================
    /** Hidden audio available beyond a clip's edges (Pro Tools "handles"), in seconds. Zero for stretched clips. */
    inline double handleAfter (te::AudioClipBase& c)
    {
        if (c.getAutoTempo() || std::abs (c.getSpeedRatio() - 1.0) > 1.0e-6) return 0.0;
        const double src = c.getSourceLength().inSeconds();
        return juce::jmax (0.0, src - (c.getPosition().getOffset().inSeconds() + c.getPosition().getLength().inSeconds()));
    }
    inline double handleBefore (te::AudioClipBase& c)
    {
        if (c.getAutoTempo() || std::abs (c.getSpeedRatio() - 1.0) > 1.0e-6) return 0.0;
        return juce::jmax (0.0, c.getPosition().getOffset().inSeconds());
    }

    /** Equal-power crossfade across the junction of two butting clips (Pro Tools "centred" crossfade). The clips are
        extended into each other using their hidden audio; without handles it falls back to a dip (fade out + fade in).
        Returns the crossfade length in seconds (0 = nothing done). */
    inline double crossfade (te::AudioClipBase& left, te::AudioClipBase& right, te::TimeRange range)
    {
        const auto junction = left.getPosition().getEnd();
        if (std::abs ((right.getPosition().getStart() - junction).inSeconds()) > 0.002) return 0.0;
        const double J = junction.inSeconds();
        const double wantAfter = juce::jlimit (0.0, right.getPosition().getLength().inSeconds() * 0.95, range.getEnd().inSeconds() - J);
        const double wantBefore = juce::jlimit (0.0, left.getPosition().getLength().inSeconds() * 0.95, J - range.getStart().inSeconds());
        const double extL = juce::jmin (wantAfter, handleAfter (left));     // left clip plays on into the right one
        const double extR = juce::jmin (wantBefore, handleBefore (right));  // right clip starts earlier under the left one
        const auto curve = te::AudioFadeCurve::convex;                        // equal power: no level dip for unrelated audio
        left.setFadeOutType (curve); right.setFadeInType (curve);
        if (extL + extR > 0.0005)
        {
            if (extL > 0) left.setEnd (te::TimePosition::fromSeconds (J + extL), true);
            if (extR > 0) right.setStart (te::TimePosition::fromSeconds (J - extR), true, false);
            const auto len = te::TimeDuration::fromSeconds (extL + extR);
            left.setFadeOut (len);
            right.setFadeIn (len);
            return extL + extR;
        }
        // no handles: fade each clip down to / up from the junction
        if (wantBefore > 0.0005) left.setFadeOut (te::TimeDuration::fromSeconds (wantBefore));
        if (wantAfter > 0.0005) right.setFadeIn (te::TimeDuration::fromSeconds (wantAfter));
        return wantBefore + wantAfter;
    }

    /** Crossfades every pair of butting clips whose junction lies inside the range on the given tracks. */
    inline int crossfadeJunctions (const juce::Array<te::AudioTrack*>& tracks, te::TimeRange r)
    {
        int n = 0;
        for (auto t : tracks)
        {
            auto clips = t->getClips();
            for (auto a : clips)
                for (auto b : clips)
                {
                    if (a == b) continue;
                    auto la = dynamic_cast<te::AudioClipBase*> (a), rb = dynamic_cast<te::AudioClipBase*> (b);
                    if (la == nullptr || rb == nullptr) continue;
                    const auto j = la->getPosition().getEnd();
                    if (std::abs ((rb->getPosition().getStart() - j).inSeconds()) > 0.002) continue;
                    if (j <= r.getStart() || j >= r.getEnd()) continue;
                    if (crossfade (*la, *rb, r) > 0) ++n;
                }
        }
        return n;
    }

    /** Fade (Cmd+F): fades the selected clips' edges inside the Edit selection; or sets default fades. */
    inline int fade (Session& session, TimelineState& st, double lengthSecs = -1.0)
    {
        int n = 0;
        // a selection across the boundary of two butting clips makes a crossfade (Pro Tools)
        if (st.timeSelection && st.timeSelection->getLength() > 0.001s)
        {
            juce::Array<te::AudioTrack*> ts;
            for (auto t : targetTracks (session, st)) ts.add (t);
            n = crossfadeJunctions (ts, *st.timeSelection);
            if (n > 0) return n;
        }
        auto shape = Prefs::fadeShape();
        auto type = shape == "s-curve" ? te::AudioFadeCurve::sCurve : (shape == "convex" ? te::AudioFadeCurve::convex : (shape == "concave" ? te::AudioFadeCurve::concave : te::AudioFadeCurve::linear));

        Clips targets = st.selectedClips;
        if (targets.empty() && st.timeSelection)
            for (auto t : targetTracks (session, st)) for (auto& c : clipsIn (*t, *st.timeSelection)) targets.push_back (c);

        for (auto& c : targets)
        {
            auto ac = dynamic_cast<te::AudioClipBase*> (c.get());
            if (ac == nullptr) continue;
            auto pos = ac->getPosition();
            ac->setFadeInType (type); ac->setFadeOutType (type);

            if (st.timeSelection && st.timeSelection->getLength() > 0.001s)
            {
                auto r = *st.timeSelection;
                bool touchesStart = r.getStart() <= pos.getStart() + 0.002s && r.getEnd() > pos.getStart();
                bool touchesEnd   = r.getEnd() >= pos.getEnd() - 0.002s && r.getStart() < pos.getEnd();
                if (touchesStart && ! touchesEnd)      ac->setFadeIn  (juce::jmin (pos.getLength(), r.getEnd() - pos.getStart()));
                else if (touchesEnd && ! touchesStart) ac->setFadeOut (juce::jmin (pos.getLength(), pos.getEnd() - r.getStart()));
                else if (touchesStart && touchesEnd)
                {
                    auto half = pos.getLength() * 0.5;
                    ac->setFadeIn (juce::jmin (half, te::TimeDuration::fromSeconds (lengthSecs > 0 ? lengthSecs : Prefs::fadeCommandLength())));
                    ac->setFadeOut (juce::jmin (half, te::TimeDuration::fromSeconds (lengthSecs > 0 ? lengthSecs : Prefs::fadeCommandLength())));
                }
                else continue;
            }
            else
            {
                auto len = te::TimeDuration::fromSeconds (lengthSecs > 0 ? lengthSecs : Prefs::fadeCommandLength());
                ac->setFadeIn (juce::jmin (pos.getLength() * 0.5, len));
                ac->setFadeOut (juce::jmin (pos.getLength() * 0.5, len));
            }
            ++n;
        }
        return n;
    }

    /** Trim clip(s) to the Edit selection (Cmd+T). */
    inline int trimToSelection (Session& session, TimelineState& st)
    {
        if (! st.timeSelection || st.timeSelection->getLength() < 0.001s) return 0;
        int n = 0;
        auto r = *st.timeSelection;
        for (auto t : targetTracks (session, st))
            for (auto& c : clipsIn (*t, r))
            {
                auto pos = c->getPosition();
                auto ns = juce::jmax (pos.getStart(), r.getStart());
                auto ne = juce::jmin (pos.getEnd(), r.getEnd());
                if (ne <= ns) continue;
                auto offsetShift = ns - pos.getStart();
                c->setPosition ({ { ns, ne }, pos.offset + offsetShift });
                ++n;
            }
        return n;
    }

    /** Trim start/end of the selected clips to the playhead (Opt+Shift+7 / 8 in Pro Tools; A / S keys). */
    inline int trimToPlayhead (Session& session, TimelineState& st, bool trimStart)
    {
        if (session.edit == nullptr) return 0;
        auto at = session.edit->getTransport().getPosition();
        int n = 0;
        for (auto& c : st.selectedClips)
        {
            auto pos = c->getPosition();
            if (at <= pos.getStart() || at >= pos.getEnd()) continue;
            if (trimStart) c->setPosition ({ { at, pos.getEnd() }, pos.offset + (at - pos.getStart()) });
            else           c->setEnd (at, true);
            ++n;
        }
        return n;
    }

    //==========================================================================
    /** Nudge the selection by the nudge value (+ / - keys, or , and . for one grid). */
    inline int nudge (Session& session, TimelineState& st, int direction, bool byGrid = false)
    {
        if (session.edit == nullptr) return 0;
        auto& e = *session.edit;
        auto at = st.timeSelection ? st.timeSelection->getStart().inSeconds() : (st.selectedClip ? st.selectedClip->getPosition().getStart().inSeconds() : e.getTransport().getPosition().inSeconds());
        auto step = byGrid ? st.gridSeconds (e, at) : st.nudgeSeconds (e, at);
        auto delta = te::TimeDuration::fromSeconds (step * direction);
        int n = 0;

        if (! st.selectedClips.empty())
        {
            for (auto& c : st.selectedClips)
            {
                auto ns = juce::jmax (te::TimePosition(), c->getPosition().getStart() + delta);
                c->setStart (ns, false, true);
                ++n;
            }
        }
        if (st.timeSelection)
        {
            auto s = juce::jmax (te::TimePosition(), st.timeSelection->getStart() + delta);
            st.timeSelection = te::TimeRange (s, s + st.timeSelection->getLength());
            ++n;
        }
        if (n == 0)
            e.getTransport().setPosition (juce::jmax (te::TimePosition(), e.getTransport().getPosition() + delta));
        return n;
    }

    //==========================================================================
    /** Strip Silence (Cmd+U): splits the selected audio clips at silent regions and removes them. */
    inline int stripSilence (Session& session, TimelineState& st, double thresholdDb = -1000, double minLenSecs = -1, double padSecs = -1)
    {
        if (session.edit == nullptr) return 0;
        if (thresholdDb <= -999) thresholdDb = Prefs::stripSilenceThreshold();
        if (minLenSecs < 0) minLenSecs = Prefs::stripSilenceMinLength();
        if (padSecs < 0) padSecs = Prefs::stripSilencePad();
        auto thresh = juce::Decibels::decibelsToGain ((float) thresholdDb);

        Clips targets = st.selectedClips;
        if (targets.empty() && st.timeSelection)
            for (auto t : targetTracks (session, st)) for (auto& c : clipsIn (*t, *st.timeSelection)) targets.push_back (c);

        int removed = 0;
        Clips newSelection;
        for (auto& cp : targets)
        {
            auto wc = dynamic_cast<te::WaveAudioClip*> (cp.get());
            if (wc == nullptr) continue;
            auto track = dynamic_cast<te::ClipTrack*> (wc->getClipTrack());
            if (track == nullptr) continue;

            te::AudioFile af (wc->getPlaybackFile());
            auto reader = std::unique_ptr<juce::AudioFormatReader> (session.getEngine().getAudioFileFormatManager().readFormatManager.createReaderFor (af.getFile()));
            if (reader == nullptr) continue;

            auto sr = reader->sampleRate;
            auto pos = wc->getPosition();
            auto speed = wc->getSpeedRatio();
            // analyse in 10 ms windows across the part of the file that the clip plays
            auto fileStart = (juce::int64) (pos.getOffset().inSeconds() * speed * sr);
            auto fileLen   = (juce::int64) (pos.getLength().inSeconds() * speed * sr);
            fileLen = juce::jmin (fileLen, (juce::int64) reader->lengthInSamples - fileStart);
            if (fileLen <= 0) continue;

            const int win = (int) (sr * 0.01);
            juce::AudioBuffer<float> buf ((int) reader->numChannels, win);
            std::vector<bool> loud;
            for (juce::int64 p = 0; p < fileLen; p += win)
            {
                auto n = (int) juce::jmin ((juce::int64) win, fileLen - p);
                reader->read (&buf, 0, n, fileStart + p, true, true);
                float peak = 0;
                for (int ch = 0; ch < buf.getNumChannels(); ++ch) peak = juce::jmax (peak, buf.getMagnitude (ch, 0, n));
                loud.push_back (peak >= thresh);
            }

            // build regions of sound (in clip-relative seconds)
            struct Region { double start, end; };
            std::vector<Region> regions;
            for (size_t i = 0; i < loud.size(); ++i)
                if (loud[i])
                {
                    double s = (double) i * 0.01 / speed;
                    size_t j = i;
                    while (j < loud.size() && loud[j]) ++j;
                    double e2 = (double) j * 0.01 / speed;
                    if (! regions.empty() && s - regions.back().end < minLenSecs) regions.back().end = e2;
                    else regions.push_back ({ s, e2 });
                    i = j;
                }
            // drop regions shorter than the minimum, pad the rest
            std::vector<Region> keep;
            for (auto& r : regions)
                if (r.end - r.start >= minLenSecs * 0.5)
                    keep.push_back ({ juce::jmax (0.0, r.start - padSecs), juce::jmin (pos.getLength().inSeconds(), r.end + padSecs) });
            if (keep.empty() || (keep.size() == 1 && keep[0].start <= 0.001 && keep[0].end >= pos.getLength().inSeconds() - 0.001)) continue;

            auto original = wc->state.createCopy();
            auto trackPtr = track;
            wc->removeFromParent();
            ++removed;
            for (auto& r : keep)
            {
                auto stt = original.createCopy();
                te::EditItemID::remapIDs (stt, nullptr, *session.edit);
                if (auto nc = trackPtr->insertClipWithState (stt))
                {
                    auto s = pos.getStart() + te::TimeDuration::fromSeconds (r.start);
                    auto e2 = pos.getStart() + te::TimeDuration::fromSeconds (r.end);
                    nc->setPosition ({ { s, e2 }, pos.offset + te::TimeDuration::fromSeconds (r.start) });
                    tinyFades (nc);
                    newSelection.push_back (nc);
                }
            }
        }
        if (! newSelection.empty()) { st.deselectClips(); for (auto& c : newSelection) st.selectClip (c, true); }
        return removed;
    }

    //==========================================================================
    /** Consolidate (Opt+Shift+3): renders the selected range of each target track to one new clip. */
    inline int consolidate (Session& session, TimelineState& st, juce::String& error)
    {
        if (session.edit == nullptr) return 0;
        auto& e = *session.edit;
        std::optional<te::TimeRange> range = st.timeSelection;
        if ((! range || range->getLength() < 0.001s) && ! st.selectedClips.empty())
        {
            range = st.selectedClips.front()->getPosition().time;
            for (auto& c : st.selectedClips) range = range->getUnionWith (c->getPosition().time);
        }
        if (! range || range->getLength() < 0.001s) { error = "Select a time range or some clips first."; return 0; }

        int n = 0;
        auto dir = session.getFile().getParentDirectory().getChildFile (session.getFile().getFileNameWithoutExtension() + " Audio");
        dir.createDirectory();

        for (auto t : targetTracks (session, st))
        {
            auto clips = clipsIn (*t, *range);
            if (clips.empty()) continue;

            te::Renderer::Parameters p (e);
            p.destFile = dir.getNonexistentChildFile (juce::File::createLegalFileName (t->getName() + " consolidated"), ".wav", false);
            p.audioFormat = session.getEngine().getAudioFileFormatManager().getWavFormat();
            p.bitDepth = 24;
            p.sampleRateForAudio = session.getEngine().getDeviceManager().getSampleRate();
            p.time = *range;
            p.usePlugins = false;        // clip content only, like Pro Tools: the track inserts stay live
            p.useMasterPlugins = false;
            p.canRenderInMono = false;
            p.tracksToDo = te::toBitSet (juce::Array<te::Track*> { t });

            auto f = SqRender::renderToFile ("Consolidate", p);
            if (! f.existsAsFile()) { error = SqRender::lastProblem().isNotEmpty() ? SqRender::lastProblem() : "Render failed on " + t->getName(); continue; }

            t->deleteRegion (*range, nullptr);
            if (auto nc = t->insertWaveClip (t->getName() + " consolidated", f, { *range, {} }, false))
            {
                st.deselectClips();
                st.selectClip (nc, true);
                ++n;
            }
        }
        return n;
    }

    //==========================================================================
    /** Heal Separation (Cmd+H): rejoins adjacent pieces of the same source file. */
    //==========================================================================
    // 1.62 comping. A clip remembers its takes as a list of audio files (take 1 is the audio it was made with; loop
    // recording's takes are read from the engine when it has them). Comping is done with ordinary clips: the stretch
    // chosen is cut out of the clip and plays the same moment of another take's file. So a comp can be seen, trimmed
    // and crossfaded like anything else on the track, and Undo takes each choice back.

    inline juce::StringArray takeFiles (te::WaveAudioClip& wc)
    {
        juce::StringArray files;
        files.addLines (wc.state.getProperty ("sqmTakes").toString());
        files.removeEmptyStrings();
        if (files.isEmpty() && wc.hasAnyTakes())
            for (auto& ref : wc.getTakes())
            {
                juce::File f;
                if (auto item = wc.edit.engine.getProjectManager().getProjectItem (ref)) f = item->getSourceFile();
                if (! f.existsAsFile()) f = te::SourceFileReference::findFileFromString (wc.edit, ref.toString());
                if (f.existsAsFile()) files.add (f.getFullPathName());
            }
        return files;
    }

    /** Adds a file as another take of this clip. Returns how many takes it has now. */
    inline int addTakeFile (te::WaveAudioClip& wc, const juce::File& f)
    {
        auto files = takeFiles (wc);
        if (files.isEmpty()) files.add (wc.getOriginalFile().getFullPathName());
        files.add (f.getFullPathName());
        auto* um = &wc.edit.getUndoManager();
        wc.state.setProperty ("sqmTakes", files.joinIntoString ("\n"), um);
        if (! wc.state.hasProperty ("sqmTake")) wc.state.setProperty ("sqmTake", 0, um);
        return files.size();
    }

    /** Which take a clip is playing (0-based), by its remembered number or by matching its file. -1: unknown. */
    inline int takeOf (te::WaveAudioClip& wc)
    {
        auto files = takeFiles (wc);
        if (files.isEmpty()) return -1;
        if (wc.state.hasProperty ("sqmTake")) return juce::jlimit (0, files.size() - 1, (int) wc.state.getProperty ("sqmTake"));
        return files.indexOf (wc.getOriginalFile().getFullPathName());
    }

    inline std::vector<te::WaveAudioClip*> takeClipsOn (te::AudioTrack& t)
    {
        std::vector<te::WaveAudioClip*> out;
        for (auto c : t.getClips()) if (auto wc = dynamic_cast<te::WaveAudioClip*> (c)) if (! takeFiles (*wc).isEmpty()) out.push_back (wc);
        std::sort (out.begin(), out.end(), [] (auto x, auto y) { return x->getPosition().getStart() < y->getPosition().getStart(); });
        return out;
    }

    /** The track's take clips as "0.000-0.500 s take 1, 0.500-1.000 s take 2, ...". */
    inline juce::String compDescribe (te::AudioTrack& t)
    {
        juce::StringArray parts;
        for (auto wc : takeClipsOn (t))
            parts.add (juce::String (wc->getPosition().getStart().inSeconds(), 3) + "-" + juce::String (wc->getPosition().getEnd().inSeconds(), 3) + " s take " + juce::String (takeOf (*wc) + 1));
        return parts.joinIntoString (", ");
    }

    /** A stretch of the timeline plays take (0-based) on this track. Returns an error text, or empty. */
    inline juce::String compUseTake (te::AudioTrack& t, int take, te::TimeRange range)
    {
        auto clips = takeClipsOn (t);
        if (clips.empty()) return "No clip with takes on this track";
        if (range.getLength() < 0.001s) return "The selection is empty";
        int changed = 0; juce::String err;
        for (auto wc : clips)
        {
            if (! wc->getPosition().time.overlaps (range)) continue;
            auto files = takeFiles (*wc);
            if (take < 0 || take >= files.size()) { err = "Take " + juce::String (take + 1) + " does not exist (this clip has " + juce::String (files.size()) + ")"; continue; }
            juce::File f (files[take]);
            if (! f.existsAsFile()) { err = "Take " + juce::String (take + 1) + "'s file is missing: " + f.getFullPathName(); continue; }
            te::Clip::Ptr piece (wc);
            if (range.getStart() > wc->getPosition().getStart() + 0.0005s) piece = t.splitClip (*wc, range.getStart());     // the part from the selection start on
            if (piece == nullptr) continue;
            if (range.getEnd() < piece->getPosition().getEnd() - 0.0005s) t.splitClip (*piece, range.getEnd());              // what follows the selection stays as it was
            if (auto pw = dynamic_cast<te::WaveAudioClip*> (piece.get()))
            {
                auto* um = &pw->edit.getUndoManager();
                if (pw->state.getProperty ("sqmTakes").toString().isEmpty()) pw->state.setProperty ("sqmTakes", files.joinIntoString ("\n"), um);
                pw->getSourceFileReference().setToFile (f, te::SourceFileReference::PathStyle::chooseBest, true);
                pw->state.setProperty ("sqmTake", take, um);
                pw->changed(); ++changed;
            }
        }
        if (changed == 0) return err.isNotEmpty() ? err : juce::String ("No clip with takes under the selection");
        // neighbours that now play the same take, lined up the same way, become one clip again
        auto now = takeClipsOn (t);
        for (size_t i = 0; i + 1 < now.size(); ++i)
        {
            auto x = now[i], y = now[i + 1]; const auto px = x->getPosition(), py = y->getPosition();
            if (takeOf (*x) != takeOf (*y) || std::abs ((py.getStart() - px.getEnd()).inSeconds()) > 0.002) continue;
            if (std::abs ((px.getStart().inSeconds() - px.getOffset().inSeconds()) - (py.getStart().inSeconds() - py.getOffset().inSeconds())) > 0.002) continue;
            if (x->getFadeOut() > 0.0005s || y->getFadeIn() > 0.0005s) continue;
            x->setEnd (py.getEnd(), true); y->removeFromParent(); now.erase (now.begin() + (long) i + 1); --i;
        }
        return {};
    }

    /** The whole clip plays a take (1.63: used everywhere a take is chosen - the engine's own switch drops takes
        whose files it cannot find in a project database, which Squelchmoth sessions do not have). */
    inline juce::String selectTake (te::WaveAudioClip& wc, int take)
    {
        auto t = dynamic_cast<te::AudioTrack*> (wc.getClipTrack());
        return t != nullptr ? compUseTake (*t, take, wc.getPosition().time) : juce::String ("The clip is not on an audio track");
    }

    /** Every take laid out on its own muted track under this one, so they can be seen and heard side by side.
        Returns how many tracks were made. */
    inline int expandTakesToTracks (te::AudioTrack& t)
    {
        auto clips = takeClipsOn (t);
        if (clips.empty()) return 0;
        const int n = takeFiles (*clips.front()).size(); int made = 0; te::Track* after = &t;
        for (int i = 0; i < n; ++i)
        {
            auto stt = t.state.createCopy();
            te::EditItemID::remapIDs (stt, nullptr, t.edit);
            stt.setProperty (te::IDs::name, t.getName() + " take " + juce::String (i + 1), nullptr);
            auto nt = t.edit.insertTrack (te::TrackInsertPoint (t.getParentFolderTrack(), after), stt, nullptr);
            if (auto at = dynamic_cast<te::AudioTrack*> (nt.get()))
            {
                compUseTake (*at, i, te::TimeRange (te::TimePosition(), te::TimePosition::fromSeconds (1.0e6)));
                at->setMute (true); after = at; ++made;
            }
        }
        return made;
    }

    /** Forgets the other takes: every take clip on the track keeps only what it plays now (the files stay on disk). */
    inline int keepCurrentTakesOnly (te::AudioTrack& t)
    {
        int n = 0;
        for (auto wc : takeClipsOn (t))
        {
            auto* um = &wc->edit.getUndoManager();
            wc->state.removeProperty ("sqmTakes", um); wc->state.removeProperty ("sqmTake", um);
            if (wc->hasAnyTakes()) wc->clearTakes();
            ++n;
        }
        return n;
    }

    /** The take playing at a timeline time on a track (0-based; -1 none). */
    inline int compTakeAt (te::AudioTrack& t, double seconds)
    {
        for (auto wc : takeClipsOn (t)) if (wc->getPosition().time.contains (te::TimePosition::fromSeconds (seconds))) return takeOf (*wc);
        return -1;
    }

    /** Cmd+Shift+Up / Down: the Edit selection plays the previous / next take. Returns what happened. */
    inline juce::String compCycle (Session& session, TimelineState& st, int direction)
    {
        if (! st.timeSelection || st.timeSelection->getLength() < 0.001s) return "Make a time selection over the part to change";
        juce::StringArray said;
        for (auto t : targetTracks (session, st))
        {
            auto clips = takeClipsOn (*t);
            if (clips.empty()) continue;
            const int n = takeFiles (*clips.front()).size(); if (n < 2) continue;
            const int now = compTakeAt (*t, st.timeSelection->getStart().inSeconds() + 0.001), next = ((juce::jmax (0, now) + direction) % n + n) % n;
            auto err = compUseTake (*t, next, *st.timeSelection);
            said.add (err.isNotEmpty() ? err : t->getName() + ": take " + juce::String (next + 1));
        }
        return said.isEmpty() ? juce::String ("No clip with takes under the selection") : said.joinIntoString ("; ");
    }

    /** Edit > Fades > Batch Fades (1.61): on the selected clips (or every clip in the time selection) - a fade in at each
        free start, a fade out at each free end, and a crossfade of the same length centred on every join where two of
        them butt. Lengths in milliseconds; each part can be left out. Returns fades + crossfades made. */
    inline int batchFades (Session& session, TimelineState& st, double lengthMs = 10.0, bool fadeIns = true, bool fadeOuts = true, bool crossfades = true)
    {
        Clips targets = st.selectedClips;
        if (targets.empty() && st.timeSelection)
            for (auto t : targetTracks (session, st)) for (auto& c : clipsIn (*t, *st.timeSelection)) targets.push_back (c);
        const double len = juce::jlimit (0.001, 10.0, lengthMs / 1000.0);
        auto shape = Prefs::fadeShape();
        auto type = shape == "s-curve" ? te::AudioFadeCurve::sCurve : (shape == "convex" ? te::AudioFadeCurve::convex : (shape == "concave" ? te::AudioFadeCurve::concave : te::AudioFadeCurve::linear));
        std::vector<te::AudioClipBase*> clips;
        for (auto& c : targets) if (auto ac = dynamic_cast<te::AudioClipBase*> (c.get())) clips.push_back (ac);
        std::sort (clips.begin(), clips.end(), [] (auto a, auto b) { return a->getPosition().getStart() < b->getPosition().getStart(); });
        std::set<te::AudioClipBase*> joinedAtStart, joinedAtEnd;
        int n = 0;
        for (auto a : clips)
            for (auto b : clips)
            {
                if (a == b || a->getClipTrack() != b->getClipTrack()) continue;
                const auto j = a->getPosition().getEnd();
                if (std::abs ((b->getPosition().getStart() - j).inSeconds()) > 0.002) continue;
                joinedAtEnd.insert (a); joinedAtStart.insert (b);
                if (crossfades && crossfade (*a, *b, te::TimeRange (j - te::TimeDuration::fromSeconds (0.5 * len), j + te::TimeDuration::fromSeconds (0.5 * len))) > 0) ++n;
            }
        for (auto c : clips)
        {
            const double most = 0.45 * c->getPosition().getLength().inSeconds();
            if (fadeIns && ! joinedAtStart.count (c))  { c->setFadeInType (type);  c->setFadeIn (te::TimeDuration::fromSeconds (juce::jmin (len, most)));  ++n; }
            if (fadeOuts && ! joinedAtEnd.count (c))   { c->setFadeOutType (type); c->setFadeOut (te::TimeDuration::fromSeconds (juce::jmin (len, most))); ++n; }
        }
        return n;
    }

    /** Edit > Automation > Thin (1.61): removes automation points that barely change the line, on the selected tracks,
        inside the time selection (or everywhere). strength 0 light, 1 medium, 2 heavy (the engine's own three steps:
        points closer than 30 / 50 / 80 ms and 0.4 / 3 / 6 % of the range). Returns points removed. */
    inline int thinAutomation (Session& session, TimelineState& st, int strength, int* curvesTouched = nullptr)
    {
        if (session.edit == nullptr) return 0;
        const auto range = st.timeSelection && st.timeSelection->getLength() > 0.001s ? *st.timeSelection : te::TimeRange (te::TimePosition(), te::TimePosition::fromSeconds (1.0e6));
        int removed = 0, touched = 0;
        for (auto t : session.getRows())
            if (st.isTrackSelected (t))
                for (auto p : t->getAllAutomatableParams())
                {
                    auto& curve = p->getCurve();
                    if (curve.getNumPoints() < 3) continue;
                    const int r = te::simplify (curve, juce::jlimit (0, 2, strength), range, p->getValueRange(), &session.edit->getUndoManager());
                    if (r > 0) { removed += r; ++touched; }
                }
        if (curvesTouched != nullptr) *curvesTouched = touched;
        return removed;
    }

    /** Clip > Quantize to Grid (1.59): each selected clip's start moves to the nearest grid line (sync point not used yet). One undo step. */
    inline int quantizeClipsToGrid (Session& session, TimelineState& st)
    {
        if (session.edit == nullptr) return 0;
        int n = 0;
        for (auto& c : st.selectedClips)
        {
            const double from = c->getPosition().getStart().inSeconds(), to = st.snapToGrid (*session.edit, from);
            if (std::abs (to - from) > 1.0e-9) { c->setStart (te::TimePosition::fromSeconds (to), false, true); ++n; }
        }
        return n;
    }

    /** Edit > Paste Special > Repeat to Fill Selection (1.59), done on the selected clips: per track, the selected clips are
        laid end to end from where they finish until the time selection's end; the last copy is cut at that end. */
    inline int repeatToFill (Session& session, TimelineState& st, juce::String& err)
    {
        if (session.edit == nullptr) return 0;
        if (! st.timeSelection || st.timeSelection->getLength() < 0.001s) { err = "Needs a time selection to fill"; return 0; }
        if (st.selectedClips.empty()) { err = "Select the clips to repeat"; return 0; }
        const auto fillEnd = st.timeSelection->getEnd();
        std::map<te::ClipTrack*, std::vector<te::Clip::Ptr>> byTrack;
        for (auto& c : st.selectedClips) if (auto t = dynamic_cast<te::ClipTrack*> (c->getClipTrack())) byTrack[t].push_back (c);
        int n = 0;
        for (auto& [t, clips] : byTrack)
        {
            auto first = clips.front()->getPosition().getStart(), last = clips.front()->getPosition().getEnd();
            for (auto& c : clips) { first = std::min (first, c->getPosition().getStart()); last = std::max (last, c->getPosition().getEnd()); }
            const auto span = last - first;
            if (span < 0.001s) continue;
            for (int k = 1; k < 10000; ++k)
            {
                const auto shift = span * (double) k;
                if (first + shift >= fillEnd) break;
                for (auto& c : clips)
                {
                    const auto start = c->getPosition().getStart() + shift;
                    if (start >= fillEnd) continue;
                    auto stt = c->state.createCopy(); te::EditItemID::remapIDs (stt, nullptr, c->edit);
                    if (auto nc = t->insertClipWithState (stt))
                    {
                        nc->setStart (start, false, true);
                        if (nc->getPosition().getEnd() > fillEnd) nc->setEnd (fillEnd, true);
                        ++n;
                    }
                }
            }
        }
        return n;
    }

    /** Clip > Batch Rename (1.59): every selected clip renamed to base plus a number (from 'first', zero-padded to 'digits'), in timeline order. */
    inline int batchRenameClips (TimelineState& st, const juce::String& base, int first = 1, int digits = 2, const juce::String& find = {}, const juce::String& replaceWith = {})
    {
        auto clips = st.selectedClips;
        std::sort (clips.begin(), clips.end(), [] (auto& a, auto& b) { return a->getPosition().getStart() < b->getPosition().getStart(); });
        int n = 0;
        for (auto& c : clips)
        {
            juce::String name = c->getName();
            if (find.isNotEmpty()) name = name.replace (find, replaceWith);
            if (base.isNotEmpty()) name = base + juce::String (first + n).paddedLeft ('0', juce::jmax (1, digits));
            c->setName (name); ++n;
        }
        return n;
    }

    inline int heal (Session& session, TimelineState& st)
    {
        juce::ignoreUnused (session);
        int n = 0;
        auto clips = st.selectedClips;
        std::sort (clips.begin(), clips.end(), [] (auto& a, auto& b) { return a->getPosition().getStart() < b->getPosition().getStart(); });
        for (size_t i = 0; i + 1 < clips.size(); ++i)
        {
            auto a = dynamic_cast<te::WaveAudioClip*> (clips[i].get());
            auto b = dynamic_cast<te::WaveAudioClip*> (clips[i + 1].get());
            if (a == nullptr || b == nullptr || a->getClipTrack() != b->getClipTrack()) continue;
            if (a->getSourceFileReference().source != b->getSourceFileReference().source) continue;
            auto pa = a->getPosition(), pb = b->getPosition();
            // same timeline-to-source alignment?
            auto alignA = (pa.getStart().inSeconds() - pa.getOffset().inSeconds());
            auto alignB = (pb.getStart().inSeconds() - pb.getOffset().inSeconds());
            if (std::abs (alignA - alignB) > 0.002 || pb.getStart() > pa.getEnd() + 0.05s) continue;
            a->setEnd (pb.getEnd(), true);
            b->removeFromParent();
            clips.erase (clips.begin() + (long) i + 1);
            --i; ++n;
        }
        if (n > 0) { st.deselectClips(); for (auto& c : clips) st.selectClip (c, true); }
        return n;
    }

    //==========================================================================
    // 1.12: Sync Point (Pro Tools Identify Sync Point). Stored in source time (seconds into the clip's audio), so it
    // stays on the same sound when the clip is trimmed or moved. A clip has at most one.
    inline bool hasSyncPoint (const te::Clip& c)        { return c.state.hasProperty ("sqmSyncSrc"); }
    inline void clearSyncPoint (te::Clip& c)            { c.state.removeProperty ("sqmSyncSrc", &c.edit.getUndoManager()); }

    /** Where the sync point sits on the timeline, if the clip has one and it is inside the clip. */
    inline std::optional<te::TimePosition> syncPointTime (const te::Clip& c)
    {
        if (! hasSyncPoint (c)) return {};
        auto pos = c.getPosition();
        const double t = pos.getStart().inSeconds() + (double) c.state["sqmSyncSrc"] - pos.getOffset().inSeconds();
        if (t < pos.getStart().inSeconds() - 1e-9 || t > pos.getEnd().inSeconds() + 1e-9) return {};
        return te::TimePosition::fromSeconds (t);
    }

    /** Sets the sync point at a timeline time inside the clip. False if the time is outside the clip. */
    inline bool setSyncPoint (te::Clip& c, te::TimePosition at)
    {
        auto pos = c.getPosition();
        if (at < pos.getStart() || at > pos.getEnd()) return false;
        c.state.setProperty ("sqmSyncSrc", (at - pos.getStart()).inSeconds() + pos.getOffset().inSeconds(), &c.edit.getUndoManager());
        return true;
    }

    /** Spot: move a clip so its start, end or sync point lands on an exact time. */
    inline void spot (te::Clip& c, te::TimePosition to, int anchor /* 0 = start, 1 = end, 2 = sync point */)
    {
        auto pos = c.getPosition();
        if (anchor == 1) to = to - pos.getLength();
        if (anchor == 2) if (auto sp = syncPointTime (c)) to = to - (*sp - pos.getStart());
        c.setStart (juce::jmax (te::TimePosition(), to), false, true);
    }

    /** Selects everything on the target tracks (Cmd+A). */
    inline void selectAll (Session& session, TimelineState& st)
    {
        if (session.edit == nullptr) return;
        st.deselectClips();
        auto tracks = targetTracks (session, st);
        if (tracks.isEmpty()) tracks = session.getTracks();
        st.selectedTrackIDs.clear();
        for (auto t : tracks)
        {
            st.selectedTrackIDs.push_back (t->itemID);
            for (auto c : t->getClips()) st.selectClip (c, true);
        }
        auto len = session.edit->getLength();
        st.timeSelection = te::TimeRange (te::TimePosition(), te::toPosition (len));
    }

    /** Quantize note starts (and optionally lengths) in a MIDI clip. grid in beats, strength 0..1. */
    inline int quantizeMidi (te::MidiClip& mc, double grid, double strength, juce::UndoManager* um)
    {
        int n = 0;
        grid = juce::jmax (0.015625, grid);
        for (auto note : mc.getSequence().getNotes())
        {
            auto s = note->getStartBeat().inBeats();
            auto q = std::round (s / grid) * grid;
            auto ns = s + (q - s) * juce::jlimit (0.0, 1.0, strength);
            if (std::abs (ns - s) > 1e-6) { note->setStartAndLength (te::BeatPosition::fromBeats (ns), note->getLengthBeats(), um); ++n; }
        }
        return n;
    }

    /** Transport helpers shared by the Transport window and the keyboard. */
    inline te::TimePosition playStartPosition (Session& session, const TimelineState& st)
    {
        auto& tr = session.edit->getTransport();
        if (Prefs::dynamicTransport() && sqmPlayStart (session) >= 0.0) return te::TimePosition::fromSeconds (sqmPlayStart (session));     // 1.73: the play start marker decides
        if (Prefs::playFromSelection() && st.timeSelection && st.timeSelection->getLength() > 0.001s)
            return st.timeSelection->getStart();
        return tr.getPosition();
    }
}

//==============================================================================
/** 1.60: the mixer's Shift-key shortcuts, on the selected tracks - bypass inserts (all, slots A-E, F-J, or by kind:
    EQ, Dynamics, Reverb, Delay, Modulation) and mute sends (A-E, F-J, all). A press switches the matching ones off when
    any is on, and back on when all are off. Shared by the Edit window, the Mix window and the assistant's tool. */
namespace MixKeys
{
    inline juce::String kindOf (te::Plugin& p)
    {
        if (auto ext = dynamic_cast<te::ExternalPlugin*> (&p)) return PluginCatalog::classify (ext->getName(), ext->desc.category, ext->desc.isInstrument);
        if (auto e = Signature::findForPlugin (p)) return PluginCatalog::classifyBuiltIn (e->name, e->category);
        return PluginCatalog::classifyBuiltIn (p.getName(), {});
    }

    /** what: all, a-e, f-j, eq, dynamics, reverb, delay, modulation. Returns a sentence saying what was done. */
    inline juce::String bypassInserts (Session& session, TimelineState& st, juce::String what)
    {
        what = what.toLowerCase().removeCharacters (" _");
        const juce::String kind = what == "eq" ? "EQ" : what == "dynamics" ? "Dynamics" : what == "reverb" ? "Reverb" : what == "delay" ? "Delay" : what == "modulation" ? "Modulation" : juce::String();
        if (kind.isEmpty() && what != "all" && what != "a-e" && what != "f-j") return "Unknown kind '" + what + "': all, a-e, f-j, eq, dynamics, reverb, delay, modulation";
        juce::Array<te::Plugin*> hit;
        for (auto t : session.getRows())
            if (st.isTrackSelected (t))
                if (auto at = dynamic_cast<te::AudioTrack*> (t))
                {
                    auto ins = Session::getInserts (at->pluginList, at);
                    for (int i = 0; i < ins.size(); ++i)
                    {
                        const bool match = what == "all" || (what == "a-e" && i < 5) || (what == "f-j" && i >= 5 && i < 10) || (kind.isNotEmpty() && kindOf (*ins[i]) == kind);
                        if (match) hit.add (ins[i]);
                    }
                }
        if (hit.isEmpty()) return "No matching inserts on the selected tracks";
        bool anyOn = false; for (auto p : hit) anyOn = anyOn || p->isEnabled();
        for (auto p : hit) p->setEnabled (! anyOn);
        return juce::String (hit.size()) + " insert(s) " + (anyOn ? "bypassed" : "back in") + " (" + (kind.isNotEmpty() ? kind : what.toUpperCase()) + ")";
    }

    /** what: a-e, f-j, all. */
    inline juce::String muteSends (Session& session, TimelineState& st, juce::String what)
    {
        what = what.toLowerCase().removeCharacters (" _");
        if (what != "all" && what != "a-e" && what != "f-j") return "Unknown: a-e, f-j, all";
        juce::Array<te::AuxSendPlugin*> hit;
        for (auto t : session.getRows())
            if (st.isTrackSelected (t))
                if (auto at = dynamic_cast<te::AudioTrack*> (t))
                {
                    auto sends = Session::getSends (*at);
                    for (int i = 0; i < sends.size(); ++i)
                        if (what == "all" ? i < 10 : what == "a-e" ? i < 5 : (i >= 5 && i < 10)) hit.add (sends[i]);
                }
        if (hit.isEmpty()) return "No matching sends on the selected tracks";
        bool anyOn = false; for (auto s : hit) anyOn = anyOn || ! s->isMute();
        for (auto s : hit) s->setMute (anyOn);
        return juce::String (hit.size()) + " send(s) " + (anyOn ? "muted" : "unmuted") + " (" + what.toUpperCase() + ")";
    }

    /** The key itself (Shift held, nothing else). Empty when the key is not one of these. */
    inline juce::String handle (Session& session, TimelineState& st, int keyCode)
    {
        switch (keyCode)
        {
            case 'A': return bypassInserts (session, st, "all");
            case '2': return bypassInserts (session, st, "a-e");
            case '3': return bypassInserts (session, st, "f-j");
            case 'E': return bypassInserts (session, st, "eq");
            case 'C': return bypassInserts (session, st, "dynamics");
            case 'V': return bypassInserts (session, st, "reverb");
            case 'D': return bypassInserts (session, st, "delay");
            case 'W': return bypassInserts (session, st, "modulation");
            case '4': return muteSends (session, st, "a-e");
            case '5': return muteSends (session, st, "f-j");
            case 'Q': return muteSends (session, st, "all");
            default: break;
        }
        return {};
    }
}

//==============================================================================
/** 1.64: Event > Tempo Operations - a constant tempo, a linear ramp or a scaling over a range of bars. Works in beats,
    so nothing written before the range moves; what follows the range keeps the tempo it had. One undo step each. */
namespace TempoOps
{
    struct Range { te::BeatPosition start, end; double bpmAfter = 120.0; bool ok = false; };

    inline Range prepare (Session& session, double startBar, double endBar)
    {
        Range r; if (session.edit == nullptr || endBar <= startBar || startBar < 1.0) return r;
        auto& ts = session.edit->tempoSequence;
        r.start = ts.toBeats (session.barToTime (startBar)); r.end = ts.toBeats (session.barToTime (endBar));
        r.bpmAfter = ts.getTempoAt (r.end).getBpm(); r.ok = (r.end - r.start).inBeats() >= 0.5;
        return r;
    }

    inline void clearInside (te::TempoSequence& ts, const Range& r, bool keepStart)
    {
        for (int i = ts.getNumTempos(); --i >= 1;)
        {
            const auto b = ts.getTempo (i)->getStartBeat();
            if (b > r.start + te::BeatDuration::fromBeats (keepStart ? 0.01 : -0.01) && b < r.end + te::BeatDuration::fromBeats (0.01)) ts.removeTempo (i, false);
        }
    }

    inline void put (te::TempoSequence& ts, te::BeatPosition beat, double bpm)
    {
        bpm = juce::jlimit (20.0, 400.0, bpm);
        for (int i = 0; i < ts.getNumTempos(); ++i) if (std::abs ((ts.getTempo (i)->getStartBeat() - beat).inBeats()) < 0.01) { ts.getTempo (i)->setBpm (bpm); return; }
        ts.insertTempo (beat, bpm, 1.0f);      // curve 1: the tempo holds until the next event (a step)
    }

    /** kind: constant (a), ramp (a to b, one event a beat), scale (a = percent of what is there). Returns a sentence. */
    inline juce::String apply (Session& session, const juce::String& kind, double startBar, double endBar, double a, double b)
    {
        auto r = prepare (session, startBar, endBar);
        if (! r.ok) return "Error: the range needs a start bar (1 or later) and a later end bar";
        auto& ts = session.edit->tempoSequence;
        const double beats = (r.end - r.start).inBeats();
        if (kind == "constant")
        {
            if (a < 20 || a > 400) return "Error: the tempo must be between 20 and 400";
            clearInside (ts, r, false); put (ts, r.start, a); put (ts, r.end, r.bpmAfter);
            return "Bars " + juce::String (startBar) + " to " + juce::String (endBar) + " at " + juce::String (a, 2) + " BPM; " + juce::String (r.bpmAfter, 2) + " BPM after";
        }
        if (kind == "ramp")
        {
            if (a < 20 || a > 400 || b < 20 || b > 400) return "Error: both tempos must be between 20 and 400";
            clearInside (ts, r, false);
            const int steps = juce::jmax (1, (int) std::floor (beats + 1.0e-6));
            for (int i = 0; i < steps; ++i) put (ts, r.start + te::BeatDuration::fromBeats ((double) i), a + (b - a) * (double) i / beats);
            put (ts, r.end, b);
            return "Ramp from " + juce::String (a, 2) + " to " + juce::String (b, 2) + " BPM over bars " + juce::String (startBar) + " to " + juce::String (endBar) + " (" + juce::String (steps) + " steps, one a beat); " + juce::String (b, 2) + " BPM from there on";
        }
        if (kind == "scale")
        {
            if (a < 10 || a > 1000) return "Error: the percentage must be between 10 and 1000";
            const double atStart = ts.getTempoAt (r.start).getBpm();
            put (ts, r.start, atStart);                                   // an event of its own at the start, then scale every event inside
            int n = 0;
            for (int i = 0; i < ts.getNumTempos(); ++i)
            {
                const auto bt = ts.getTempo (i)->getStartBeat();
                if (bt > r.start - te::BeatDuration::fromBeats (0.01) && bt < r.end - te::BeatDuration::fromBeats (0.01)) { ts.getTempo (i)->setBpm (juce::jlimit (20.0, 400.0, ts.getTempo (i)->getBpm() * a / 100.0)); ++n; }
            }
            put (ts, r.end, r.bpmAfter);
            return juce::String (n) + " tempo event(s) in bars " + juce::String (startBar) + " to " + juce::String (endBar) + " scaled to " + juce::String (a, 1) + " %; " + juce::String (r.bpmAfter, 2) + " BPM after";
        }
        return "Error: kind is constant, ramp or scale";
    }
}

//==============================================================================
/** 1.65: Event > Time Operations - insert empty bars, or cut bars out and close the gap, on every track at once
    (clips are split where needed; automation, tempo and key changes move with them). One undo step each. */
namespace TimeOps
{
    inline juce::String insertBars (Session& session, double atBar, double bars)
    {
        if (session.edit == nullptr) return "Error: no session";
        if (atBar < 1.0 || bars <= 0.0 || bars > 2000.0) return "Error: needs a bar to insert at (1 or later) and a number of bars above 0";
        const auto at = session.barToTime (atBar);
        const auto oneBar = session.barToTime (atBar + 1.0) - at;                 // a bar's length in the tempo and meter there
        te::insertSpaceIntoEdit (*session.edit, te::TimeRange (at, oneBar * bars));
        return juce::String (bars) + " empty bar(s) inserted at bar " + juce::String (atBar) + " (" + juce::String ((oneBar * bars).inSeconds(), 3) + " s); everything from there on moved later";
    }

    inline juce::String cutBars (Session& session, double startBar, double endBar)
    {
        if (session.edit == nullptr) return "Error: no session";
        if (startBar < 1.0 || endBar <= startBar) return "Error: needs a start bar (1 or later) and a later end bar";
        const te::TimeRange r (session.barToTime (startBar), session.barToTime (endBar));
        te::deleteRegionOfTracks (*session.edit, r, false, te::CloseGap::yes, nullptr);
        return "Bars " + juce::String (startBar) + " to " + juce::String (endBar) + " cut out (" + juce::String (r.getLength().inSeconds(), 3) + " s); what followed moved earlier";
    }
}

//==============================================================================
/** 1.69: Edit > Automation > Copy to Send - the track's volume automation written onto a send's level, so the send
    follows the fader's moves (both use the same fader scale, so the numbers carry over as they are). On the selected
    tracks, inside the time selection or everywhere. send: 0-based, or -1 for every send. Returns a sentence. */
namespace AutoOps
{
    inline juce::String copyVolumeToSend (Session& session, TimelineState& st, int send)
    {
        if (session.edit == nullptr) return "Error: no session";
        const bool whole = ! (st.timeSelection && st.timeSelection->getLength() > 0.001s);
        const auto range = whole ? te::TimeRange (te::TimePosition(), te::TimePosition::fromSeconds (1.0e6)) : *st.timeSelection;
        auto* um = &session.edit->getUndoManager();
        int sendsDone = 0, points = 0, tracksSeen = 0;
        for (auto t : session.getRows())
        {
            auto at = dynamic_cast<te::AudioTrack*> (t);
            if (at == nullptr || ! st.isTrackSelected (t) || at->getVolumePlugin() == nullptr) continue;
            ++tracksSeen;
            auto src = at->getVolumePlugin()->volParam; auto& from = src->getCurve();
            auto sends = Session::getSends (*at);
            for (int i = 0; i < sends.size(); ++i)
            {
                if (send >= 0 && i != send) continue;
                auto dst = sends[i]->gain; if (dst == nullptr) continue;
                auto& to = dst->getCurve();
                if (from.getNumPoints() == 0) { dst->setParameter (src->getCurrentValue(), juce::sendNotification); ++sendsDone; continue; }   // no moves written: the send takes the fader's level
                to.removePointsInRegion (range, um);
                if (! whole) { to.addPoint (range.getStart(), from.getValueAt (range.getStart(), src->getCurrentValue()), 0.0f, um); ++points; }
                for (int k = 0; k < from.getNumPoints(); ++k)
                {
                    const auto when = from.getPointTime (k);
                    if (when < range.getStart() || when > range.getEnd()) continue;
                    to.addPoint (when, from.getPointValue (k), from.getPointCurve (k), um); ++points;
                }
                if (! whole) { to.addPoint (range.getEnd(), from.getValueAt (range.getEnd(), src->getCurrentValue()), 0.0f, um); ++points; }
                ++sendsDone;
            }
        }
        if (tracksSeen == 0) return "Error: select the tracks whose volume automation should go to their sends";
        if (sendsDone == 0) return send >= 0 ? "Error: the selected tracks have no send " + juce::String::charToString ((juce::juce_wchar) ('A' + juce::jlimit (0, 25, send))) : juce::String ("Error: the selected tracks have no sends");
        return "Volume automation copied to " + juce::String (sendsDone) + " send(s): " + juce::String (points) + " point(s) written" + (whole ? "" : " inside the selection");
    }
}

//==============================================================================
/** 1.73 Dynamic Transport: Play starts from its own marker in the ruler, wherever the selection is - so a selection can
    be made, moved and edited while playback keeps starting from the same place. On: the marker appears at the playhead.
    Option-click in the ruler moves it. Play then runs on past the selection's end. */
namespace DynamicTransport
{
    inline juce::String set (Session& session, TimelineState& st, bool on)
    {
        Prefs::set ("op_dynamicTransport", on);
        juce::ignoreUnused (st); if (on && sqmPlayStart (session) < 0.0 && session.edit != nullptr) sqmSetPlayStart (session, session.edit->getTransport().getPosition().inSeconds());
        return on ? "Dynamic Transport on: Play starts at " + session.describeTime (te::TimePosition::fromSeconds (juce::jmax (0.0, sqmPlayStart (session)))) + " whatever is selected"
                  : juce::String ("Dynamic Transport off: Play starts at the selection again");
    }
    inline juce::String moveMarker (Session& session, TimelineState& st, double seconds)
    {
        juce::ignoreUnused (st); sqmSetPlayStart (session, seconds);
        return "Play start marker at " + session.describeTime (te::TimePosition::fromSeconds (sqmPlayStart (session))) + (Prefs::dynamicTransport() ? "" : " (Dynamic Transport is off, so Play does not use it yet)");
    }
}
