#pragma once

#include "generation/Pattern.h"
#include "playback/PlaybackSlice.h"
#include "playback/BusProcessor.h"
#include "playback/Voice.h"
#include "slicing/Slice.h"

#include <array>
#include <atomic>
#include <vector>

namespace phraz3
{
    /**
        Real-time phrase playback engine.

        The message thread edits a model, publishes immutable snapshots through a
        triple buffer, and the audio thread only ever reads a published snapshot.
        No allocation, locking or file access happens in process().

        Steps can reference either a raw slice (pitch applied by varispeed at trigger
        time) or a pre-rendered variant from SliceRenderCache, in which case the
        entry plays at unity rate and the pitch is already baked in.
    */
    class PhrasePlayer
    {
    public:
        PhrasePlayer();

        void prepare (double sampleRate, int maximumBlockSize, int numChannels);
        void reset();

        // ---- message thread ----
        void setSliceBank (AudioSource::Ptr source, const std::vector<Slice>& slices);
        void setVariants (const std::vector<RenderedVariant>& variants);
        void setPattern (const Pattern& pattern);

        void setTempo (double bpm) noexcept;
        double getTempo() const noexcept        { return tempo.load (std::memory_order_relaxed); }

        /** 1.0 = normal, 2.0 = double time, 0.5 = half time. */
        void setPhraseRate (double rate) noexcept;
        double getPhraseRate() const noexcept   { return phraseRate.load (std::memory_order_relaxed); }

        /** Copies the most recent mono output for a scope display (UI thread). */
        void fillScope (float* destination, int numSamples) const noexcept;

        void setMasterGain (float gain) noexcept;
        void setTransposeSemitones (int semitones) noexcept;
        void setLooping (bool shouldLoop) noexcept;

        /** Performance feel macros, all 0..1. */
        void setFeel (float chance, float nudge, float randomPitch, float tighten) noexcept;

        void setBusA (const BusASettings& settings) noexcept { busProcessor.setASettings (settings); }
        void setBusB (const BusBSettings& settings) noexcept { busProcessor.setBSettings (settings); }

        void triggerPreview (int sliceIndex, float velocity = 0.9f) noexcept;

        /** Note-triggered slice with an optional pitch ratio (MIDI input). */
        void triggerNote (int sliceIndex, float velocity, float pitchRatio = 1.0f) noexcept;

        void start() noexcept;
        void stop() noexcept;
        bool isPlaying() const noexcept        { return playing.load (std::memory_order_acquire); }
        void resetPosition() noexcept;

        // ---- audio thread ----
        void process (juce::AudioBuffer<float>& output, int numSamples) noexcept;

        // ---- UI reads ----
        int getCurrentStep() const noexcept     { return currentStep.load (std::memory_order_relaxed); }
        int getNumSteps() const noexcept        { return model.numSteps; }
        int getStepsPerBar() const noexcept     { return model.stepsPerBar; }
        int getNumEntries() const noexcept      { return model.numEntries; }
        juce::int64 getPlayheadSamples() const noexcept { return playheadSamples.load (std::memory_order_relaxed); }
        int getActiveVoiceCount() const noexcept { return activeVoiceCount.load (std::memory_order_relaxed); }
        float getOutputLevel() const noexcept   { return outputLevel.load (std::memory_order_relaxed); }
        bool hasContent() const noexcept        { return contentReady.load (std::memory_order_relaxed); }

    private:
        struct Snapshot
        {
            std::array<PlaybackSlice, kMaxPlaybackEntries> entries;
            int numEntries = 0;

            std::array<PlaybackStep, kMaxSteps> steps;
            int numSteps = 0;
            int stepsPerBar = 16;
        };

        struct VariantKey
        {
            int sliceIndex = -1;
            int semitones = 0;
            int entryIndex = -1;
        };

        void publishModel();
        void consumePreviews (const Snapshot& snapshot) noexcept;
        void triggerStep (const Snapshot& snapshot, double stepLength) noexcept;
        void startVoice (const Snapshot& snapshot, const PlaybackStep& step, int delaySamples,
                         float velocityScale, float gateRatio, int randomSemitones) noexcept;
        void renderVoices (juce::AudioBuffer<float>& output, int startSample, int numSamples) noexcept;

        int findVariant (int sliceIndex, int semitones) const noexcept;

        double sampleRate = 48000.0;
        double samplesToNextStep = 0.0;
        float smoothedMasterGain = 1.0f;

        std::atomic<double> tempo { 140.0 };
        std::atomic<double> phraseRate { 1.0 };
        std::atomic<float> masterGain { 0.9f };
        std::atomic<float> feelChance { 0.0f };
        std::atomic<float> feelNudge { 0.0f };
        std::atomic<float> feelRandomPitch { 0.0f };
        std::atomic<float> feelTighten { 0.0f };
        std::atomic<int> transposeSemitones { 0 };
        std::atomic<bool> playing { false };
        std::atomic<bool> looping { true };
        std::atomic<int> currentStep { 0 };
        std::atomic<juce::int64> playheadSamples { 0 };
        std::atomic<int> activeVoiceCount { 0 };
        std::atomic<float> outputLevel { 0.0f };
        std::atomic<bool> contentReady { false };

        std::array<Voice, kMaxVoices> voices;
        int nextVoiceIndex = 0;

        BusProcessor busProcessor;
        juce::AudioBuffer<float> busBuffers[2];
        int preparedBlockSize = 512;

        std::array<Snapshot, 3> snapshots;
        std::atomic<int> liveIndex { 0 };
        std::atomic<int> readerIndex { 0 };
        juce::SpinLock publishLock;

        Snapshot model;
        int modelBaseCount = 0;
        std::vector<VariantKey> modelVariants;

        struct PreviewRequest
        {
            int sliceIndex = -1;
            float velocity = 1.0f;
            float pitchRatio = 1.0f;
        };

        std::array<PreviewRequest, 8> previewQueue;
        std::atomic<int> previewWrite { 0 };
        std::atomic<int> previewRead { 0 };

        uint32_t probabilityState = 0x1f123bb5u;

        static constexpr int kScopeSize = 8192;
        std::array<float, kScopeSize> scopeSamples {};
        std::atomic<int> scopeWrite { 0 };

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhrasePlayer)
    };
}
