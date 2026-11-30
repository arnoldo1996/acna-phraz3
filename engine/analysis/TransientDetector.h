#pragma once

#include "analysis/Onset.h"
#include "audio/AudioSource.h"

namespace phraz3
{
    /**
        Attack detection.

        Two novelty curves are combined: broadband energy growth (good for swelling
        bass notes) and high-passed energy growth (good for clicks and plucks).
        Peak picking is adaptive, so quiet and loud material both work.
    */
    class TransientDetector
    {
    public:
        struct Settings
        {
            float  sensitivity        = 0.5f;   // 0 = fewer onsets, 1 = more onsets
            double minIntervalSeconds = 0.05;
            int    hopSize             = 64;
            double analysisWindowSeconds = 0.035; // envelope smoothing; rejects steady tones
            double highPassHz          = 2000.0;
        };

        static std::vector<Onset> detect (const juce::AudioBuffer<float>& buffer,
                                          double sampleRate,
                                          const Settings& settings = {});

        static std::vector<Onset> detect (const AudioSource& source,
                                          const Settings& settings = {});

        /** Reusable novelty curve for visualisation and testing. */
        static std::vector<float> computeNovelty (const juce::AudioBuffer<float>& buffer,
                                                  double sampleRate,
                                                  const Settings& settings = {});
    };
}
