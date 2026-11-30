#pragma once

#include "audio/AudioSource.h"
#include "slicing/Slice.h"

namespace phraz3
{
    /** A slice resolved against its audio, ready to be triggered by a voice. */
    struct PlaybackSlice
    {
        AudioSource::Ptr source;
        int   startSample = 0;
        int   endSample   = 0;
        float gain        = 1.0f;
        float pan         = 0.0f;
        float rate        = 1.0f;
        bool  reversed    = false;
        int   bus         = 0;      // 0 dry, 1 bus A, 2 bus B
        float fade        = 0.0f;   // 0..1, up to half of the slice
        SliceFx fx;

        int getLengthSamples() const noexcept { return juce::jmax (0, endSample - startSample); }
        bool isValid() const noexcept         { return source != nullptr && getLengthSamples() > 8; }
    };

    /**
        A slice pre-rendered at a fixed pitch (and optional stretch) so that pitch
        changes no longer move the slice's duration.
    */
    struct RenderedVariant
    {
        int sliceIndex = -1;
        int semitones  = 0;             // absolute: step offset + global transpose
        AudioSource::Ptr audio;         // unity rate, already pitched / stretched
    };

    /** One resolved sequencer step. entryIndex points into the published entry table. */
    struct PlaybackStep
    {
        int   entryIndex  = -1;
        int   sliceIndex  = -1;
        float velocity    = 0.8f;
        float pitchRatio  = 1.0f;
        bool  reverse     = false;
        int   ratchets    = 1;
        float probability = 1.0f;
    };

    inline constexpr int kMaxPlaybackEntries = kMaxSlices + 256;
    inline constexpr int kMaxVariants        = 256;
}
