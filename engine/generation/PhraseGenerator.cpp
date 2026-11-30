#include "generation/PhraseGenerator.h"

#include "generation/EuclideanGenerator.h"
#include "generation/MarkovGenerator.h"
#include "generation/Random.h"

#include <algorithm>

namespace phraz3
{
    namespace
    {
        constexpr uint64_t kMarkovSalt = 0x51ed270b9e3779b9ull;
        constexpr uint64_t kMutationSalt = 0x2545f4914f6cdd1dull;

        int sliceForPosition (int position, int poolSize, int numSlices) noexcept
        {
            if (numSlices <= 0)
                return 0;

            if (poolSize <= 1 || numSlices <= 1)
                return juce::jlimit (0, numSlices - 1, position);

            const auto scaled = (double) position * (double) (numSlices - 1)
                                 / (double) (poolSize - 1);

            return juce::jlimit (0, numSlices - 1, (int) std::lround (scaled));
        }
    }

    std::vector<int> PhraseGenerator::scaleIntervals (int scaleType)
    {
        switch (juce::jlimit (0, 4, scaleType))
        {
            case 1:  return { 0, 2, 4, 5, 7, 9, 11 };   // major
            case 2:  return { 0, 1, 3, 5, 7, 8, 10 };   // phrygian
            case 3:  return { 0, 2, 3, 5, 7, 8, 11 };   // harmonic minor
            case 4:  return { 0, 2, 3, 5, 7, 9, 10 };   // dorian
            case 0:
            default: return { 0, 2, 3, 5, 7, 8, 10 };   // natural minor
        }
    }

    juce::String PhraseGenerator::scaleName (int scaleType)
    {
        switch (juce::jlimit (0, 4, scaleType))
        {
            case 1:  return "MAJOR";
            case 2:  return "PHRYGIAN";
            case 3:  return "HARM MINOR";
            case 4:  return "DORIAN";
            case 0:
            default: return "MINOR";
        }
    }

    int PhraseGenerator::scaleSemitone (int degree, int scaleType)
    {
        const auto scale = scaleIntervals (scaleType);
        const auto octave = (int) std::floor ((double) degree / 7.0);
        const auto index = degree - octave * 7;

        return octave * 12 + scale[(size_t) juce::jlimit (0, 6, index)];
    }

    float PhraseGenerator::baseVelocity (int stepInBar, int stepsPerBar)
    {
        const auto beatStep = juce::jmax (1, stepsPerBar / 4);

        if (stepInBar == 0)
            return 1.0f;

        if (stepInBar % beatStep == 0)
            return 0.86f;

        if (stepInBar % juce::jmax (1, beatStep / 2) == 0)
            return 0.72f;

        return 0.56f;
    }

    Pattern PhraseGenerator::generate (const GenerationParams& params, int numSlices)
    {
        auto p = params;
        p.clampToLimits();

        Pattern pattern;
        pattern.params = p;
        pattern.bars = p.bars;
        pattern.stepsPerBar = p.stepsPerBar;
        pattern.seed = p.seed;
        pattern.rebuild();

        if (numSlices <= 0)
            return pattern;

        Random rng (p.seed);

        const auto poolSize = juce::jlimit (1, numSlices,
                                            (int) std::lround ((double) numSlices
                                                                 * (0.2 + 0.8 * (double) p.diversity)));

        MarkovGenerator markov (poolSize, p.seed ^ kMarkovSalt);
        markov.setNeighbourBias (0.15f + 0.85f * p.randomness);

        const auto totalSteps = pattern.getNumSteps();
        const auto stepInBar = p.stepsPerBar;

        // ---- rhythm -------------------------------------------------------
        const auto pulseTarget = (int) std::lround ((double) stepInBar
                                                     * (0.25 + 0.75 * (double) p.density)
                                                     * (0.65 + 0.35 * (double) p.complexity));
        const auto pulses = juce::jlimit (1, stepInBar, pulseTarget);

        std::vector<bool> active ((size_t) totalSteps, false);
        const auto beatStep = juce::jmax (1, stepInBar / 4);

        // Syncopation is applied per bar so that a repeated bar repeats exactly.
        auto applySyncopation = [&] (std::vector<bool>& bits)
        {
            for (int s = 0; s < stepInBar; ++s)
                if (! bits[(size_t) s] && s % beatStep != 0 && rng.chance (p.syncopation * 0.30f))
                    bits[(size_t) s] = true;
        };

        for (int bar = 0; bar < p.bars; ++bar)
        {
            std::vector<bool> bits;

            if (bar > 0 && rng.chance (p.repetition))
            {
                bits.resize ((size_t) stepInBar);

                for (int s = 0; s < stepInBar; ++s)
                    bits[(size_t) s] = active[(size_t) ((bar - 1) * stepInBar + s)];
            }
            else
            {
                bits = EuclideanGenerator::mask (pulses, stepInBar, 0);

                if (bar > 0 && rng.chance (p.randomness * 0.7f))
                {
                    const auto variedPulses = juce::jlimit (1, stepInBar, pulses + rng.rangeInt (-2, 2));
                    const auto rotation = rng.rangeInt (0, stepInBar - 1);
                    bits = EuclideanGenerator::mask (variedPulses, stepInBar, rotation);
                }

                applySyncopation (bits);
            }

            for (int s = 0; s < stepInBar; ++s)
                active[(size_t) (bar * stepInBar + s)] = bits[(size_t) s];
        }

        // ---- slice order ---------------------------------------------------
        std::vector<int> sliceSequence ((size_t) totalSteps, -1);

        for (int bar = 0; bar < p.bars; ++bar)
        {
            for (int s = 0; s < stepInBar; ++s)
            {
                const auto index = bar * stepInBar + s;

                if (! active[(size_t) index])
                    continue;

                if (bar > 0 && rng.chance (p.repetition))
                {
                    const auto previousBar = (bar - 1) * stepInBar + s;

                    if (sliceSequence[(size_t) previousBar] >= 0)
                    {
                        sliceSequence[(size_t) index] = sliceSequence[(size_t) previousBar];
                        continue;
                    }
                }

                if (s > 0 && rng.chance (p.repetition * 0.45f))
                {
                    const auto motifLength = (s % 4 == 0) ? 4 : 2;
                    const auto earlier = bar * stepInBar + s - motifLength;

                    if (earlier >= bar * stepInBar && sliceSequence[(size_t) earlier] >= 0)
                    {
                        sliceSequence[(size_t) index] = sliceSequence[(size_t) earlier];
                        continue;
                    }
                }

                sliceSequence[(size_t) index] = sliceForPosition (markov.next (rng), poolSize, numSlices);
            }
        }

        // ---- steps, pitch, articulation -----------------------------------
        const auto maxDegree = 1 + (int) std::lround ((double) p.complexity * 3.0);

        for (int s = 0; s < totalSteps; ++s)
        {
            if (sliceSequence[(size_t) s] < 0)
                continue;

            auto& step = pattern.steps[(size_t) s];
            step.sliceIndex = sliceSequence[(size_t) s];
            step.velocity = baseVelocity (s % stepInBar, stepInBar)
                             * rng.rangeFloat (0.82f, 1.0f);

            if (rng.chance (p.pitchVariation))
            {
                const auto direction = rng.chance (0.5f) ? 1 : -1;
                const auto degree = direction * rng.rangeInt (1, juce::jmax (1, maxDegree));
                step.semitones = juce::jlimit (-24, 24,
                                               scaleSemitone (degree, p.scaleType) + p.scaleRoot);
            }

            if (p.complexity > 0.30f && rng.chance (p.complexity * 0.30f))
                step.ratchets = rng.rangeInt (2, 4);

            if (rng.chance (p.randomness * 0.10f))
                step.reverse = true;

            if (s % beatStep != 0 && rng.chance (p.randomness * 0.45f))
                step.probability = rng.rangeFloat (0.55f, 0.95f);
        }

        if (p.mutation > 0.0f)
            mutate (pattern, p.mutation, p.seed ^ kMutationSalt);

        return pattern;
    }

    void PhraseGenerator::regenerate (Pattern& pattern, int numSlices)
    {
        pattern = generate (pattern.params, numSlices);
    }

    void PhraseGenerator::mutate (Pattern& pattern, float amount, uint64_t seed)
    {
        amount = juce::jlimit (0.0f, 1.0f, amount);

        if (amount <= 0.0f || pattern.steps.empty())
            return;

        std::vector<int> used;
        bool anyUnlocked = false;

        for (const auto& step : pattern.steps)
        {
            if (! step.isActive())
                continue;

            used.push_back (step.sliceIndex);

            if (! step.locked)
                anyUnlocked = true;
        }

        if (used.empty() || ! anyUnlocked)
            return;

        Random rng (seed);

        const auto operations = juce::jmax (1, (int) std::lround ((double) pattern.getNumSteps()
                                                                   * 0.25 * (double) amount));

        auto applyOneOperation = [&]() -> bool
        {
            auto& step = pattern.steps[(size_t) rng.nextInt (pattern.getNumSteps())];

            if (step.locked)
                return false;

            switch (rng.nextInt (4))
            {
                case 0:
                {
                    if (! step.isActive())
                    {
                        step.sliceIndex = used[(size_t) rng.nextInt ((int) used.size())];
                        step.velocity = 0.7f;
                        return true;
                    }

                    const auto replacement = used[(size_t) rng.nextInt ((int) used.size())];

                    if (replacement != step.sliceIndex)
                    {
                        step.sliceIndex = replacement;
                        return true;
                    }

                    return false;
                }

                case 1:
                {
                    if (! step.isActive())
                        return false;

                    const auto before = step.semitones;
                    step.semitones = juce::jlimit (-24, 24, step.semitones
                                                             + (rng.chance (0.5f) ? 1 : -1) * rng.rangeInt (1, 5));
                    return step.semitones != before;
                }

                case 2:
                {
                    if (! step.isActive())
                        return false;

                    const auto before = step.ratchets;
                    step.ratchets = juce::jlimit (1, 4, rng.chance (0.5f) ? step.ratchets + 1 : step.ratchets - 1);
                    return step.ratchets != before;
                }

                case 3:
                default:
                {
                    if (! step.isActive())
                        return false;

                    step.probability = juce::jlimit (0.35f, 1.0f,
                                                     step.probability + (rng.chance (0.5f) ? -0.15f : 0.15f));
                    return true;
                }
            }
        };

        bool changed = false;

        for (int i = 0; i < operations; ++i)
            changed = applyOneOperation() || changed;

        // Guarantee a visible change even when the dice keep landing on no-ops.
        if (! changed)
        {
            auto firstActive = std::find_if (pattern.steps.begin(), pattern.steps.end(),
                                             [] (const Step& s) { return s.isActive() && ! s.locked; });

            if (firstActive != pattern.steps.end())
                firstActive->reverse = ! firstActive->reverse;
        }
    }

    void PhraseGenerator::roll (Pattern& pattern, const GenerationParams& params,
                                int numSlices, uint64_t seed)
    {
        if (numSlices <= 0)
            return;

        // Hand-built rhythmic cells, applied per bar and scaled to the resolution.
        static const std::vector<std::vector<int>> templates
        {
            { 0, 3, 6, 10, 12, 14 },            // broken beat
            { 0, 4, 8, 12 },                    // four on the floor
            { 0, 2, 3, 6, 8, 10, 11, 14 },      // gallop
            { 0, 1, 2, 4, 6, 7, 8, 10, 12, 14, 15 }, // stutter
            { 0, 6, 8, 14 },                    // half time
            { 0, 3, 4, 7, 10, 11, 14 },         // riddim
            { 0, 2, 5, 8, 10, 13 },             // syncopated
            { 0, 4, 7, 8, 12, 15 }              // staggered
        };

        auto fresh = generate (params, numSlices);
        fresh.seed = seed;

        const auto& cell = templates[(size_t) (seed % templates.size())];
        const auto stepsPerBar = juce::jmax (4, fresh.stepsPerBar);
        Random rng (seed ^ 0x2545f4914f6cdd1dull);

        for (int i = 0; i < fresh.getNumSteps(); ++i)
        {
            if (pattern.steps[(size_t) i].locked)
            {
                fresh.steps[(size_t) i] = pattern.steps[(size_t) i];
                continue;
            }

            const auto inBar = i % stepsPerBar;

            const auto isHit = std::any_of (cell.begin(), cell.end(), [&] (int step)
            {
                return ((step * stepsPerBar) / 16) == inBar;
            });

            auto& step = fresh.steps[(size_t) i];

            if (! isHit)
            {
                step.clear();
                continue;
            }

            if (! step.isActive())
            {
                step.sliceIndex = rng.nextInt (numSlices);
                step.velocity = 0.85f;
                step.probability = 1.0f;
            }
        }

        pattern = fresh;
    }
}
