#include "export/AudioRenderer.h"

#include "manipulation/SliceRenderCache.h"
#include "playback/PhrasePlayer.h"

#include <juce_audio_formats/juce_audio_formats.h>

namespace phraz3
{
    juce::AudioBuffer<float> AudioRenderer::renderBuffer (const AudioSource::Ptr& source,
                                                          const std::vector<Slice>& slices,
                                                          const Pattern& pattern,
                                                          const Options& options,
                                                          float& peakOut)
    {
        peakOut = 0.0f;

        const auto sampleRate = options.sampleRate > 0.0 ? options.sampleRate : 48000.0;
        const auto bpm = juce::jmax (20.0, options.bpm);
        const auto bars = juce::jmax (1, pattern.bars);

        constexpr int blockSize = 512;

        PhrasePlayer player;
        player.prepare (sampleRate, blockSize, 2);
        player.setSliceBank (source, slices);

        if (options.pitchMode == PitchMode::preserveDuration)
        {
            SliceRenderCache cache;
            cache.setSource (source, slices);
            player.setVariants (cache.prepare (pattern, options.transposeSemitones,
                                               options.pitchMode));
        }

        player.setPattern (pattern);
        player.setTempo (bpm);
        player.setPhraseRate (juce::jlimit (0.25, 4.0, options.phraseRate));
        player.setTransposeSemitones (options.transposeSemitones);
        player.setMasterGain (1.0f);
        player.setLooping (false);

        const auto musicalSeconds = 60.0 / bpm * 4.0 * (double) bars
                                     / juce::jlimit (0.25, 4.0, options.phraseRate);
        const auto totalSeconds = musicalSeconds + (options.includeTail ? options.tailSeconds : 0.0);
        const auto totalSamples = juce::jmax (blockSize, (int) std::ceil (totalSeconds * sampleRate));

        juce::AudioBuffer<float> output (2, totalSamples);
        output.clear();

        juce::AudioBuffer<float> block (2, blockSize);
        player.start();

        int position = 0;

        while (position < totalSamples)
        {
            const auto numSamples = juce::jmin (blockSize, totalSamples - position);

            juce::AudioBuffer<float> view (block.getArrayOfWritePointers(), 2, numSamples);
            player.process (view, numSamples);

            for (int ch = 0; ch < 2; ++ch)
                output.copyFrom (ch, position, view, ch, 0, numSamples);

            position += numSamples;
        }

        auto peak = juce::jmax (output.getMagnitude (0, totalSamples),
                                output.getMagnitude (1, totalSamples));

        if (options.normalise && peak > 1.0e-6f)
        {
            const auto gain = juce::Decibels::decibelsToGain (-1.0f) / peak;
            output.applyGain (gain);
            peak = juce::jmin (1.0f, peak * gain);
        }
        else if (peak > 1.0e-6f)
        {
            output.applyGain (juce::jlimit (0.0f, 2.0f, options.masterGain));
            peak = output.getMagnitude (0, totalSamples);
        }

        peakOut = peak;
        return output;
    }

    AudioRenderer::Result AudioRenderer::renderToFile (const AudioSource::Ptr& source,
                                                       const std::vector<Slice>& slices,
                                                       const Pattern& pattern,
                                                       const juce::File& destination,
                                                       const Options& options)
    {
        Result result;

        if (source == nullptr)
        {
            result.error = "No source loaded.";
            return result;
        }

        if (slices.empty())
        {
            result.error = "No slices to render.";
            return result;
        }

        if (pattern.getNumActive() == 0)
        {
            result.error = "Pattern is empty.";
            return result;
        }

        float peak = 0.0f;
        auto buffer = renderBuffer (source, slices, pattern, options, peak);
        result.durationSeconds = (double) buffer.getNumSamples() / options.sampleRate;

        if (buffer.getNumSamples() == 0)
        {
            result.error = "Rendering produced no audio.";
            return result;
        }

        destination.getParentDirectory().createDirectory();

        std::unique_ptr<juce::OutputStream> stream = destination.createOutputStream();

        if (stream == nullptr)
        {
            result.error = "Could not create file: " + destination.getFullPathName();
            return result;
        }

        juce::WavAudioFormat format;
        const auto bitDepth = options.bitDepth == 16 ? 16 : (options.bitDepth == 32 ? 32 : 24);

        const auto writerOptions = juce::AudioFormatWriterOptions {}
                                       .withSampleRate (options.sampleRate)
                                       .withNumChannels (2)
                                       .withBitsPerSample (bitDepth)
                                       .withSampleFormat (bitDepth == 32
                                                            ? juce::AudioFormatWriterOptions::SampleFormat::floatingPoint
                                                            : juce::AudioFormatWriterOptions::SampleFormat::integral);

        auto writer = format.createWriterFor (stream, writerOptions);

        if (writer == nullptr)
        {
            result.error = "Could not create WAV writer.";
            return result;
        }

        writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
        writer->flush();

        result.ok = true;
        result.peak = peak;
        return result;
    }

    juce::String AudioRenderer::buildFileName (const juce::String& prefix, double bpm,
                                               const juce::String& tag, int index, int totalCount)
    {
        auto safePrefix = prefix.trim();
        auto safeTag = tag.trim();

        safePrefix = safePrefix.isEmpty() ? "ACNA_PHRAZ3" : safePrefix;
        safeTag = safeTag.isEmpty() ? "PHRASE" : safeTag;

        safePrefix = safePrefix.retainCharacters ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-");
        safeTag = safeTag.retainCharacters ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-");

        const auto digits = totalCount >= 100 ? 3 : 2;

        auto text = safePrefix + "_"
                     + juce::String (juce::roundToInt (bpm)) + "BPM_"
                     + safeTag + "_"
                     + juce::String (index).paddedLeft ('0', digits);

        return text + ".wav";
    }

    juce::File AudioRenderer::makeUniqueFile (const juce::File& directory, const juce::String& fileName)
    {
        auto candidate = directory.getChildFile (fileName);

        if (! candidate.existsAsFile())
            return candidate;

        const auto base = candidate.getFileNameWithoutExtension();
        const auto extension = candidate.getFileExtension();

        for (int i = 2; i < 10000; ++i)
        {
            auto next = directory.getChildFile (base + "_" + juce::String (i) + extension);

            if (! next.existsAsFile())
                return next;
        }

        return candidate;
    }
}
