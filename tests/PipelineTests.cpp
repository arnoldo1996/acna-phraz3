#include "TestFramework.h"

#include "audio/SourceManager.h"
#include "export/AudioRenderer.h"
#include "generation/PhraseGenerator.h"
#include "playback/PhrasePlayer.h"
#include "slicing/Slicer.h"

#include <juce_audio_formats/juce_audio_formats.h>

using namespace phraz3;

/**
    End-to-end coverage of the V1 promise:
    import -> analyse -> slice -> generate -> audition -> export.
*/
namespace
{
    juce::File writeTestSource (double sampleRate, int bursts, double burstSeconds,
                                double gapSeconds)
    {
        const auto totalSeconds = (burstSeconds + gapSeconds) * (double) bursts + gapSeconds;
        const auto numSamples = (int) (totalSeconds * sampleRate);

        juce::AudioBuffer<float> buffer (2, numSamples);
        buffer.clear();

        for (int burst = 0; burst < bursts; ++burst)
        {
            const auto start = (int) ((gapSeconds + (burstSeconds + gapSeconds) * (double) burst) * sampleRate);
            const auto length = (int) (burstSeconds * sampleRate);
            const auto frequency = 55.0 + 27.5 * (double) burst;

            for (int i = 0; i < length && start + i < numSamples; ++i)
            {
                const auto time = (double) i / sampleRate;
                const auto envelope = std::exp (-time * 4.0);
                const auto value = (float) (0.7 * envelope
                                            * (std::sin (2.0 * juce::MathConstants<double>::pi * frequency * time)
                                               + 0.3 * std::sin (4.0 * juce::MathConstants<double>::pi * frequency * time)));

                buffer.setSample (0, start + i, value);
                buffer.setSample (1, start + i, value * 0.9f);
            }
        }

        auto file = juce::File::createTempFile (".wav");
        file.deleteFile();

        juce::WavAudioFormat format;
        std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();

        const auto writerOptions = juce::AudioFormatWriterOptions {}
                                       .withSampleRate (sampleRate)
                                       .withNumChannels (2)
                                       .withBitsPerSample (24)
                                       .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::integral);

        auto writer = format.createWriterFor (stream, writerOptions);

        if (writer != nullptr)
        {
            writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
            writer->flush();
        }

        return file;
    }
}

PHRASE_TEST (pipelineImportSliceGenerateExport)
{
    const auto file = writeTestSource (48000.0, 8, 0.22, 0.18);
    EXPECT_TRUE (file.existsAsFile());

    // ---- import ----
    SourceManager sources;
    juce::String error;
    auto source = sources.loadFile (file, error);

    EXPECT_TRUE (source != nullptr);

    if (source == nullptr)
    {
        file.deleteFile();
        return;
    }

    EXPECT_EQ (source->getNumChannels(), 2);
    EXPECT_NEAR (source->getLengthSeconds(), (0.22 + 0.18) * 8 + 0.18, 0.05);

    // ---- analysis + slicing ----
    SliceSettings settings;
    settings.mode = SliceMode::transient;
    settings.bpm = 140.0;
    settings.sensitivity = 0.65f;
    settings.minSliceSeconds = 0.04;

    const auto slices = Slicer::slice (*source, settings);
    EXPECT_TRUE ((int) slices.size() >= 6);

    int tonalSlices = 0;

    for (const auto& slice : slices)
        if (slice.pitch.voiced)
            ++tonalSlices;

    EXPECT_TRUE (tonalSlices >= 4);

    // ---- generation ----
    GenerationParams params;
    params.seed = 2024;
    params.bars = 2;
    params.stepsPerBar = 16;
    params.density = 0.8f;
    params.mutation = 0.05f;

    const auto pattern = PhraseGenerator::generate (params, (int) slices.size());
    EXPECT_TRUE (pattern.getNumActive() >= 6);
    EXPECT_EQ (pattern.getNumSteps(), 32);

    // ---- live-style playback produces audio ----
    PhrasePlayer player;
    player.prepare (48000.0, 512, 2);
    player.setSliceBank (source, slices);
    player.setPattern (pattern);
    player.setTempo (140.0);
    player.setMasterGain (0.8f);
    player.start();

    juce::AudioBuffer<float> block (2, 512);
    float loudest = 0.0f;
    bool everActive = false;

    for (int i = 0; i < 120; ++i)
    {
        player.process (block, 512);
        loudest = juce::jmax (loudest, block.getMagnitude (0, 512));
        everActive = everActive || player.getActiveVoiceCount() > 0;
    }

    EXPECT_TRUE (everActive);
    EXPECT_TRUE (loudest > 0.01f);

    // ---- export ----
    auto output = juce::File::createTempFile (".wav");
    output.deleteFile();

    AudioRenderer::Options options;
    options.sampleRate = 48000.0;
    options.bpm = 140.0;
    options.bitDepth = 24;
    options.normalise = true;
    options.tailSeconds = 0.2;

    const auto result = AudioRenderer::renderToFile (source, slices, pattern, output, options);
    EXPECT_TRUE (result.ok);
    EXPECT_TRUE (output.existsAsFile());
    EXPECT_TRUE (result.peak > 0.1f);

    // ---- the exported phrase can be re-imported ----
    auto reimported = sources.loadFile (output, error);
    EXPECT_TRUE (reimported != nullptr);

    if (reimported != nullptr)
        EXPECT_NEAR (reimported->getLengthSeconds(),
                     60.0 / 140.0 * 4.0 * 2.0 + 0.2, 0.15);

    output.deleteFile();
    file.deleteFile();
}

PHRASE_TEST (playerStopsAtEndWhenNotLooping)
{
    juce::AudioBuffer<float> buffer (2, 48000);
    buffer.clear();

    for (int i = 0; i < buffer.getNumSamples(); ++i)
        buffer.setSample (0, i, (float) (0.5 * std::sin (2.0 * juce::MathConstants<double>::pi
                                                          * 220.0 * (double) i / 48000.0)));

    auto source = AudioSource::Ptr (new AudioSource ("tone", std::move (buffer), 48000.0));

    Slice slice;
    slice.startSample = 0;
    slice.endSample = 24000;

    Pattern pattern;
    pattern.bars = 1;
    pattern.stepsPerBar = 8;
    pattern.rebuild();
    pattern.steps[0].sliceIndex = 0;
    pattern.steps[0].probability = 1.0f;

    PhrasePlayer player;
    player.prepare (48000.0, 256, 2);
    player.setSliceBank (source, { slice });
    player.setPattern (pattern);
    player.setTempo (120.0);
    player.setLooping (false);
    player.start();

    juce::AudioBuffer<float> block (2, 256);

    // One bar at 120 BPM is 2 seconds; run well past it.
    for (int i = 0; i < 500; ++i)
        player.process (block, 256);

    EXPECT_FALSE (player.isPlaying());
}
