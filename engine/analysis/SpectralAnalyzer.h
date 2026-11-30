#pragma once

#include "analysis/Onset.h"
#include "audio/AudioSource.h"

namespace phraz3
{
    struct SpectralSummary
    {
        float centroidHz  = 0.0f;
        float flatness    = 0.0f;   // 0 = tonal, 1 = noise-like
        float lowEnergy   = 0.0f;   // < 200 Hz
        float midEnergy   = 0.0f;   // 200 Hz - 4 kHz
        float highEnergy  = 0.0f;   // > 4 kHz
        float rolloffHz   = 0.0f;   // 85% energy point
    };

    /**
        FFT-based helpers: spectral flux onset detection and material summaries.
        Runs on the message/background thread only.
    */
    class SpectralAnalyzer
    {
    public:
        static std::vector<Onset> detectOnsets (const juce::AudioBuffer<float>& buffer,
                                                double sampleRate,
                                                float sensitivity = 0.5f);

        static SpectralSummary summarise (const juce::AudioBuffer<float>& buffer,
                                          int startSample,
                                          int numSamples,
                                          double sampleRate,
                                          int fftOrder = 10);

        static std::vector<float> computeFlux (const juce::AudioBuffer<float>& buffer,
                                               double sampleRate,
                                               int fftOrder = 10,
                                               int hopSize = 256);
    };
}
