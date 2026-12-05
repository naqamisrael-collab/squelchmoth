#pragma once
// Squelchmoth 1.89 - artwork behind the working windows (Task Manager, Hearing, Capture, Video, Vocal Remover,
// MIDI Event List, Command Search).
// The picture fills the window (cropped to fit), then a dark veil goes over it so every word and number on top keeps
// its contrast: the art is atmosphere, never competition for the controls.
#include <JuceHeader.h>
#include <map>

namespace WindowArt
{
    inline juce::Image imageFor (const juce::String& key)
    {
        static std::map<juce::String, juce::Image> cache;
        auto it = cache.find (key); if (it != cache.end()) return it->second;
        juce::Image img; int size = 0;
        if (auto data = BinaryData::getNamedResource (("wa_" + key + "_jpg").toRawUTF8(), size)) img = juce::ImageFileFormat::loadFrom (data, (size_t) size);
        cache[key] = img; return img;
    }
    /** Draws the window's picture over the whole area and veils it. veil 0..1 = how dark the cover is (0.72 keeps text clear). */
    inline bool draw (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& key, float veil = 0.72f)
    {
        const auto img = imageFor (key); if (! img.isValid() || area.isEmpty()) return false;
        g.setOpacity (1.0f);
        g.drawImage (img, area.toFloat(), juce::RectanglePlacement::fillDestination | juce::RectanglePlacement::centred);
        g.setColour (juce::Colour (0xff0b0712).withAlpha (juce::jlimit (0.0f, 1.0f, veil))); g.fillRect (area);
        return true;
    }
}
