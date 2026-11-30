#pragma once

#include "core/Types.h"

namespace phraz3
{
    /** One sequencer cell. sliceIndex < 0 means the step is empty. */
    struct Step
    {
        int   sliceIndex = -1;
        float velocity   = 0.8f;
        int   semitones  = 0;
        bool  reverse    = false;
        int   ratchets   = 1;
        float probability = 1.0f;
        bool  locked     = false;

        bool isActive() const noexcept { return sliceIndex >= 0; }
        void clear() noexcept          { *this = Step {}; }
    };

    /** Every knob the generator exposes. Stored with the phrase so it can be edited later. */
    struct GenerationParams
    {
        float complexity     = 0.60f;
        float randomness     = 0.35f;
        float repetition     = 0.45f;
        float syncopation    = 0.30f;
        float diversity      = 0.60f;
        float density        = 0.65f;
        float pitchVariation = 0.40f;
        float mutation       = 0.08f;

        int      bars        = 2;
        int      stepsPerBar = 16;
        uint64_t seed        = 1234567;

        int scaleRoot = 0;   // 0 = C
        int scaleType = 0;   // index into PhraseGenerator::scaleIntervals

        void clampToLimits() noexcept
        {
            complexity     = juce::jlimit (0.0f, 1.0f, complexity);
            randomness     = juce::jlimit (0.0f, 1.0f, randomness);
            repetition     = juce::jlimit (0.0f, 1.0f, repetition);
            syncopation    = juce::jlimit (0.0f, 1.0f, syncopation);
            diversity      = juce::jlimit (0.0f, 1.0f, diversity);
            density        = juce::jlimit (0.0f, 1.0f, density);
            pitchVariation = juce::jlimit (0.0f, 1.0f, pitchVariation);
            mutation       = juce::jlimit (0.0f, 1.0f, mutation);

            bars        = juce::jlimit (1, 8, bars);
            stepsPerBar = juce::jlimit (4, 32, stepsPerBar);
            scaleRoot   = juce::jlimit (0, 11, scaleRoot);
            scaleType   = juce::jlimit (0, 4, scaleType);
        }
    };

    struct Pattern
    {
        std::vector<Step> steps;
        int      stepsPerBar = 16;
        int      bars        = 2;
        uint64_t seed        = 0;
        GenerationParams params;

        int getNumSteps() const noexcept   { return (int) steps.size(); }
        int getNumBars() const noexcept    { return bars; }

        int getNumActive() const noexcept
        {
            int count = 0;
            for (const auto& step : steps)
                if (step.isActive())
                    ++count;

            return count;
        }

        bool isEmpty() const noexcept { return getNumActive() == 0; }

        void rebuild() noexcept
        {
            steps.assign ((size_t) juce::jmax (1, bars * stepsPerBar), Step {});
        }

        void clearSteps() noexcept
        {
            for (auto& step : steps)
                step.clear();
        }

        Step& getStep (int index) noexcept { return steps[(size_t) juce::jlimit (0, getNumSteps() - 1, index)]; }
    };
}
