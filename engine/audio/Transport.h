#pragma once

#include "core/Types.h"

namespace phraz3
{
    /**
        Musical clock shared by the standalone app and the plugin.

        The position is stored in samples so that the audio thread can advance it
        without drifting; seconds and PPQ are derived. The UI reads it atomically.
    */
    class Transport
    {
    public:
        void prepare (double sampleRateIn) noexcept;

        void setSampleRate (double newRate) noexcept;
        double getSampleRate() const noexcept            { return sampleRate.load (std::memory_order_relaxed); }

        void setTempo (double bpm) noexcept;
        double getTempo() const noexcept                 { return tempo.load (std::memory_order_relaxed); }

        void setTimeSignature (TimeSignature ts) noexcept;
        TimeSignature getTimeSignature() const noexcept  { return timeSignature.load (std::memory_order_relaxed); }

        void setPlaying (bool shouldPlay) noexcept       { playing.store (shouldPlay, std::memory_order_release); }
        bool isPlaying() const noexcept                  { return playing.load (std::memory_order_acquire); }

        void advance (int numSamples) noexcept;
        void reset() noexcept;

        juce::int64 getPositionSamples() const noexcept  { return position.load (std::memory_order_relaxed); }
        double getPositionSeconds() const noexcept;
        double getPpqPosition() const noexcept;
        void setPositionSamples (juce::int64 newPosition) noexcept;

        int getBarIndex() const noexcept;
        double getBarPhase() const noexcept;

        double getSecondsPerBar() const noexcept;

        /** Samples per step for the given step resolution. */
        double getSamplesPerStep (int stepsPerBar) const noexcept;

    private:
        std::atomic<double> sampleRate { 48000.0 };
        std::atomic<double> tempo { 140.0 };
        std::atomic<bool> playing { false };
        std::atomic<juce::int64> position { 0 };
        std::atomic<TimeSignature> timeSignature { TimeSignature {} };
    };
}
