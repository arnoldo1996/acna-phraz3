#pragma once

#include "slicing/Slice.h"

namespace phraz3
{
    struct SliceSettings
    {
        SliceMode mode            = SliceMode::transient;
        double    bpm             = 140.0;
        int       stepsPerBeat    = 4;        // grid resolution: 4 = sixteenth notes
        int       fixedSliceCount = 16;       // used by SliceMode::fixedCount
        float     sensitivity     = 0.5f;
        double    minSliceSeconds = 0.045;
        double    minSilenceDb    = -42.0;
        bool      analysePitch    = true;
        std::vector<int> manualMarkers;
    };

    /**
        Turns a source into slices using the requested strategy. Pure function: the
        source is never modified.
    */
    class Slicer
    {
    public:
        static std::vector<Slice> slice (const AudioSource& source, const SliceSettings& settings);

        /** Boundary positions only, useful for previewing a mode before committing. */
        static std::vector<int> findBoundaries (const AudioSource& source, const SliceSettings& settings);
    };
}
