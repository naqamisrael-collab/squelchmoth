#pragma once
// Squelchmoth 1.72 - the Universe: the whole session in one strip under the rulers. Every track is a thin band, every
// clip a bar in its track's colour; a frame shows the part the Edit window is showing now, a line the playhead.
// Click or drag in it to go there. View > Universe (Option+7) shows and hides it.

#include <JuceHeader.h>
#include "Session.h"
#include "EditState.h"
#include "Theme.h"
#include "Prefs.h"

namespace te = tracktion;

namespace UniverseMap
{
    /** How much time the strip covers: to the end of the last clip (or the far edge of what is on screen), plus a little air; never under 10 s. */
    inline double span (double lastClipEnd, double viewEnd) { return juce::jmax (10.0, juce::jmax (lastClipEnd, viewEnd) * 1.03); }
    inline float timeToX (double seconds, double total, float width) { return total > 0 ? (float) (juce::jlimit (0.0, total, seconds) / total * width) : 0.0f; }
    inline double xToTime (float x, double total, float width) { return width > 0 ? juce::jlimit (0.0, total, (double) x / width * total) : 0.0; }
    /** Where the view must start so that the clicked moment is in its middle (never before zero). */
    inline double viewStartFor (double clickedSeconds, double viewLength) { return juce::jmax (0.0, clickedSeconds - 0.5 * viewLength); }
    /** Height of each track's band when rows tracks share height pixels (1 to 6 px, with a 1 px gap when there is room). */
    inline float bandHeight (int rows, float height) { return rows > 0 ? juce::jlimit (1.0f, 6.0f, height / (float) rows) : 0.0f; }
}

class Universe : public juce::Component
{
public:
    static constexpr int stripH = 44;
    static bool enabled() { return Prefs::getInt ("ed_universe", 0) != 0; }

    std::function<int()> lanesWidth;             // how many pixels wide the Edit window's lanes are (to size the frame)
    std::function<void()> onMoved;               // the view start changed: repaint the Edit window

    Universe (Session& s, TimelineState& st) : session (s), state (st) { setOpaque (true); setMouseCursor (juce::MouseCursor::PointingHandCursor); }

    double total() const
    {
        double last = 0.0;
        if (session.edit != nullptr) for (auto t : session.getTracks()) for (auto c : t->getClips()) last = juce::jmax (last, c->getPosition().getEnd().inSeconds());
        return UniverseMap::span (last, state.viewStart + viewLength());
    }
    double viewLength() const { return juce::jmax (0.01, (double) (lanesWidth ? lanesWidth() : 800) * state.secondsPerPixel); }
    juce::Rectangle<float> mapArea() const { return getLocalBounds().toFloat().withTrimmedLeft ((float) headerWidthNow()).reduced (0.0f, 3.0f); }

    /** Go to a point of the strip (what a click does). */
    void goToX (float x)
    {
        const auto area = mapArea();
        state.viewStart = UniverseMap::viewStartFor (UniverseMap::xToTime (x - area.getX(), total(), area.getWidth()), viewLength());
        if (onMoved) onMoved();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Theme::bg());
        g.setColour (Theme::text().withAlpha (0.55f)); g.setFont (Theme::font (10.5f, true));
        g.drawText ("UNIVERSE", 8, 0, headerWidthNow() - 12, getHeight(), juce::Justification::centredLeft);
        const auto area = mapArea(); const double tot = total();
        g.setColour (Theme::panel2()); g.fillRoundedRectangle (area, 3.0f);
        if (session.edit == nullptr) return;
        auto rows = session.getRows();
        const float band = UniverseMap::bandHeight (rows.size(), area.getHeight() - 2.0f);
        float y = area.getY() + 1.0f;
        // 1.74: when every track still has the same colour, the strip gives each band its own so they can be told apart
        bool allSame = true; juce::Colour firstColour; bool haveFirst = false;
        for (auto row : rows) if (auto at = dynamic_cast<te::AudioTrack*> (row)) { if (! haveFirst) { firstColour = at->getColour(); haveFirst = true; } else if (at->getColour() != firstColour) allSame = false; }
        int index = -1;
        for (auto row : rows)
        {
            ++index;
            if (y + band > area.getBottom()) break;                          // more tracks than pixels: the rest do not fit (the frame still does)
            if (auto at = dynamic_cast<te::AudioTrack*> (row))
            {
                auto colour = at->getColour();
                if (allSame || colour.isTransparent()) colour = juce::Colour::fromHSV (std::fmod (0.58f + 0.137f * (float) index, 1.0f), 0.62f, 0.95f, 1.0f);
                g.setColour (colour.withAlpha (at->isMuted (true) ? 0.35f : 0.95f));
                for (auto c : at->getClips())
                {
                    const float x0 = area.getX() + UniverseMap::timeToX (c->getPosition().getStart().inSeconds(), tot, area.getWidth()), x1 = area.getX() + UniverseMap::timeToX (c->getPosition().getEnd().inSeconds(), tot, area.getWidth());
                    g.fillRect (x0, y, juce::jmax (1.0f, x1 - x0), juce::jmax (1.0f, band - (band >= 3.0f ? 1.0f : 0.0f)));
                }
            }
            y += band;
        }
        // the part on screen, and the playhead
        const float fx0 = area.getX() + UniverseMap::timeToX (state.viewStart, tot, area.getWidth()), fx1 = area.getX() + UniverseMap::timeToX (state.viewStart + viewLength(), tot, area.getWidth());
        juce::Rectangle<float> frame (fx0, area.getY(), juce::jmax (4.0f, fx1 - fx0), area.getHeight());
        g.setColour (juce::Colours::white.withAlpha (0.10f)); g.fillRect (frame);
        g.setColour (juce::Colours::white.withAlpha (0.85f)); g.drawRect (frame, 1.0f);
        const float px = area.getX() + UniverseMap::timeToX (session.edit->getTransport().getPosition().inSeconds(), tot, area.getWidth());
        g.setColour (Theme::acid()); g.fillRect (px - 0.5f, area.getY(), 1.5f, area.getHeight());
    }

    void mouseDown (const juce::MouseEvent& e) override { if (e.x >= headerWidthNow()) goToX ((float) e.x); }
    void mouseDrag (const juce::MouseEvent& e) override { if (e.getMouseDownX() >= headerWidthNow()) goToX ((float) e.x); }

private:
    Session& session; TimelineState& state;
};
