#pragma once

#include "audio/AudioSource.h"

namespace phraz3
{
    struct TempoEstimate
    {
        double bpm = 0.0;
        float confidence = 0.0f;
        bool valid = false;

        juce::String toString() const
        {
            return valid ? juce::String (bpm, 1) + " BPM" : juce::String ("NO TEMPO");
        }
    };

    struct KeyEstimate
    {
        int root = -1;          // pitch class, 0 = C
        bool minor = false;
        float confidence = 0.0f;
        bool valid = false;

        juce::String toString() const;
    };

    /**
        Offline tempo and key estimation for loop layering.

        Tempo uses an onset novelty curve (positive log-energy change) and its
        autocorrelation with harmonic summation, then folds the result into a musical
        range so half/double-time loops still line up. Key uses a log-frequency
        chroma built from FFT note bands and Krumhansl-style profile correlation.
    */
    class TempoKeyDetector
    {
    public:
        static TempoEstimate detectTempo (const juce::AudioBuffer<float>& buffer,
                                          double sampleRate);

        static KeyEstimate detectKey (const juce::AudioBuffer<float>& buffer,
                                      double sampleRate);

        static TempoEstimate detectTempo (const AudioSource& source)
        {
            return detectTempo (source.getBuffer(), source.getSampleRate());
        }

        static KeyEstimate detectKey (const AudioSource& source)
        {
            return detectKey (source.getBuffer(), source.getSampleRate());
        }

        static juce::String pitchClassName (int pitchClass);
    };
}
