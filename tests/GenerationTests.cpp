#include "TestFramework.h"

#include "generation/EuclideanGenerator.h"
#include "generation/PhraseGenerator.h"
#include "generation/Random.h"

using namespace phraz3;

namespace
{
    GenerationParams makeParams()
    {
        GenerationParams params;
        params.seed = 424242;
        params.bars = 2;
        params.stepsPerBar = 16;
        params.complexity = 0.7f;
        params.density = 0.7f;
        params.mutation = 0.0f;
        return params;
    }
}

PHRASE_TEST (generatorIsDeterministic)
{
    const auto params = makeParams();

    const auto a = PhraseGenerator::generate (params, 16);
    const auto b = PhraseGenerator::generate (params, 16);

    EXPECT_EQ (a.getNumSteps(), b.getNumSteps());
    EXPECT_EQ (a.getNumActive(), b.getNumActive());
    EXPECT_TRUE (a.getNumActive() > 0);

    for (int i = 0; i < a.getNumSteps(); ++i)
    {
        EXPECT_EQ (a.steps[(size_t) i].sliceIndex, b.steps[(size_t) i].sliceIndex);
        EXPECT_EQ (a.steps[(size_t) i].semitones, b.steps[(size_t) i].semitones);
        EXPECT_EQ (a.steps[(size_t) i].ratchets, b.steps[(size_t) i].ratchets);
        EXPECT_EQ (a.steps[(size_t) i].reverse, b.steps[(size_t) i].reverse);
        EXPECT_NEAR (a.steps[(size_t) i].velocity, b.steps[(size_t) i].velocity, 1.0e-6);
    }
}

PHRASE_TEST (differentSeedsProduceDifferentPatterns)
{
    auto params = makeParams();
    params.seed = 1;
    const auto a = PhraseGenerator::generate (params, 24);

    params.seed = 2;
    const auto b = PhraseGenerator::generate (params, 24);

    int differences = 0;

    for (int i = 0; i < juce::jmin (a.getNumSteps(), b.getNumSteps()); ++i)
        if (a.steps[(size_t) i].sliceIndex != b.steps[(size_t) i].sliceIndex)
            ++differences;

    EXPECT_TRUE (differences > 2);
}

PHRASE_TEST (patternLengthFollowsBarsAndResolution)
{
    auto params = makeParams();
    params.bars = 3;
    params.stepsPerBar = 8;

    const auto pattern = PhraseGenerator::generate (params, 8);
    EXPECT_EQ (pattern.getNumSteps(), 24);

    params.bars = 5;
    params.stepsPerBar = 32;
    const auto longer = PhraseGenerator::generate (params, 8);
    EXPECT_EQ (longer.getNumSteps(), 160);
}

PHRASE_TEST (densityControlsActivity)
{
    auto sparse = makeParams();
    sparse.density = 0.15f;
    sparse.mutation = 0.0f;

    auto dense = sparse;
    dense.density = 0.95f;

    const auto sparsePattern = PhraseGenerator::generate (sparse, 16);
    const auto densePattern = PhraseGenerator::generate (dense, 16);

    EXPECT_TRUE (densePattern.getNumActive() > sparsePattern.getNumActive());
}

PHRASE_TEST (fullRepetitionRepeatsBars)
{
    auto params = makeParams();
    params.repetition = 1.0f;
    params.randomness = 0.05f;
    params.mutation = 0.0f;

    const auto pattern = PhraseGenerator::generate (params, 12);
    const auto stepsPerBar = pattern.stepsPerBar;

    for (int s = 0; s < stepsPerBar; ++s)
    {
        const auto& first = pattern.steps[(size_t) s];
        const auto& second = pattern.steps[(size_t) (stepsPerBar + s)];

        EXPECT_EQ (first.isActive(), second.isActive());

        if (first.isActive())
            EXPECT_EQ (first.sliceIndex, second.sliceIndex);
    }
}

PHRASE_TEST (generationWithNoSlicesIsEmpty)
{
    const auto pattern = PhraseGenerator::generate (makeParams(), 0);
    EXPECT_EQ (pattern.getNumActive(), 0);
    EXPECT_TRUE (pattern.getNumSteps() > 0);
}

PHRASE_TEST (mutateChangesPattern)
{
    auto params = makeParams();
    const auto original = PhraseGenerator::generate (params, 16);
    auto mutated = original;

    PhraseGenerator::mutate (mutated, 1.0f, 777);

    int differences = 0;

    for (int i = 0; i < original.getNumSteps(); ++i)
    {
        const auto& a = original.steps[(size_t) i];
        const auto& b = mutated.steps[(size_t) i];

        if (a.sliceIndex != b.sliceIndex || a.semitones != b.semitones
             || a.ratchets != b.ratchets || a.reverse != b.reverse)
            ++differences;
    }

    EXPECT_TRUE (differences > 0);
}

PHRASE_TEST (mutateIsDeterministic)
{
    auto params = makeParams();
    auto patternA = PhraseGenerator::generate (params, 16);
    auto patternB = patternA;

    PhraseGenerator::mutate (patternA, 0.7f, 1234);
    PhraseGenerator::mutate (patternB, 0.7f, 1234);

    for (int i = 0; i < patternA.getNumSteps(); ++i)
    {
        EXPECT_EQ (patternA.steps[(size_t) i].sliceIndex, patternB.steps[(size_t) i].sliceIndex);
        EXPECT_EQ (patternA.steps[(size_t) i].semitones, patternB.steps[(size_t) i].semitones);
    }
}

PHRASE_TEST (scaleSemitonesFollowScales)
{
    EXPECT_EQ (PhraseGenerator::scaleSemitone (0, 0), 0);
    EXPECT_EQ (PhraseGenerator::scaleSemitone (2, 0), 3);    // minor third
    EXPECT_EQ (PhraseGenerator::scaleSemitone (7, 0), 12);   // octave
    EXPECT_EQ (PhraseGenerator::scaleSemitone (-1, 0), -2);  // leading tone below root
    EXPECT_EQ (PhraseGenerator::scaleSemitone (3, 1), 5);    // major fourth
}

PHRASE_TEST (euclideanGenerationIsCorrect)
{
    const auto three = EuclideanGenerator::mask (3, 8);

    int hits = 0;
    for (auto value : three)
        if (value)
            ++hits;

    EXPECT_EQ (hits, 3);
    EXPECT_TRUE (three[0]);
    EXPECT_TRUE (three[3]);
    EXPECT_TRUE (three[6]);

    const auto five = EuclideanGenerator::mask (5, 8);
    EXPECT_EQ ((int) std::count (five.begin(), five.end(), true), 5);

    const auto full = EuclideanGenerator::mask (8, 8);
    EXPECT_EQ ((int) std::count (full.begin(), full.end(), true), 8);

    const auto empty = EuclideanGenerator::mask (0, 8);
    EXPECT_EQ ((int) std::count (empty.begin(), empty.end(), true), 0);
}

PHRASE_TEST (randomIsReproducible)
{
    Random a (99), b (99);

    for (int i = 0; i < 100; ++i)
        EXPECT_EQ (a.nextUInt(), b.nextUInt());
}
