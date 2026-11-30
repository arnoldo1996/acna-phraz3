#include "audio/DemoMaterial.h"

namespace phraz3
{
    AudioSource::Ptr DemoMaterial::create (double sampleRate)
    {
        if (sampleRate <= 0.0)
            sampleRate = (double) kEngineSampleRate;

        const auto numSamples = (int) (8.0 * sampleRate);

        juce::AudioBuffer<float> buffer (2, numSamples);
        buffer.clear();

        juce::Random random (0x51ed270b);

        for (int event = 0; event < 12; ++event)
        {
            const auto startSample = (int) ((0.25 + (double) event * 0.6) * sampleRate);
            const auto length = (int) (0.5 * sampleRate);
            const auto frequency = 55.0 * std::pow (2.0, (double) (event % 6) / 12.0);

            for (int i = 0; i < length && startSample + i < numSamples; ++i)
            {
                const auto time = (double) i / sampleRate;
                const auto envelope = std::exp (-time * 5.5);

                double value = 0.0;

                for (int harmonic = 1; harmonic <= 7; ++harmonic)
                    value += std::sin (2.0 * juce::MathConstants<double>::pi * frequency
                                        * (double) harmonic * time) / (double) harmonic;

                value *= envelope * 0.33;

                if (i < 900)
                    value += ((double) random.nextFloat() * 2.0 - 1.0)
                              * 0.30 * (1.0 - (double) i / 900.0);

                const auto sample = (float) juce::jlimit (-1.0, 1.0, value);
                buffer.setSample (0, startSample + i, sample);
                buffer.setSample (1, startSample + i, i % 7 == 0 ? sample * 0.55f : sample * 0.95f);
            }
        }

        const auto sweepStart = (int) (7.2 * sampleRate);

        for (int i = 0; i < (int) (0.7 * sampleRate) && sweepStart + i < numSamples; ++i)
        {
            const auto time = (double) i / sampleRate;
            const auto sweep = 400.0 + 4200.0 * time;
            const auto value = (float) (0.12 * std::sin (2.0 * juce::MathConstants<double>::pi
                                                          * sweep * time)
                                         * (1.0 - time / 0.7));
            buffer.addSample (0, sweepStart + i, value);
            buffer.addSample (1, sweepStart + i, -value);
        }

        return new AudioSource ("ACNA_DEMO_140BPM", std::move (buffer), sampleRate);
    }
}
