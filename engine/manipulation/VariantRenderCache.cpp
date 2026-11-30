#include "manipulation/VariantRenderCache.h"

namespace phraz3
{
    namespace
    {
        juce::uint64 makeVariantKey (int sliceIndex, int semitones) noexcept
        {
            return ((juce::uint64) (juce::jlimit (0, 65535, sliceIndex)) << 20)
                     | (juce::uint64) (semitones + 512);
        }
    }

    VariantRenderCache::VariantRenderCache (bool startWorkerThread)
        : juce::Thread ("PHRAZ3 variant renderer")
    {
        if (startWorkerThread)
            startThread (juce::Thread::Priority::normal);
    }

    VariantRenderCache::~VariantRenderCache()
    {
        signalThreadShouldExit();
        notify();
        stopThread (3000);
        onVariantsChanged = nullptr;
    }

    void VariantRenderCache::syncTo (AudioSource::Ptr newSource, const std::vector<Slice>& newSlices)
    {
        const juce::ScopedLock scoped (lock);

        auto invalidate = newSource.get() != source.get() || slices.size() != newSlices.size();

        if (! invalidate)
        {
            for (size_t i = 0; i < slices.size(); ++i)
            {
                if (slices[i].startSample != newSlices[i].startSample
                     || slices[i].endSample != newSlices[i].endSample
                     || std::abs (slices[i].stretch - newSlices[i].stretch) > 1.0e-4f)
                {
                    invalidate = true;
                    break;
                }
            }
        }

        source = std::move (newSource);
        slices = newSlices;

        if (invalidate)
        {
            ++generation;
            cache.clear();
            queue.clear();
            queued.clear();
        }
    }

    void VariantRenderCache::clear()
    {
        const juce::ScopedLock scoped (lock);
        ++generation;
        cache.clear();
        queue.clear();
        queued.clear();
    }

    int VariantRenderCache::getPendingCount() const noexcept
    {
        const juce::ScopedLock scoped (lock);
        return (int) queue.size() + inFlight.load (std::memory_order_relaxed);
    }

    int VariantRenderCache::getCachedCount() const noexcept
    {
        const juce::ScopedLock scoped (lock);
        return (int) cache.size();
    }

    std::vector<RenderedVariant> VariantRenderCache::request (const Pattern& pattern,
                                                              int transposeSemitones,
                                                              PitchMode mode)
    {
        std::vector<RenderedVariant> result;

        if (mode != PitchMode::preserveDuration)
            return result;

        std::set<std::pair<int, int>> needed;
        std::set<int> usedSlices;

        for (const auto& step : pattern.steps)
        {
            if (! step.isActive())
                continue;

            usedSlices.insert (step.sliceIndex);
            needed.insert ({ step.sliceIndex, step.semitones + transposeSemitones });
        }

        const juce::ScopedLock scoped (lock);

        if (source == nullptr)
            return result;

        for (const auto& request : needed)
        {
            if (! juce::isPositiveAndBelow (request.first, (int) slices.size()))
                continue;

            const auto& slice = slices[(size_t) request.first];
            const auto identity = request.second == 0 && std::abs (slice.stretch - 1.0f) < 1.0e-3f;

            if (identity)
                continue;

            const auto key = makeVariantKey (request.first, request.second);
            const auto found = cache.find (key);

            if (found != cache.end())
            {
                result.push_back ({ request.first, request.second, found->second });
                continue;
            }

            if (queued.find (key) == queued.end())
            {
                queue.push_back ({ key, request.first, request.second, generation });
                queued.insert (key);
            }
        }

        if (! queue.empty())
            notify();

        return result;
    }

    void VariantRenderCache::run()
    {
        while (! threadShouldExit())
        {
            Job job;
            bool hasJob = false;

            {
                const juce::ScopedLock scoped (lock);

                if (! queue.empty())
                {
                    job = queue.front();
                    queue.pop_front();
                    hasJob = true;
                }
            }

            // Never hold the lock while sleeping: the message thread must be able
            // to publish and queue work at any time.
            if (! hasJob)
            {
                juce::Thread::sleep (20);
                continue;
            }

            processJob (job);
        }
    }

    void VariantRenderCache::drainOnCurrentThread()
    {
        for (;;)
        {
            Job job;

            {
                const juce::ScopedLock scoped (lock);

                if (queue.empty())
                    break;

                job = queue.front();
                queue.pop_front();
            }

            processJob (job);
        }
    }

    void VariantRenderCache::processJob (const Job& job)
    {
        AudioSource::Ptr localSource;
        Slice localSlice;

        {
            const juce::ScopedLock scoped (lock);

            if (job.generation == generation
                 && juce::isPositiveAndBelow (job.sliceIndex, (int) slices.size()))
            {
                localSource = source;
                localSlice = slices[(size_t) job.sliceIndex];
            }
        }

        if (localSource == nullptr)
        {
            const juce::ScopedLock scoped (lock);
            queued.erase (job.key);
            return;
        }

        busy.store (true, std::memory_order_relaxed);
        inFlight.fetch_add (1, std::memory_order_relaxed);

        auto rendered = SliceRenderCache::renderSlice (*localSource, localSlice,
                                                       job.semitones,
                                                       localSource->getSampleRate());

        busy.store (false, std::memory_order_relaxed);
        inFlight.fetch_sub (1, std::memory_order_relaxed);

        bool inserted = false;

        {
            const juce::ScopedLock scoped (lock);
            queued.erase (job.key);

            if (job.generation == generation && rendered != nullptr)
            {
                cache[job.key] = rendered;
                inserted = true;
            }
        }

        if (inserted && onVariantsChanged != nullptr)
            onVariantsChanged();
    }
}
