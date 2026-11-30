#pragma once

#include "core/Types.h"

#include <vector>

namespace phraz3
{
    /**
        Euclidean rhythm generation via the bucket method, which produces the same
        family of maximal-even patterns as Bjorklund's algorithm in O(n).
    */
    class EuclideanGenerator
    {
    public:
        static std::vector<bool> mask (int pulses, int steps, int rotation = 0);
        static std::vector<int> pattern (int pulses, int steps, int rotation = 0);
    };
}
