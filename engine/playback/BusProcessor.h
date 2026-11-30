#pragma once

#include "core/Types.h"

namespace phraz3
{
    /**
        Two shared send buses, Superslicer style.

        A: resonant filter + drive.
        B: tempo-synced delay into a reverb.

        Both run on the audio thread with preallocated delay lines; the player
        renders voices into per-bus scratch buffers and sums the processed buses.
    */
    class BusProcessor
    {
    public:
        BusProcessor() = default;

        void prepare (double sampleRate, int maxBlockSize);
        void reset();

        void setASettings (const BusASettings& settings) noexcept;
        void setBSettings (const BusBSettings& settings) noexcept;

        void process (juce::AudioBuffer<float>& busA, juce::AudioBuffer<float>& busB,
                      int numSamples, double bpm) noexcept;

    private:
        void processA (juce::AudioBuffer<float>& buffer, int numSamples) noexcept;
        void processB (juce::AudioBuffer<float>& buffer, int numSamples, double bpm) noexcept;

        double sampleRate = 48000.0;

        BusASettings a;
        BusBSettings b;

        // Bus A filter state
        float aA1 = 0.0f, aA2 = 0.0f, aA3 = 0.0f, aK = 2.0f;
        int   aType = 0;
        float aDriveGain = 1.0f;
        float aDrivePost = 1.0f;
        float aIc1[2] { 0.0f, 0.0f };
        float aIc2[2] { 0.0f, 0.0f };

        // Bus B delay
        static constexpr int maxDelaySamples = 2 * 48000 * 4;
        juce::AudioBuffer<float> delayBuffer;
        int delayWrite = 0;
        int delaySamples = 24000;
        juce::Reverb reverb;
        juce::Reverb::Parameters reverbParameters;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BusProcessor)
    };
}
