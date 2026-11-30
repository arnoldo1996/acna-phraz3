#include "audio/Recorder.h"

namespace phraz3
{
    void Recorder::prepare (double sampleRateIn, int numChannelsIn, double maxSecondsIn)
    {
        sampleRate = sampleRateIn > 0.0 ? sampleRateIn : 48000.0;
        channels   = juce::jlimit (1, 2, numChannelsIn);
        maxSeconds = juce::jlimit (1.0, 3600.0, maxSecondsIn);

        const auto numSamples = (int) std::ceil (sampleRate * maxSeconds);
        buffer.setSize (channels, numSamples, false, true, false);
        buffer.clear();

        writePos.store (0);
        recording.store (false);
    }

    void Recorder::reset()
    {
        recording.store (false);
        writePos.store (0);
        level.store (0.0f);
        buffer.clear();
    }

    void Recorder::start() noexcept
    {
        writePos.store (0, std::memory_order_release);
        recording.store (true, std::memory_order_release);
    }

    void Recorder::stop() noexcept
    {
        recording.store (false, std::memory_order_release);
        level.store (0.0f, std::memory_order_relaxed);
    }

    void Recorder::processBlock (const juce::AudioBuffer<float>& input) noexcept
    {
        processChannels (input.getArrayOfReadPointers(), input.getNumChannels(), input.getNumSamples());
    }

    void Recorder::processChannels (const float* const* inputChannels, int numChannelsIn,
                                    int numSamples) noexcept
    {
        if (! recording.load (std::memory_order_acquire) || numSamples <= 0)
            return;

        const auto capacity = buffer.getNumSamples();
        auto pos = writePos.load (std::memory_order_relaxed);

        if (pos >= capacity)
        {
            recording.store (false, std::memory_order_release);
            return;
        }

        const auto toWrite = juce::jmin (numSamples, capacity - pos);

        float blockPeak = 0.0f;

        for (int ch = 0; ch < channels; ++ch)
        {
            auto* dest = buffer.getWritePointer (ch, pos);
            const auto* src = inputChannels[juce::jmin (ch, numChannelsIn - 1)];

            if (src == nullptr)
            {
                juce::FloatVectorOperations::clear (dest, toWrite);
                continue;
            }

            juce::FloatVectorOperations::copy (dest, src, toWrite);
            blockPeak = juce::jmax (blockPeak, juce::FloatVectorOperations::findMaximum (dest, toWrite),
                                    -juce::FloatVectorOperations::findMinimum (dest, toWrite));
        }

        writePos.store (pos + toWrite, std::memory_order_release);
        level.store (juce::jmax (blockPeak, level.load (std::memory_order_relaxed) * 0.85f),
                     std::memory_order_relaxed);

        if (pos + toWrite >= capacity)
            recording.store (false, std::memory_order_release);
    }

    AudioSource::Ptr Recorder::takeRecording (const juce::String& name, juce::String filePath)
    {
        recording.store (false, std::memory_order_release);

        const auto used = juce::jlimit (0, buffer.getNumSamples(), writePos.load());

        if (used < 16)
            return nullptr;

        juce::AudioBuffer<float> result (channels, used);
        result.clear();

        for (int ch = 0; ch < channels; ++ch)
            result.copyFrom (ch, 0, buffer, ch, 0, used);

        writePos.store (0, std::memory_order_release);

        return new AudioSource (name, std::move (result), sampleRate, std::move (filePath));
    }
}
