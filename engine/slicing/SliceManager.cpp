#include "slicing/SliceManager.h"

namespace phraz3
{
    void SliceManager::setSource (AudioSource::Ptr newSource, int newSourceIndex)
    {
        source = std::move (newSource);
        sourceIndex = newSourceIndex;
    }

    void SliceManager::clear()
    {
        slices.clear();
        source = nullptr;
        sourceIndex = 0;
    }

    Slice* SliceManager::getSlice (int index) noexcept
    {
        return juce::isPositiveAndBelow (index, (int) slices.size()) ? &slices[(size_t) index] : nullptr;
    }

    const Slice* SliceManager::getSlice (int index) const noexcept
    {
        return juce::isPositiveAndBelow (index, (int) slices.size()) ? &slices[(size_t) index] : nullptr;
    }

    int SliceManager::addSlice (Slice slice)
    {
        slice.id = (int) slices.size();
        slice.sourceIndex = sourceIndex;
        slices.push_back (slice);

        return slice.id;
    }

    void SliceManager::removeSlice (int index)
    {
        if (! juce::isPositiveAndBelow (index, (int) slices.size()))
            return;

        slices.erase (slices.begin() + index);

        for (int i = 0; i < (int) slices.size(); ++i)
            slices[(size_t) i].id = i;
    }

    void SliceManager::clearSlices()
    {
        slices.clear();
    }

    void SliceManager::replaceSlices (std::vector<Slice> newSlices)
    {
        slices = std::move (newSlices);

        for (int i = 0; i < (int) slices.size(); ++i)
        {
            slices[(size_t) i].id = i;
            slices[(size_t) i].sourceIndex = sourceIndex;
        }
    }

    void SliceManager::setSourceIndex (int newIndex)
    {
        sourceIndex = newIndex;

        for (auto& slice : slices)
            slice.sourceIndex = newIndex;
    }

    int SliceManager::splitSlice (int index, const AudioSource& audioSource)
    {
        auto* slice = getSlice (index);

        if (slice == nullptr)
            return -1;

        const auto length = slice->getLengthSamples();

        if (length < 64)
            return -1;

        const auto midpoint = slice->startSample + length / 2;

        Slice second = *slice;
        second.startSample = midpoint;
        second.endSample = slice->endSample;

        slice->endSample = midpoint;

        slice->pitch = PitchDetector::estimateSource (audioSource, slice->startSample,
                                                     slice->getLengthSamples());
        second.pitch = PitchDetector::estimateSource (audioSource, second.startSample,
                                                      second.getLengthSamples());

        slice->tag = slice->pitch.isTonal() ? slice->pitch.noteName() : juce::String();
        second.tag = second.pitch.isTonal() ? second.pitch.noteName() : juce::String();

        slices.push_back (second);
        slices.back().id = (int) slices.size() - 1;

        return slices.back().id;
    }

    int SliceManager::analysePitch (bool onlyMissing)
    {
        if (source == nullptr)
            return 0;

        PitchDetector::Settings settings;
        settings.frameSize = 2048;
        settings.hopSize = 1024;
        settings.maxFrames = 3;

        int analysed = 0;

        for (auto& slice : slices)
        {
            if (onlyMissing && slice.pitch.midiNote >= 0)
                continue;

            slice.pitch = PitchDetector::estimateSource (*source, slice.startSample,
                                                         slice.getLengthSamples(), settings);

            if (slice.pitch.isTonal() && slice.tag.isEmpty())
                slice.tag = slice.pitch.noteName();

            ++analysed;
        }

        return analysed;
    }
}
