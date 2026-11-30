#pragma once

#include "core/Types.h"
#include "generation/Random.h"

#include <vector>

namespace phraz3
{
    /**
        First-order Markov chain over slice positions.

        Rows are weighted so that nearby slice indices are preferred, which keeps
        generated phrases coherent instead of sounding like random sample spam.
    */
    class MarkovGenerator
    {
    public:
        MarkovGenerator() = default;
        MarkovGenerator (int numStates, uint64_t seed);

        void reset (int numStates, uint64_t seed);
        void setNeighbourBias (float bias);   // 0 = uniform, 1 = strongly local
        void setState (int state) noexcept;
        int getCurrent() const noexcept { return current; }

        int next (Random& random);

    private:
        int numStates = 0;
        int current = 0;
        float neighbourBias = 0.5f;
        std::vector<std::vector<float>> cumulativeRows;

        void buildRows();
    };
}
