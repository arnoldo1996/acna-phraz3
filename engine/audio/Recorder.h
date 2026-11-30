#pragma once

#include "audio/AudioSource.h"

namespace phraz3
{
    /**
        Preallocated capture buffer.

        processBlock() is safe to call from the audio thread: it only writes into
        memory that was reserved by prepare() and never allocates, locks or touches
        the file system.
    */
    class Recorder
    {
    public:
        Recorder() = default;

        void prepare (double sampleRateIn, int numChannelsIn, double maxSecondsIn = 300.0);
        void reset();

        void start() noexcept;
        void stop() noexcept;
        bool isRecording() const noexcept           { return recording.load (std::memory_order_acquire); }

        /** Audio-thread safe. Writes the block if recording. */
        void processBlock (const juce::AudioBuffer<float>& input) noexcept;

        /** Audio-thread safe zero-copy variant. */
        void processChannels (const float* const* channels, int numChannelsIn, int numSamples) noexcept;

        /** Message-thread only. Stops capture and hands over everything recorded so far. */
        AudioSource::Ptr takeRecording (const juce::String& name, juce::String filePath = {});

        double getSampleRate() const noexcept       { return sampleRate; }
        int getNumChannels() const noexcept         { return channels; }
        double getMaxSeconds() const noexcept       { return maxSeconds; }
        double getRecordedSeconds() const noexcept  { return (double) writePos.load() / juce::jmax (1.0, sampleRate); }

        float getLevel() const noexcept             { return level.load (std::memory_order_relaxed); }

    private:
        juce::AudioBuffer<float> buffer;
        double sampleRate = 48000.0;
        double maxSeconds = 300.0;
        int channels = 2;

        std::atomic<int> writePos { 0 };
        std::atomic<bool> recording { false };
        std::atomic<float> level { 0.0f };

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Recorder)
    };
}
