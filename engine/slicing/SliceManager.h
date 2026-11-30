#pragma once

#include "slicing/Slice.h"

namespace phraz3
{
    /**
        The slice bank for the currently loaded source.

        Owns slice data only; the audio itself stays in SourceManager.
    */
    class SliceManager
    {
    public:
        SliceManager() = default;

        void setSource (AudioSource::Ptr source, int sourceIndex);
        void clear();

        AudioSource::Ptr getSource() const noexcept             { return source; }
        int getSourceIndex() const noexcept                     { return sourceIndex; }

        const std::vector<Slice>& getSlices() const noexcept    { return slices; }
        int getNumSlices() const noexcept                       { return (int) slices.size(); }

        Slice* getSlice (int index) noexcept;
        const Slice* getSlice (int index) const noexcept;

        int addSlice (Slice slice);
        void removeSlice (int index);
        void clearSlices();
        void replaceSlices (std::vector<Slice> newSlices);
        void setSourceIndex (int newIndex);

        /** Splits a slice in half, re-analysing both halves. Returns the new index. */
        int splitSlice (int index, const AudioSource& source);

        /** Re-runs pitch estimation on slices that do not have a result yet, or all of them. */
        int analysePitch (bool onlyMissing = true);

        void setChangeCallback (std::function<void()> callback) { onChange = std::move (callback); }
        void notifyChange() const                               { if (onChange) onChange(); }

    private:
        std::vector<Slice> slices;
        AudioSource::Ptr source;
        int sourceIndex = 0;
        std::function<void()> onChange;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SliceManager)
    };
}
