#pragma once

#include "generation/Pattern.h"

namespace phraz3
{
    /**
        The generative core.

        Rhythm comes from Euclidean masks modulated by density and syncopation,
        slice order from a neighbour-biased Markov chain, and coherence from motif
        repetition. Everything is driven by one seeded RNG, so identical params plus
        identical seed always produce an identical pattern.
    */
    class PhraseGenerator
    {
    public:
        static Pattern generate (const GenerationParams& params, int numSlices);

        static void regenerate (Pattern& pattern, int numSlices);

        /** One-click re-roll: keeps locked steps, applies a curated rhythm template
            to the rest and re-picks slices. */
        static void roll (Pattern& pattern, const GenerationParams& params, int numSlices,
                          uint64_t seed);

        static void mutate (Pattern& pattern, float amount, uint64_t seed);

        static std::vector<int> scaleIntervals (int scaleType);
        static juce::String scaleName (int scaleType);

        /** Converts a scale degree (may be negative) into a semitone offset. */
        static int scaleSemitone (int degree, int scaleType);

        static float baseVelocity (int stepInBar, int stepsPerBar);

        static constexpr int numScales() noexcept { return 5; }
    };
}
