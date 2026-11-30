#pragma once

#include "core/Types.h"

namespace phraz3
{
    struct Onset
    {
        int sample = 0;
        float strength = 1.0f;
    };

    namespace onset_detail
    {
        /**
            Adaptive peak picking over any onset novelty curve.

            The threshold follows the local mean and standard deviation, which keeps
            detection stable on both sparse loops and dense sound-design material.
        */
        inline std::vector<Onset> pickPeaks (const std::vector<float>& novelty,
                                             double sampleRate,
                                             int hopSize,
                                             float sensitivity,
                                             double minIntervalSeconds,
                                             float absoluteFloor = 0.0f)
        {
            std::vector<Onset> result;

            const auto numHops = (int) novelty.size();
            if (numHops < 3 || hopSize <= 0 || sampleRate <= 0.0)
                return result;

            double maxNovelty = 0.0;
            for (auto value : novelty)
                maxNovelty = juce::jmax (maxNovelty, (double) value);

            if (maxNovelty <= 1.0e-9)
                return result;

            const auto radius = juce::jlimit (3, 32, (int) std::lround (sampleRate * 0.015 / hopSize));
            const auto zThreshold = 2.6 - 2.1 * juce::jlimit (0.0, 1.0, (double) sensitivity);
            const auto minHops = juce::jmax (1, (int) std::lround (minIntervalSeconds * sampleRate / hopSize));
            const auto floorLevel = juce::jmax (maxNovelty * 0.03, (double) absoluteFloor);

            int lastHop = -minHops - 1;

            for (int h = 1; h + 1 < numHops; ++h)
            {
                if ((double) novelty[(size_t) h] <= floorLevel)
                    continue;

                if (novelty[(size_t) h] < novelty[(size_t) h - 1]
                     || novelty[(size_t) h] < novelty[(size_t) h + 1])
                    continue;

                if (h - lastHop < minHops)
                    continue;

                const auto first = juce::jmax (0, h - radius);
                const auto last  = juce::jmin (numHops - 1, h + radius);

                double sum = 0.0, sumSquares = 0.0;
                const auto count = last - first + 1;

                for (int i = first; i <= last; ++i)
                {
                    const auto v = (double) novelty[(size_t) i];
                    sum += v;
                    sumSquares += v * v;
                }

                const auto mean = sum / count;
                const auto variance = juce::jmax (0.0, sumSquares / count - mean * mean);
                const auto stdDev = std::sqrt (variance);
                const auto threshold = mean + zThreshold * stdDev;

                if ((double) novelty[(size_t) h] < threshold)
                    continue;

                result.push_back ({ h * hopSize,
                                    (float) juce::jlimit (0.0, 4.0, (double) novelty[(size_t) h]
                                                                     / juce::jmax (1.0e-9, threshold)) });

                lastHop = h;
            }

            return result;
        }
    }
}
