#pragma once

#include "Theme.h"
#include "playback/PhrasePlayer.h"

namespace phraz3
{
    /** Horizontal output meter with a decaying peak hold. */
    class LevelMeter : public juce::Component
    {
    public:
        void setLevel (float newLevel);

        void paint (juce::Graphics&) override;
        void resized() override {}

    private:
        float level = 0.0f;
        float peak = 0.0f;
        int peakHoldFrames = 0;
    };

    /** Live output oscilloscope fed by the player's lock-free ring buffer. */
    class ScopeDisplay : public juce::Component
    {
    public:
        explicit ScopeDisplay (PhrasePlayer& player);

        void refresh();

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        PhrasePlayer& player;
        std::vector<float> samples;
    };
}
