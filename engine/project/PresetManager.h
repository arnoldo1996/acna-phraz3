#pragma once

#include "audio/AudioSource.h"
#include "project/ProjectState.h"

namespace phraz3
{
    /**
        Self-contained preset (.phraz3p): project JSON plus the source audio, zipped
        together so a preset can be shared without hunting for samples.
    */
    class PresetManager
    {
    public:
        static bool save (const ProjectState& project,
                          const AudioSource::Ptr& source,
                          const juce::File& destination,
                          juce::String& error);

        static bool load (const juce::File& presetFile,
                          ProjectState& project,
                          AudioSource::Ptr& source,
                          double targetSampleRate,
                          juce::String& error);

        static bool isPresetFile (const juce::File& file);
    };
}
