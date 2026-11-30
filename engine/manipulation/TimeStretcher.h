#pragma once

#include "core/Types.h"

namespace phraz3
{
    /**
        WSOLA time stretching (waveform-similarity overlap-add).

        Overlap-add with a Hann window at 50% synthesis hop gives constant gain, and
        a small per-frame search picks the input offset whose waveform best matches
        the previous frame's tail, which keeps periodic material free of phase
        cancellation. Pitch is untouched: only duration changes.

        This is ACNA's own DSP, so it works on short slices without the latency and
        licensing of a streaming stretcher.
    */
    class TimeStretcher
    {
    public:
        struct Settings
        {
            double frameSeconds   = 0.040;
            double searchSeconds  = 0.020;
        };

        /** ratio > 1 lengthens, ratio < 1 shortens. Returns a copy when ratio == 1. */
        static juce::AudioBuffer<float> stretch (const juce::AudioBuffer<float>& input,
                                                 double ratio,
                                                 double sampleRate,
                                                 const Settings& settings = {});
    };
}
