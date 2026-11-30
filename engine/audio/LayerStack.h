#pragma once

#include "analysis/TempoKeyDetector.h"
#include "audio/AudioSource.h"

#include <algorithm>
#include <array>

namespace phraz3
{
    /**
        One loop in the four-slot layer stack.

        transpose and stretch hold the values that will be applied offline when the
        layers are mixed. autoMatch asks the stack to fill those values from the
        detected tempo/key so every loop lands on the project grid.
    */
    struct LayerSettings
    {
        AudioSource::Ptr source;

        float  gainDb    = 0.0f;
        float  pan       = 0.0f;       // -1 left .. +1 right
        int    transpose = 0;          // semitones
        double stretch   = 1.0;        // duration ratio, 1.0 = as recorded
        bool   mute      = false;
        bool   solo      = false;
        bool   autoMatch = true;

        TempoEstimate tempo;
        KeyEstimate key;

        bool isEmpty() const noexcept   { return source == nullptr; }
    };

    /**
        Four-slot loop layering, Superslicer style: drop several loops in, detect their
        tempo and key, auto-match them to the project, then render one mixed source.
    */
    class LayerStack
    {
    public:
        LayerStack() = default;

        static constexpr int maxLayers = 4;

        bool addSource (const AudioSource::Ptr& source, juce::String& error);
        bool addSource (const AudioSource::Ptr& source, int slot, juce::String& error);

        void removeLayer (int index);
        void clear();

        int getNumLayers() const noexcept;
        int getNumActive() const noexcept;
        bool isEmpty() const noexcept;

        LayerSettings& getLayer (int index);
        const LayerSettings& getLayer (int index) const;

        void analyseLayer (int index);
        void analyseAll();

        /** Sets transpose/stretch so the loop sits in the project tempo and root. */
        void autoMatch (int index, double targetTempo, int targetRoot);
        void autoMatchAll (double targetTempo, int targetRoot);

        /** Sums the active layers, applying their pitch and duration settings. */
        juce::AudioBuffer<float> renderMix (double sampleRate) const;

        AudioSource::Ptr renderSource (const juce::String& name, double sampleRate) const;

        /** Shortest transposition (within +/- 6 semitones) from one root to another. */
        static int nearestTranspose (int sourceRoot, int targetRoot);

        /** > 1 lengthens, < 1 shortens. */
        static double tempoStretch (double sourceBpm, double targetBpm);

    private:
        std::array<LayerSettings, maxLayers> layers;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LayerStack)
    };
}
