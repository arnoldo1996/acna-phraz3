#include "generation/MarkovGenerator.h"

namespace phraz3
{
    MarkovGenerator::MarkovGenerator (int numStatesIn, uint64_t seed)
    {
        reset (numStatesIn, seed);
    }

    void MarkovGenerator::reset (int numStatesIn, uint64_t seed)
    {
        juce::ignoreUnused (seed);

        numStates = juce::jmax (1, numStatesIn);
        current = 0;
        buildRows();
    }

    void MarkovGenerator::setNeighbourBias (float bias)
    {
        neighbourBias = juce::jlimit (0.0f, 1.0f, bias);
        buildRows();
    }

    void MarkovGenerator::setState (int state) noexcept
    {
        current = juce::jlimit (0, numStates - 1, state);
    }

    void MarkovGenerator::buildRows()
    {
        cumulativeRows.assign ((size_t) numStates, {});

        for (int from = 0; from < numStates; ++from)
        {
            auto& row = cumulativeRows[(size_t) from];
            row.assign ((size_t) numStates, 0.0f);

            float total = 0.0f;

            for (int to = 0; to < numStates; ++to)
            {
                const auto distance = std::abs (to - from);
                const auto local = 1.0f / (1.0f + (float) distance * 2.0f);

                // Wrap-around neighbours keep the ends of the pool connected.
                const auto wrapped = std::abs (((to - from) + numStates) % numStates);
                const auto wrapLocal = 1.0f / (1.0f + (float) wrapped * 2.0f);

                const auto weight = (1.0f - neighbourBias) + neighbourBias * juce::jmax (local, wrapLocal);

                total += weight;
                row[(size_t) to] = total;
            }

            if (total > 0.0f)
                for (auto& value : row)
                    value /= total;
        }
    }

    int MarkovGenerator::next (Random& random)
    {
        if (numStates <= 1)
            return 0;

        const auto& row = cumulativeRows[(size_t) current];
        const auto target = random.nextFloat();
        int chosen = numStates - 1;

        for (int i = 0; i < numStates; ++i)
        {
            if (target <= row[(size_t) i])
            {
                chosen = i;
                break;
            }
        }

        current = chosen;
        return current;
    }
}
