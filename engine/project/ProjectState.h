#pragma once

#include "generation/Pattern.h"
#include "slicing/Slice.h"

namespace phraz3
{
    /**
        Versioned project document.

        V1 stores a single JSON manifest referencing the source audio by absolute
        path. The planned .phraz3 package (manifest + managed assets) will build on
        this same schema; migration hooks already switch on `version`.
    */
    class ProjectState
    {
    public:
        static constexpr int currentVersion = 1;

        juce::String name = "Untitled Phrase";
        double tempo = 140.0;
        TimeSignature timeSignature;
        juce::String key = "F MINOR";

        float masterGain = 0.9f;
        int transposeSemitones = 0;
        PitchMode pitchMode = PitchMode::varispeed;
        double phraseRate = 1.0;
        bool monitorInput = false;
        float monitorInputGain = 1.0f;
        int midiTriggerMode = 0;

        float feelChance = 0.0f;
        float feelNudge = 0.0f;
        float feelRandomPitch = 0.0f;
        float feelTighten = 0.0f;

        BusASettings busA;
        BusBSettings busB;

        juce::String sourcePath;
        double sourceSampleRate = 48000.0;
        int sourceChannels = 2;

        std::vector<Slice> slices;
        Pattern pattern;

        juce::var toVar() const;
        bool fromVar (const juce::var& data, juce::String& error);

        bool save (const juce::File& file, juce::String& error) const;
        bool load (const juce::File& file, juce::String& error);

        juce::MemoryBlock toMemoryBlock() const;
        bool fromMemoryBlock (const void* data, size_t numBytes, juce::String& error);

        static juce::var pitchToVar (const PitchEstimate& pitch);
        static PitchEstimate pitchFromVar (const juce::var& data);

    private:
        bool migrate (juce::var& root, int foundVersion, juce::String& error);
    };
}
