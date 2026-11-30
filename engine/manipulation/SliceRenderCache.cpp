#include "manipulation/SliceRenderCache.h"

#include "audio/SourceManager.h"
#include "manipulation/TimeStretcher.h"

#include <set>

namespace phraz3
{
    void SliceRenderCache::setSource (AudioSource::Ptr newSource, const std::vector<Slice>& newSlices)
    {
        source = std::move (newSource);
        slices = newSlices;
        cache.clear();
    }

    void SliceRenderCache::clear()
    {
        cache.clear();
    }

    void SliceRenderCache::syncTo (AudioSource::Ptr newSource, const std::vector<Slice>& newSlices)
    {
        if (newSource.get() != source.get() || slices.size() != newSlices.size())
        {
            source = std::move (newSource);
            slices = newSlices;
            cache.clear();
            return;
        }

        for (size_t i = 0; i < slices.size(); ++i)
        {
            if (slices[i].startSample != newSlices[i].startSample
                 || slices[i].endSample != newSlices[i].endSample
                 || std::abs (slices[i].stretch - newSlices[i].stretch) > 1.0e-4f)
            {
                slices = newSlices;
                cache.clear();
                return;
            }
        }

        slices = newSlices;
    }

    juce::uint64 SliceRenderCache::makeKey (int sliceIndex, int semitones) noexcept
    {
        return ((juce::uint64) (juce::jlimit (0, 65535, sliceIndex)) << 20)
                 | (juce::uint64) (semitones + 512);
    }

    juce::int64 SliceRenderCache::getMemoryBytes() const noexcept
    {
        juce::int64 total = 0;

        for (const auto& entry : cache)
            if (entry.second != nullptr)
                total += (juce::int64) entry.second->getNumSamples()
                          * entry.second->getNumChannels() * (juce::int64) sizeof (float);

        return total;
    }

    std::vector<RenderedVariant> SliceRenderCache::prepare (const Pattern& pattern,
                                                            int transposeSemitones,
                                                            PitchMode mode)
    {
        std::vector<RenderedVariant> result;

        if (mode != PitchMode::preserveDuration || source == nullptr || slices.empty())
            return result;

        std::set<std::pair<int, int>> needed;

        for (const auto& step : pattern.steps)
        {
            if (! step.isActive()
                 || ! juce::isPositiveAndBelow (step.sliceIndex, (int) slices.size()))
                continue;

            const auto& slice = slices[(size_t) step.sliceIndex];
            const auto semitones = step.semitones + transposeSemitones;
            const auto identity = semitones == 0 && std::abs (slice.stretch - 1.0f) < 1.0e-3f;

            if (! identity)
                needed.insert ({ step.sliceIndex, semitones });
        }

        for (const auto& request : needed)
        {
            const auto key = makeKey (request.first, request.second);
            auto found = cache.find (key);

            if (found == cache.end())
            {
                if ((int) cache.size() >= maxEntries)
                    cache.clear();

                auto rendered = renderSlice (*source, slices[(size_t) request.first],
                                             request.second, source->getSampleRate());

                if (rendered == nullptr)
                    continue;

                found = cache.emplace (key, rendered).first;
            }

            result.push_back ({ request.first, request.second, found->second });
        }

        return result;
    }

    AudioSource::Ptr SliceRenderCache::renderSlice (const AudioSource& source,
                                                    const Slice& slice,
                                                    int semitones,
                                                    double sampleRate)
    {
        const auto length = slice.getLengthSamples();

        if (length < 32 || source.getNumChannels() <= 0 || sampleRate <= 0.0)
            return nullptr;

        juce::AudioBuffer<float> working (source.getNumChannels(), length);

        for (int ch = 0; ch < source.getNumChannels(); ++ch)
            working.copyFrom (ch, 0, source.getBuffer(), ch, slice.startSample, length);

        const auto pitchRatio = std::pow (2.0, (double) semitones / 12.0);
        const auto stretch = juce::jlimit (0.25f, 4.0f, slice.stretch);

        if (std::abs (pitchRatio - 1.0) > 1.0e-4)
            working = SourceManager::resample (working, sampleRate * pitchRatio, sampleRate);

        // Resampling already changed the duration by 1/pitchRatio; stretching by
        // stretch * pitchRatio restores the original length times the stretch.
        const auto ratio = (double) stretch * pitchRatio;

        if (std::abs (ratio - 1.0) > 1.0e-4)
            working = TimeStretcher::stretch (working, ratio, sampleRate);

        const auto name = slice.tag.isNotEmpty() ? slice.tag
                                                 : ("slice " + juce::String (slice.id));

        return new AudioSource (name, std::move (working), sampleRate);
    }
}
