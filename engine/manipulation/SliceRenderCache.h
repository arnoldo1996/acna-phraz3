#pragma once

#include "generation/Pattern.h"
#include "playback/PlaybackSlice.h"
#include "slicing/Slice.h"

#include <map>

namespace phraz3
{
    /**
        Renders the pitched / stretched copies that make pitch and duration
        independent.

        Only the (slice, semitone) pairs a pattern actually uses are rendered, and
        results are cached, so knob tweaks reuse earlier renders instead of
        rebuilding everything. The cache lives on the message thread; the
        audio thread only ever sees finished AudioSource objects through the
        player's published snapshot.
    */
    class SliceRenderCache
    {
    public:
        void setSource (AudioSource::Ptr newSource, const std::vector<Slice>& newSlices);

        /** Updates the slice copy, clearing the cache only when something that
            affects rendering (bounds or stretch) actually changed. */
        void syncTo (AudioSource::Ptr newSource, const std::vector<Slice>& newSlices);
        void clear();

        void setMaxEntries (int maximum) noexcept   { maxEntries = juce::jmax (8, maximum); }
        int getNumCached() const noexcept           { return (int) cache.size(); }
        juce::int64 getMemoryBytes() const noexcept;

        /** Builds (or reuses) every variant the pattern needs. Empty in varispeed mode. */
        std::vector<RenderedVariant> prepare (const Pattern& pattern,
                                              int transposeSemitones,
                                              PitchMode mode);

        /** Pitch-shift and/or stretch one slice. Returns a copy for the identity case. */
        static AudioSource::Ptr renderSlice (const AudioSource& source,
                                             const Slice& slice,
                                             int semitones,
                                             double sampleRate);

    private:
        static juce::uint64 makeKey (int sliceIndex, int semitones) noexcept;

        AudioSource::Ptr source;
        std::vector<Slice> slices;
        std::map<juce::uint64, AudioSource::Ptr> cache;
        int maxEntries = 192;
    };
}
