#pragma once

#include <cstdint>
#include <random>
#include <vector>

namespace phraz3
{
    /**
        Small deterministic RNG wrapper.

        Every generative result in PHRAZ3 must be reproducible from its seed, so all
        randomness flows through this class and never through std::random_device.
    */
    class Random
    {
    public:
        explicit Random (uint64_t seed = 0x9e3779b97f4a7c15ull) { reseed (seed); }

        void reseed (uint64_t seed) noexcept
        {
            generator.seed (seed == 0 ? 0x9e3779b97f4a7c15ull : seed);
        }

        uint32_t nextUInt() noexcept
        {
            return (uint32_t) (generator() >> 32);
        }

        uint64_t nextSeed() noexcept
        {
            return generator();
        }

        int nextInt (int maxExclusive) noexcept
        {
            if (maxExclusive <= 0)
                return 0;

            return (int) (nextUInt() % (uint32_t) maxExclusive);
        }

        int rangeInt (int low, int highInclusive) noexcept
        {
            if (highInclusive <= low)
                return low;

            return low + nextInt (highInclusive - low + 1);
        }

        float nextFloat() noexcept
        {
            return (float) ((generator() >> 11) * (1.0 / 9007199254740992.0));
        }

        float rangeFloat (float low, float high) noexcept
        {
            return low + (high - low) * nextFloat();
        }

        bool chance (float probability) noexcept
        {
            return probability > 0.0f && nextFloat() < probability;
        }

        template <typename T>
        const T& pick (const std::vector<T>& values) noexcept
        {
            return values[(size_t) nextInt ((int) values.size())];
        }

    private:
        std::mt19937_64 generator;
    };
}
