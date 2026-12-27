#pragma once
#include <JuceHeader.h>
#include "Theme.h"
#if JUCE_MAC
 #include <objc/runtime.h>
 #include <objc/message.h>
#endif

//==============================================================================
/** 2.70.9: says on screen which plug-in is loading.

    Making a third-party plug-in happens on the window thread and nothing can be drawn until it returns. Usually that
    is a fraction of a second; but the first plug-in of some makers in a run reads that maker's whole plug-in folder
    first (38 seconds on the owner's Mac), and all the user saw was a spinning cursor - it looked exactly like the
    freezes it was not. So the note is put on screen and painted BEFORE the plug-in is made, and it stays there, naming
    each plug-in in turn, until the window thread is free again.
*/
namespace LoadNote
{
    inline bool& enabled()                  { static bool e = false; return e; }
    inline int& shownCount()                { static int n = 0; return n; }       // for the self-test
    inline juce::String& lastShown()        { static juce::String s; return s; }

    struct Panel : public juce::Component, private juce::Timer
    {
        Panel()
        {
            setOpaque (true); setAlwaysOnTop (true); setInterceptsMouseClicks (false, false);
            setSize (520, 96);
        }
        void say (const juce::String& plugin, const juce::String& format)
        {
            name = plugin; kind = format; ++making; since = juce::Time::getMillisecondCounter();
            if (! isOnDesktop())
            {
                addToDesktop (juce::ComponentPeer::windowIsTemporary | juce::ComponentPeer::windowHasDropShadow);
                if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
                    setCentrePosition (d->userArea.getCentreX(), d->userArea.getY() + d->userArea.getHeight() / 3);
            }
            setVisible (true); toFront (false); repaint();
            paintNow();
            startTimer (250);
        }
        void done()     { making = juce::jmax (0, making - 1); }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (Theme::panel());
            g.setColour (Theme::text().withAlpha (0.25f)); g.drawRect (getLocalBounds(), 1);
            auto r = getLocalBounds().reduced (16, 12);
            g.setColour (Theme::text());
            g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
            g.drawFittedText ("Loading " + name + (kind.isNotEmpty() ? " (" + kind + ")" : juce::String()) + " ...", r.removeFromTop (26), juce::Justification::centredLeft, 1);
            g.setFont (juce::FontOptions (12.5f));
            g.setColour (Theme::text().withAlpha (0.75f));
            g.drawFittedText ("Squelchmoth is working. The first plug-in of a maker in a run can take a while: some read their whole plug-in folder before they answer. "
                              "The window cannot move until the plug-in is ready.", r, juce::Justification::topLeft, 3);
        }

    private:
        juce::String name, kind; int making = 0; juce::uint32 since = 0;

        void paintNow()
        {
            if (auto* p = getPeer()) p->performAnyPendingRepaintsNow();
           #if JUCE_MAC
            // the window server shows a new window when the current transaction is committed - normally at the end of this
            // turn of the run loop, which is exactly what will not come for a while
            if (auto cls = (id) objc_getClass ("CATransaction"))
                ((void (*) (id, SEL)) objc_msgSend) (cls, sel_registerName ("flush"));
           #endif
        }
        void timerCallback() override
        {
            // this runs only when the window thread turns again; a plug-in that turns it inside its own start-up is still loading
            if (making > 0 && juce::Time::getMillisecondCounter() - since < 120000) return;
            making = 0; stopTimer(); setVisible (false); removeFromDesktop();
        }
    };

    inline std::unique_ptr<Panel>& panel()  { static std::unique_ptr<Panel> p; return p; }

    /** Called with the engine's plug-in lifetime lines (Main.cpp). Window thread only; anything else is left alone. */
    inline void heard (const juce::String& what)
    {
        if (! enabled() || ! juce::MessageManager::existsAndIsCurrentThread()) return;
        if (what.startsWith ("making plug-in instance: "))
        {
            auto rest = what.fromFirstOccurrenceOf ("making plug-in instance: ", false, false);
            const auto name = rest.upToLastOccurrenceOf (" [", false, false).trim();
            const auto kind = rest.fromLastOccurrenceOf (" [", false, false).upToFirstOccurrenceOf ("]", false, false);
            if (panel() == nullptr) panel() = std::make_unique<Panel>();
            ++shownCount(); lastShown() = name;
            panel()->say (name, kind);
        }
        else if (what.startsWith ("made plug-in instance: ") || what.startsWith ("could not make plug-in instance: "))
        {
            if (panel() != nullptr) panel()->done();
        }
    }
    inline void end()   { panel().reset(); enabled() = false; }
}
