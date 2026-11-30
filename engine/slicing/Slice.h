#pragma once

#include "audio/AudioSource.h"
#include "analysis/PitchDetector.h"

namespace phraz3
{
    /**
        Per-slice processing. Applied per voice at playback time, so edits are
        instant and identical in live playback and export.
    */
    struct SliceFx
    {
        bool  filterEnabled = false;
        int   filterType    = 0;        // 0 low-pass, 1 high-pass, 2 band-pass
        float cutoffHz      = 9000.0f;
        float resonance     = 0.15f;    // 0..1
        float drive         = 0.0f;     // 0..1
        float tone          = 0.60f;    // 0 dark .. 1 bright
        float crush         = 0.0f;     // 0..1 (16 -> 4 bit + rate hold)
        float mix           = 1.0f;

        /** Chain order: each slot is 0 = drive, 1 = filter, 2 = crush. */
        int   order[3] { 0, 1, 2 };

        bool isActive() const noexcept
        {
            return (filterEnabled || drive > 0.001f || crush > 0.001f) && mix > 0.001f;
        }

        juce::String filterTypeName() const
        {
            switch (juce::jlimit (0, 2, filterType))
            {
                case 1:  return "HP";
                case 2:  return "BP";
                default: return "LP";
            }
        }
    };

    /**
        One addressable region of a source.

        A slice never owns audio; it points at its source and stores sample offsets,
        playback settings and its last pitch estimate.
    */
    struct Slice
    {
        int          id          = 0;
        int          sourceIndex = 0;
        int          startSample = 0;
        int          endSample   = 0;

        float        gain        = 1.0f;
        float        pan         = 0.0f;      // -1 left .. +1 right
        bool         reversed    = false;
        float        playbackRate = 1.0f;     // varispeed factor (pitch and time)
        float        stretch      = 1.0f;     // duration factor with pitch preserved (1 = original)

        /** 0 = dry, 1 = bus A, 2 = bus B. */
        int          bus = 0;

        /** Slice fade-in, 0..1 (up to half of the slice length). */
        float        fade = 0.0f;

        PitchEstimate pitch;

        SliceFx      fx;

        juce::String tag;
        bool         processed = false;

        int getLengthSamples() const noexcept
        {
            return juce::jmax (0, endSample - startSample);
        }

        double getLengthSeconds (double sampleRate) const noexcept
        {
            return sampleRate > 0.0 ? (double) getLengthSamples() / sampleRate : 0.0;
        }

        bool isValid() const noexcept { return getLengthSamples() > 8; }
    };
}
