#pragma once

#include "generation/Pattern.h"
#include "slicing/Slice.h"

namespace phraz3
{
    /**
        Offline rendering.

        Rendering intentionally runs the same PhrasePlayer used for live playback,
        so what you export is exactly what you auditioned.
    */
    class AudioRenderer
    {
    public:
        struct Options
        {
            double sampleRate        = 48000.0;
            double bpm               = 140.0;
            int    bitDepth          = 24;       // 16, 24 or 32 (float)
            bool   normalise         = false;
            double tailSeconds       = 0.30;
            float  masterGain        = 0.90f;
            int    transposeSemitones = 0;
            bool   includeTail       = true;
            PitchMode pitchMode      = PitchMode::varispeed;
            double phraseRate        = 1.0;
        };

        struct Result
        {
            bool  ok = false;
            float peak = 0.0f;
            double durationSeconds = 0.0;
            juce::String error;
        };

        static juce::AudioBuffer<float> renderBuffer (const AudioSource::Ptr& source,
                                                      const std::vector<Slice>& slices,
                                                      const Pattern& pattern,
                                                      const Options& options,
                                                      float& peakOut);

        static Result renderToFile (const AudioSource::Ptr& source,
                                    const std::vector<Slice>& slices,
                                    const Pattern& pattern,
                                    const juce::File& destination,
                                    const Options& options);

        /** ACNA_PHRAZ3_140BPM_FM_001.wav */
        static juce::String buildFileName (const juce::String& prefix,
                                           double bpm,
                                           const juce::String& tag,
                                           int index,
                                           int totalCount);

        static juce::File makeUniqueFile (const juce::File& directory, const juce::String& fileName);
    };
}
