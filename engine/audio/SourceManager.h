#pragma once

#include "audio/AudioSource.h"

#include <juce_audio_formats/juce_audio_formats.h>

namespace phraz3
{
    /**
        Owns every loaded or recorded source for the lifetime of a session.

        Loading always converts to the engine sample rate (48 kHz by default) so that
        slice positions and playback ratios have one consistent meaning.
    */
    class SourceManager
    {
    public:
        SourceManager();

        /** Loads WAV / AIFF / FLAC. Returns nullptr and fills error on failure. */
        AudioSource::Ptr loadFile (const juce::File& file, juce::String& error);

        AudioSource::Ptr addSource (AudioSource::Ptr source);

        int getNumSources() const noexcept                  { return (int) sources.size(); }
        AudioSource::Ptr getSource (int index) const        { return juce::isPositiveAndBelow (index, (int) sources.size()) ? sources[(size_t) index] : nullptr; }

        int indexOf (const AudioSource* source) const noexcept;

        double getEngineSampleRate() const noexcept         { return engineSampleRate; }
        void setEngineSampleRate (double newRate)           { engineSampleRate = newRate > 0.0 ? newRate : 48000.0; }

        void clear();

        static juce::AudioBuffer<float> resample (const juce::AudioBuffer<float>& input,
                                                  double sourceRate,
                                                  double targetRate);

    private:
        std::vector<AudioSource::Ptr> sources;
        double engineSampleRate = (double) kEngineSampleRate;

        juce::AudioFormatManager formatManager;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SourceManager)
    };
}
