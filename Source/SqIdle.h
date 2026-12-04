#pragma once
// Squelchmoth 1.92 - the idle gate.
//
// Measured on the owner's two-core Mac with the transport STOPPED and nothing playing: Voltage Tape took 15.9 % of
// every audio buffer, Summit Limiter 14.7 %, Maw Lite 5.6 %, Atrium Verb 5.4 % - about a third of one core burnt on
// silence. The engine already knows how to skip a plug-in that is fed silence (Dynamic Plug-in Processing), but it
// only does so once the plug-in's OWN OUTPUT is silent too, and a circuit model at rest, a limiter's make-up gain or
// a reverb's noise floor never quite reach zero.
//
// So each heavy plug-in carries one of these. It watches the input and the output. Once the input has been quiet
// long enough for anything real to have died away, the plug-in stops working and writes exact zeros - and the
// engine's own dynamic processing then skips it entirely. The first sample of real audio wakes it.
//
// IT NEVER TOUCHES THE PLUG-IN'S STATE. An earlier draft reset the DSP when it went quiet, which emptied Maw's
// lookahead and let the next drum transient through 6 dB hot (the preset audit caught it). Stopping work must never
// change the sound; keeping the state is what makes waking seamless.
//
// OURS: the thresholds and the rule. Known-answer tested (the self-test feeds silence and watches both the output
// and the processor time).

#include <JuceHeader.h>

namespace SqIdle
{
    inline constexpr float quietIn  = 1.0e-5f;   // -100 dBFS: nothing a listener could hear is being fed in
    inline constexpr float deadOut  = 1.0e-6f;   // -120 dBFS: the tail has gone

    class Gate
    {
    public:
        void prepare (double sampleRate)
        {
            sr = sampleRate > 0 ? sampleRate : 48000.0;
            silentIn = silentOut = 0; idle = false;
        }

        /** Called first. true = there is nothing to do; the block has been zeroed and the plug-in should return. */
        bool skip (juce::AudioBuffer<float>& b, int start, int num, int channels, double tailSeconds)
        {
            if (num <= 0 || channels <= 0) return false;
            const bool quiet = below (b, start, num, channels, quietIn);
            if (! quiet) { silentIn = 0; silentOut = 0; idle = false; return false; }
            silentIn += num;
            // the tail, but never less than two seconds: a gap between drum hits or words must not idle anything
            if (! idle && silentIn > (juce::int64) (sr * juce::jlimit (2.0, 60.0, tailSeconds))) enterIdle();
            if (! idle) return false;
            zero (b, start, num, channels);
            return true;
        }

        /** Called after the work, with the block the plug-in has just written. */
        void afterWork (const juce::AudioBuffer<float>& b, int start, int num, int channels)
        {
            if (idle || silentIn <= 0 || num <= 0 || channels <= 0) return;
            if (below (b, start, num, channels, deadOut)) silentOut += num; else silentOut = 0;
            if (silentIn > (juce::int64) (sr * 2.0) && silentOut > (juce::int64) (sr * 0.25)) enterIdle();
        }

        bool isIdle() const { return idle; }
        /** What to do when the plug-in goes quiet: let go of filter states, tails and standing offsets. */
        std::function<void()> onIdle;

        /** For the tests and the diagnostic report. */
        double secondsOfSilence() const { return (double) silentIn / juce::jmax (1.0, sr); }

    private:
        void enterIdle() { idle = true; silentOut = 0; if (onIdle) onIdle(); }
        static bool below (const juce::AudioBuffer<float>& b, int start, int num, int channels, float threshold)
        {
            for (int c = 0; c < juce::jmin (channels, b.getNumChannels()); ++c)
                if (b.getMagnitude (c, start, num) >= threshold) return false;
            return true;
        }
        static void zero (juce::AudioBuffer<float>& b, int start, int num, int channels)
        {
            for (int c = 0; c < juce::jmin (channels, b.getNumChannels()); ++c) b.clear (c, start, num);
        }
        double sr = 48000.0;
        juce::int64 silentIn = 0, silentOut = 0;
        bool idle = false;
    };
}
