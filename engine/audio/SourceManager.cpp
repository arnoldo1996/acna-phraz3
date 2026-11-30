#include "audio/SourceManager.h"

#include <juce_audio_formats/juce_audio_formats.h>

namespace phraz3
{
    SourceManager::SourceManager()
    {
        formatManager.registerBasicFormats();
    }

    AudioSource::Ptr SourceManager::loadFile (const juce::File& file, juce::String& error)
    {
        error.clear();

        if (! file.existsAsFile())
        {
            error = "File not found: " + file.getFullPathName();
            return nullptr;
        }

        std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));

        if (reader == nullptr)
        {
            error = "Unsupported or unreadable audio file: " + file.getFileName();
            return nullptr;
        }

        const auto numSamples  = (int) juce::jmin (juce::int64 (std::numeric_limits<int>::max() - 8),
                                                   reader->lengthInSamples);
        const auto numChannels = juce::jlimit (1, 2, (int) reader->numChannels);

        if (numSamples <= 0)
        {
            error = "File contains no audio: " + file.getFileName();
            return nullptr;
        }

        juce::AudioBuffer<float> loaded (numChannels, numSamples);

        if (! reader->read (&loaded, 0, numSamples, 0, true, numChannels > 1))
        {
            error = "Failed while decoding: " + file.getFileName();
            return nullptr;
        }

        loaded = resample (loaded, reader->sampleRate, engineSampleRate);

        auto source = new AudioSource (file.getFileName(), std::move (loaded), engineSampleRate,
                                       file.getFullPathName());
        sources.push_back (AudioSource::Ptr (source));

        return source;
    }

    AudioSource::Ptr SourceManager::addSource (AudioSource::Ptr source)
    {
        if (source != nullptr)
            sources.push_back (source);

        return source;
    }

    int SourceManager::indexOf (const AudioSource* source) const noexcept
    {
        for (int i = 0; i < (int) sources.size(); ++i)
            if (sources[(size_t) i].get() == source)
                return i;

        return -1;
    }

    void SourceManager::clear()
    {
        sources.clear();
    }

    juce::AudioBuffer<float> SourceManager::resample (const juce::AudioBuffer<float>& input,
                                                      double sourceRate,
                                                      double targetRate)
    {
        const auto numChannels = input.getNumChannels();
        const auto numSamples  = input.getNumSamples();

        if (numSamples <= 0 || numChannels <= 0 || sourceRate <= 0.0 || targetRate <= 0.0
             || std::abs (sourceRate - targetRate) < 0.5)
            return input;

        const auto ratio = targetRate / sourceRate;
        const auto outputLength = juce::jmax (1, (int) std::llround ((double) numSamples * ratio));

        juce::AudioBuffer<float> output (numChannels, outputLength);

        for (int ch = 0; ch < numChannels; ++ch)
        {
            juce::LagrangeInterpolator interpolator;
            interpolator.reset();

            // speedRatio is input samples consumed per output sample, so converting
            // from sourceRate to targetRate consumes sourceRate / targetRate per
            // output sample.
            interpolator.process (sourceRate / targetRate, input.getReadPointer (ch),
                                  output.getWritePointer (ch), outputLength);
        }

        return output;
    }
}
