#pragma once

#include "core/Types.h"

namespace phraz3
{
    /**
        An immutable block of audio plus its precomputed drawing peaks.

        Sources are reference counted and never mutated after construction, which is
        what makes the whole slice/phrase layer non-destructive: slices only ever
        store sample ranges into one of these.
    */
    class AudioSource : public juce::ReferenceCountedObject
    {
    public:
        using Ptr = juce::ReferenceCountedObjectPtr<AudioSource>;

        struct Peak
        {
            float minValue = 0.0f;
            float maxValue = 0.0f;
        };

        AudioSource (juce::String nameIn,
                     juce::AudioBuffer<float> bufferIn,
                     double sampleRateIn,
                     juce::String filePathIn = {})
            : name (std::move (nameIn)),
              buffer (std::move (bufferIn)),
              sampleRate (sampleRateIn > 0.0 ? sampleRateIn : (double) kEngineSampleRate),
              filePath (std::move (filePathIn))
        {
            rebuildPeaks();
        }

        const juce::AudioBuffer<float>& getBuffer() const noexcept  { return buffer; }
        juce::AudioBuffer<float>& getBufferWriteable() noexcept     { return buffer; }

        const juce::String& getName() const noexcept                { return name; }
        juce::String getNameWithoutExtension() const                { return juce::File (name).getFileNameWithoutExtension(); }
        const juce::String& getFilePath() const noexcept            { return filePath; }

        double getSampleRate() const noexcept                       { return sampleRate; }
        int getNumChannels() const noexcept                         { return buffer.getNumChannels(); }
        int getNumSamples() const noexcept                          { return buffer.getNumSamples(); }
        double getLengthSeconds() const noexcept                    { return (double) buffer.getNumSamples() / sampleRate; }

        bool isEmpty() const noexcept                               { return buffer.getNumSamples() == 0; }

        const std::vector<Peak>& getPeaks() const noexcept          { return peaks; }
        int getSamplesPerPeak() const noexcept                      { return samplesPerPeak; }

        /** 1.0 == full scale peak, useful for normalisation decisions. */
        float getPeakLevel() const noexcept                         { return peakLevel; }

        int sampleToPeak (int sample) const noexcept
        {
            return juce::jlimit (0, (int) peaks.size() - 1, sample / juce::jmax (1, samplesPerPeak));
        }

        void rebuildPeaks (int samplesPerPeakIn = 256)
        {
            samplesPerPeak = juce::jmax (16, samplesPerPeakIn);
            peaks.clear();
            peakLevel = 0.0f;

            const auto numSamples = buffer.getNumSamples();
            const auto numChannels = buffer.getNumChannels();

            if (numSamples <= 0 || numChannels <= 0)
                return;

            peaks.resize ((size_t) ((numSamples + samplesPerPeak - 1) / samplesPerPeak));

            for (size_t bin = 0; bin < peaks.size(); ++bin)
            {
                const auto first = (int) bin * samplesPerPeak;
                const auto last = juce::jmin (numSamples, first + samplesPerPeak);

                float lo = 0.0f, hi = 0.0f;

                for (int ch = 0; ch < numChannels; ++ch)
                {
                    const auto* data = buffer.getReadPointer (ch, first);

                    for (int i = 0; i < last - first; ++i)
                    {
                        const auto v = data[i];
                        lo = juce::jmin (lo, v);
                        hi = juce::jmax (hi, v);
                    }
                }

                peaks[bin] = { lo, hi };
                peakLevel = juce::jmax (peakLevel, hi, -lo);
            }
        }

    private:
        juce::String name, filePath;
        juce::AudioBuffer<float> buffer;
        double sampleRate = (double) kEngineSampleRate;
        std::vector<Peak> peaks;
        int samplesPerPeak = 256;
        float peakLevel = 0.0f;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioSource)
    };
}
