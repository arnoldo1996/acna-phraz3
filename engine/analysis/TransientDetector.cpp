#include "analysis/TransientDetector.h"

namespace phraz3
{
    std::vector<float> TransientDetector::computeNovelty (const juce::AudioBuffer<float>& buffer,
                                                          double sampleRate,
                                                          const Settings& settings)
    {
        std::vector<float> novelty;

        const auto numSamples  = buffer.getNumSamples();
        const auto numChannels = juce::jmax (1, buffer.getNumChannels());
        const auto hop = juce::jlimit (16, 1024, settings.hopSize);

        if (numSamples < hop * 4 || sampleRate <= 0.0)
            return novelty;

        const auto numHops = numSamples / hop;
        if (numHops < 4)
            return novelty;

        // Per-block energy of the broadband signal and of a high-passed copy.
        std::vector<float> blockEnergy ((size_t) numHops, 0.0f);
        std::vector<float> blockHigh ((size_t) numHops, 0.0f);

        const auto hpCoeff = (float) std::exp (-2.0 * juce::MathConstants<double>::pi
                                                * juce::jmax (100.0, settings.highPassHz) / sampleRate);

        std::vector<float> previous ((size_t) numChannels, 0.0f);
        std::vector<float> hpState ((size_t) numChannels, 0.0f);
        std::vector<float> previousHp ((size_t) numChannels, 0.0f);

        const auto invCount = 1.0f / (float) (hop * numChannels);

        for (int h = 0; h < numHops; ++h)
        {
            float broadbandSum = 0.0f, highSum = 0.0f;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                const auto* data = buffer.getReadPointer (juce::jmin (ch, buffer.getNumChannels() - 1),
                                                          h * hop);

                for (int i = 0; i < hop; ++i)
                {
                    const auto x = data[i];
                    broadbandSum += x * x;

                    const auto state = hpCoeff * (hpState[(size_t) ch] + x - previous[(size_t) ch]);
                    previous[(size_t) ch] = x;
                    hpState[(size_t) ch] = state;

                    const auto hp = state - previousHp[(size_t) ch];
                    previousHp[(size_t) ch] = state;
                    highSum += hp * hp;
                }
            }

            blockEnergy[(size_t) h] = broadbandSum * invCount;
            blockHigh[(size_t) h] = highSum * invCount;
        }

        // Moving average long enough to ignore the ripple of a steady periodic tone.
        const auto windowHops = juce::jlimit (4, 64, (int) std::lround (juce::jmax (0.006, settings.analysisWindowSeconds)
                                                                      * sampleRate / (double) hop));

        std::vector<float> averageEnergy ((size_t) numHops, 0.0f);
        std::vector<float> averageHigh ((size_t) numHops, 0.0f);

        double runningEnergy = 0.0, runningHigh = 0.0;

        for (int h = 0; h < numHops; ++h)
        {
            runningEnergy += blockEnergy[(size_t) h];
            runningHigh += blockHigh[(size_t) h];

            if (h >= windowHops)
            {
                runningEnergy -= blockEnergy[(size_t) (h - windowHops)];
                runningHigh -= blockHigh[(size_t) (h - windowHops)];
            }

            const auto count = juce::jmin (h + 1, windowHops);
            averageEnergy[(size_t) h] = (float) (runningEnergy / count);
            averageHigh[(size_t) h] = (float) (runningHigh / count);
        }

        // Relative positive rise of the smoothed envelope: a real onset must raise
        // the local energy noticeably, which rejects the ripple of steady tones.
        novelty.assign ((size_t) numHops, 0.0f);

        constexpr float epsilon = 1.0e-7f;
        constexpr float maxRise = 4.0f;

        for (int h = 1; h < numHops; ++h)
        {
            const auto previousEnergy = averageEnergy[(size_t) h - 1];
            const auto previousHigh   = averageHigh[(size_t) h - 1];

            const auto riseBroad = (averageEnergy[(size_t) h] - previousEnergy) / (previousEnergy + epsilon);
            const auto riseHigh  = (averageHigh[(size_t) h] - previousHigh) / (previousHigh + epsilon);

            novelty[(size_t) h] = juce::jlimit (0.0f, maxRise, riseBroad)
                                   + juce::jlimit (0.0f, maxRise, riseHigh) * 0.5f;
        }

        return novelty;
    }

    std::vector<Onset> TransientDetector::detect (const juce::AudioBuffer<float>& buffer,
                                                  double sampleRate,
                                                  const Settings& settings)
    {
        const auto novelty = computeNovelty (buffer, sampleRate, settings);

        return onset_detail::pickPeaks (novelty, sampleRate,
                                        juce::jlimit (16, 1024, settings.hopSize),
                                        settings.sensitivity,
                                        settings.minIntervalSeconds,
                                        0.22f);
    }

    std::vector<Onset> TransientDetector::detect (const AudioSource& source,
                                                  const Settings& settings)
    {
        return detect (source.getBuffer(), source.getSampleRate(), settings);
    }
}
