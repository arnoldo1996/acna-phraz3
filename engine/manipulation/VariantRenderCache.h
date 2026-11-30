#pragma once

#include "manipulation/SliceRenderCache.h"

#include <deque>
#include <set>

namespace phraz3
{
    /**
        Background renderer for preserve-duration variants.

        The audio thread never waits for a render: `request()` returns whatever is
        already cached and queues the rest on a low-priority worker thread.
        Finished renders trigger `onVariantsChanged` (call it from any thread) so the
        app can republish the player snapshot and pick them up.
    */
    class VariantRenderCache : private juce::Thread
    {
    public:
        explicit VariantRenderCache (bool startWorkerThread = true);
        ~VariantRenderCache() override;

        void syncTo (AudioSource::Ptr source, const std::vector<Slice>& slices);
        void clear();

        /** Returns ready variants and queues missing ones for background rendering. */
        std::vector<RenderedVariant> request (const Pattern& pattern, int transposeSemitones,
                                              PitchMode mode);

        bool isBusy() const noexcept        { return busy.load (std::memory_order_relaxed); }
        int getPendingCount() const noexcept;
        int getCachedCount() const noexcept;

        /** Renders every queued job on the calling thread (tests, offline work). */
        void drainOnCurrentThread();

        /** Called from the worker thread whenever new variants are ready. */
        std::function<void()> onVariantsChanged;

    private:
        struct Job
        {
            juce::uint64 key = 0;
            int sliceIndex = -1;
            int semitones = 0;
            int generation = 0;
        };

        void run() override;
        void processJob (const Job& job);

        mutable juce::CriticalSection lock;
        AudioSource::Ptr source;
        std::vector<Slice> slices;
        int generation = 0;

        std::map<juce::uint64, AudioSource::Ptr> cache;
        std::deque<Job> queue;
        std::set<juce::uint64> queued;

        std::atomic<bool> busy { false };
        std::atomic<int> inFlight { 0 };

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VariantRenderCache)
    };
}
