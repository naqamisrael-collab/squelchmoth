#pragma once
// Squelchmoth - how the finished beats of each style sit (GENERATED from the reference beats heard: the median of
// every beat of the style). The share of the whole mix in the deep sub (20-45 Hz), the low middle (200-500 Hz), the middle
// (500 Hz-3 kHz) and the top (above 3 kHz), in dB, and how dense the master is (peak over RMS, dB). No names, no audio.

namespace RefTone
{
    struct Tone { const char* group; float sub, lowMid, mid, top, crest; int beats; };
    inline const Tone* forStyle (const juce::String& group)
    {
        static const Tone t[] = {
            { "90s r&b", -11.3f, -10.7f, -12.7f, -17.1f, 15.1f, 4 },
            { "afrobeats", -7.2f, -9.4f, -13.2f, -19.8f, 11.0f, 14 },
            { "bay area", -6.6f, -13.6f, -14.3f, -19.4f, 10.7f, 23 },
            { "chill rap", -8.3f, -11.3f, -12.7f, -20.6f, 11.8f, 28 },
            { "dallas", -7.7f, -12.5f, -15.8f, -16.1f, 12.0f, 8 },
            { "dark west coast", -3.0f, -15.8f, -17.6f, -21.8f, 7.1f, 5 },
            { "detroit", -4.2f, -14.7f, -17.9f, -19.6f, 10.8f, 4 },
            { "drill", -6.4f, -11.1f, -14.9f, -18.5f, 10.2f, 9 },
            { "g-funk", -11.5f, -10.5f, -13.7f, -17.5f, 10.9f, 5 },
            { "hip hop", -11.6f, -12.3f, -16.3f, -19.1f, 12.1f, 7 },
            { "jazz rap", -10.2f, -10.4f, -13.8f, -21.7f, 11.5f, 6 },
            { "laid back", -6.8f, -12.9f, -16.2f, -19.8f, 12.5f, 12 },
            { "melodic trap", -6.6f, -12.9f, -13.8f, -18.9f, 10.7f, 5 },
            { "memphis", -7.2f, -12.3f, -15.2f, -15.6f, 11.9f, 9 },
            { "neo soul", -8.1f, -9.3f, -13.9f, -21.2f, 13.4f, 12 },
            { "pain rap", -3.8f, -13.5f, -15.2f, -18.9f, 9.3f, 13 },
            { "quiet storm", -7.6f, -11.8f, -16.4f, -21.8f, 14.2f, 5 },
            { "r&b", -8.2f, -9.9f, -15.0f, -22.5f, 14.1f, 17 },
            { "soul sample", -5.2f, -12.6f, -13.6f, -19.8f, 10.3f, 20 },
            { "south", -2.9f, -13.6f, -16.2f, -19.5f, 11.8f, 6 },
            { "trap soul", -6.1f, -12.6f, -14.2f, -19.0f, 12.2f, 4 },
        };
        for (auto& x : t) if (group == x.group) return &x;
        return nullptr;
    }
}
