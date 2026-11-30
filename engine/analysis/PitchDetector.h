#pragma once

#include "audio/AudioSource.h"

namespace phraz3
{
    /**
        Multi-frame YIN pitch estimation.

        One frame is never trusted on its own: the estimator runs a handful of frames
        across the material, takes the median period, and reports how consistent the
        frames were. Heavily distorted bass therefore reports low confidence instead
        of inventing a note.
    */
    class PitchDetector
    {
    public:
        struct Settings
        {
            int   frameSize   = 2048;
            int   hopSize     = 1024;
            float threshold   = 0.15f;
            float minHz       = 30.0f;
            float maxHz       = 1500.0f;
            int   maxFrames   = 8;
        };

        static PitchEstimate estimateFrame (const float* samples,
                                           int numSamples,
                                           double sampleRate,
                                           const Settings& settings = {});

        static PitchEstimate estimateBuffer (const juce::AudioBuffer<float>& buffer,
                                             int startSample,
                                             int numSamples,
                                             double sampleRate,
                                             const Settings& settings = {});

        static PitchEstimate estimateSource (const AudioSource& source,
                                             int startSample,
                                             int numSamples,
                                             const Settings& settings = {});

        static int frequencyToMidi (float frequencyHz) noexcept;
        static float midiToFrequency (int midiNote) noexcept;
        static juce::String noteNameForMidi (int midiNote, float cents = 0.0f);
    };
}
