#include "playback/BusProcessor.h"

namespace phraz3
{
    void BusProcessor::prepare (double sampleRateIn, int maxBlockSize)
    {
        juce::ignoreUnused (maxBlockSize);

        sampleRate = sampleRateIn > 0.0 ? sampleRateIn : 48000.0;
        delayBuffer.setSize (2, maxDelaySamples, false, true, false);
        delayBuffer.clear();

        reverb.setSampleRate (sampleRate);
        reverb.reset();
        delayWrite = 0;
        reset();
    }

    void BusProcessor::reset()
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            aIc1[ch] = 0.0f;
            aIc2[ch] = 0.0f;
        }

        if (delayBuffer.getNumSamples() > 0)
            delayBuffer.clear();

        reverb.reset();
        delayWrite = 0;
    }

    void BusProcessor::setASettings (const BusASettings& settings) noexcept
    {
        a = settings;
        a.cutoffHz = juce::jlimit (30.0f, (float) (sampleRate * 0.45), a.cutoffHz);
        a.resonance = juce::jlimit (0.0f, 1.0f, a.resonance);
        a.level = juce::jlimit (0.0f, 2.0f, a.level);

        const auto g = (float) std::tan (juce::MathConstants<double>::pi * (double) a.cutoffHz
                                          / sampleRate);
        const auto k = 2.0f - 1.95f * a.resonance;

        aA1 = 1.0f / (1.0f + g * (g + k));
        aA2 = g * aA1;
        aA3 = g * aA2;
        aK = k;
        aType = juce::jlimit (0, 2, a.filterType);

        aDriveGain = 1.0f + 9.0f * juce::jlimit (0.0f, 1.0f, a.drive);
        aDrivePost = 1.0f / (1.0f + 2.0f * juce::jlimit (0.0f, 1.0f, a.drive));
    }

    void BusProcessor::setBSettings (const BusBSettings& settings) noexcept
    {
        b = settings;
        b.delayBeats = juce::jlimit (0.0625f, 4.0f, b.delayBeats);
        b.feedback = juce::jlimit (0.0f, 0.95f, b.feedback);
        b.reverbMix = juce::jlimit (0.0f, 1.0f, b.reverbMix);
        b.reverbSize = juce::jlimit (0.0f, 1.0f, b.reverbSize);
        b.level = juce::jlimit (0.0f, 2.0f, b.level);

        reverbParameters.roomSize = b.reverbSize;
        reverbParameters.damping = 0.45f;
        reverbParameters.wetLevel = b.reverbMix;
        reverbParameters.dryLevel = 1.0f - b.reverbMix * 0.5f;
        reverbParameters.width = 0.85f;
        reverbParameters.freezeMode = 0.0f;
        reverb.setParameters (reverbParameters);
    }

    void BusProcessor::processA (juce::AudioBuffer<float>& buffer, int numSamples) noexcept
    {
        if (! a.enabled)
            return;

        const auto channels = juce::jmin (2, buffer.getNumChannels());

        for (int ch = 0; ch < channels; ++ch)
        {
            auto* data = buffer.getWritePointer (ch);

            for (int i = 0; i < numSamples; ++i)
            {
                auto x = std::tanh (data[i] * aDriveGain) * aDrivePost;

                const auto v3 = x - aIc2[ch];
                const auto v1 = aA1 * aIc1[ch] + aA2 * v3;
                const auto v2 = aIc2[ch] + aA2 * aIc1[ch] + aA3 * v3;

                aIc1[ch] = 2.0f * v1 - aIc1[ch];
                aIc2[ch] = 2.0f * v2 - aIc2[ch];

                const auto low = v2;
                const auto band = v1;
                const auto high = x - aK * v1 - v2;

                const auto filtered = aType == 1 ? high : (aType == 2 ? band : low);
                data[i] = filtered * a.level;
            }
        }
    }

    void BusProcessor::processB (juce::AudioBuffer<float>& buffer, int numSamples, double bpm) noexcept
    {
        if (! b.enabled)
            return;

        const auto channels = juce::jmin (2, buffer.getNumChannels());
        const auto capacity = delayBuffer.getNumSamples();

        if (capacity <= 0)
            return;

        const auto secondsPerBeat = 60.0 / juce::jmax (20.0, bpm);
        delaySamples = juce::jlimit (1, capacity - 1,
                                     (int) std::lround ((double) b.delayBeats * secondsPerBeat * sampleRate));

        for (int ch = 0; ch < channels; ++ch)
        {
            auto* data = buffer.getWritePointer (ch);
            auto* delay = delayBuffer.getWritePointer (ch);
            auto write = delayWrite;

            for (int i = 0; i < numSamples; ++i)
            {
                auto readIndex = write - delaySamples;

                if (readIndex < 0)
                    readIndex += capacity;

                const auto delayed = delay[readIndex];
                delay[write] = data[i] + delayed * b.feedback;

                write = (write + 1) % capacity;

                data[i] = (data[i] * 0.35f + delayed * 0.9f) * b.level;
            }
        }

        delayWrite = (delayWrite + numSamples) % capacity;

        if (channels >= 2)
            reverb.processStereo (buffer.getWritePointer (0), buffer.getWritePointer (1), numSamples);
        else
            reverb.processMono (buffer.getWritePointer (0), numSamples);
    }

    void BusProcessor::process (juce::AudioBuffer<float>& busA, juce::AudioBuffer<float>& busB,
                                int numSamples, double bpm) noexcept
    {
        processA (busA, numSamples);
        processB (busB, numSamples, bpm);
    }
}
