#include "generation/EuclideanGenerator.h"

namespace phraz3
{
    std::vector<bool> EuclideanGenerator::mask (int pulses, int steps, int rotation)
    {
        std::vector<bool> result;

        if (steps <= 0)
            return result;

        result.assign ((size_t) steps, false);
        pulses = juce::jlimit (0, steps, pulses);

        if (pulses <= 0)
            return result;

        if (pulses >= steps)
        {
            std::fill (result.begin(), result.end(), true);
            return result;
        }

        const auto shifted = ((rotation % steps) + steps) % steps;

        for (int i = 0; i < steps; ++i)
        {
            const auto value = (i * pulses) % steps;

            if (value < pulses)
                result[(size_t) ((i + shifted) % steps)] = true;
        }

        return result;
    }

    std::vector<int> EuclideanGenerator::pattern (int pulses, int steps, int rotation)
    {
        std::vector<int> result;
        const auto bits = mask (pulses, steps, rotation);

        for (int i = 0; i < (int) bits.size(); ++i)
            if (bits[(size_t) i])
                result.push_back (i);

        return result;
    }
}
