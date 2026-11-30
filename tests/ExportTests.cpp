#include "TestFramework.h"

#include "audio/AudioSource.h"
#include "export/AudioRenderer.h"
#include "generation/PhraseGenerator.h"
#include "project/ProjectState.h"

#include <juce_audio_formats/juce_audio_formats.h>

using namespace phraz3;

namespace
{
    AudioSource::Ptr makeRenderSource (double seconds = 2.0, double sampleRate = 48000.0)
    {
        juce::AudioBuffer<float> buffer (2, (int) (seconds * sampleRate));

        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                const auto time = (double) i / sampleRate;
                const auto envelope = std::exp (-time * 3.0);
                buffer.setSample (ch, i, (float) (0.6 * envelope
                                                  * std::sin (2.0 * juce::MathConstants<double>::pi
                                                               * 110.0 * time)));
            }

        return new AudioSource ("render.wav", std::move (buffer), sampleRate);
    }

    std::vector<Slice> makeSlices (int count, int sliceLength)
    {
        std::vector<Slice> slices;

        for (int i = 0; i < count; ++i)
        {
            Slice slice;
            slice.id = i;
            slice.startSample = i * sliceLength;
            slice.endSample = slice.startSample + sliceLength;
            slice.gain = 1.0f;
            slices.push_back (slice);
        }

        return slices;
    }

    Pattern makePattern (int numSlices, int stepsPerBar = 16)
    {
        Pattern pattern;
        pattern.bars = 1;
        pattern.stepsPerBar = stepsPerBar;
        pattern.seed = 101;
        pattern.rebuild();

        for (int i = 0; i < juce::jmin (numSlices, stepsPerBar / 4); ++i)
        {
            auto& step = pattern.steps[(size_t) (i * 4)];
            step.sliceIndex = i % numSlices;
            step.velocity = 0.9f;
            step.probability = 1.0f;
        }

        return pattern;
    }
}

PHRASE_TEST (rendererProducesAudio)
{
    const auto source = makeRenderSource();
    const auto slices = makeSlices (8, 12000);
    const auto pattern = makePattern (8);

    AudioRenderer::Options options;
    options.sampleRate = 48000.0;
    options.bpm = 120.0;
    options.tailSeconds = 0.1;

    float peak = 0.0f;
    const auto buffer = AudioRenderer::renderBuffer (source, slices, pattern, options, peak);

    const auto expected = (int) std::ceil ((60.0 / 120.0 * 4.0 + 0.1) * 48000.0);

    EXPECT_EQ (buffer.getNumChannels(), 2);
    EXPECT_NEAR (buffer.getNumSamples(), expected, 600.0);
    EXPECT_TRUE (peak > 0.02f);
}

PHRASE_TEST (rendererWritesValidWavFile)
{
    const auto source = makeRenderSource (1.0);
    const auto slices = makeSlices (4, 12000);
    const auto pattern = makePattern (4);

    auto file = juce::File::createTempFile (".wav");
    file.deleteFile();

    AudioRenderer::Options options;
    options.sampleRate = 48000.0;
    options.bpm = 120.0;
    options.bitDepth = 24;
    options.tailSeconds = 0.1;

    const auto result = AudioRenderer::renderToFile (source, slices, pattern, file, options);

    EXPECT_TRUE (result.ok);
    EXPECT_TRUE (file.existsAsFile());
    EXPECT_TRUE (file.getSize() > 1000);

    juce::WavAudioFormat format;
    std::unique_ptr<juce::AudioFormatReader> reader (format.createReaderFor (file.createInputStream().release(), true));

    if (reader != nullptr)
    {
        EXPECT_EQ (reader->numChannels, 2u);
        EXPECT_NEAR (reader->sampleRate, 48000.0, 1.0);
        EXPECT_EQ (reader->bitsPerSample, 24u);
    }

    file.deleteFile();
}

PHRASE_TEST (rendererRejectsEmptyPattern)
{
    const auto source = makeRenderSource (1.0);
    const auto slices = makeSlices (2, 12000);

    Pattern pattern;
    pattern.bars = 1;
    pattern.stepsPerBar = 16;
    pattern.rebuild();

    auto file = juce::File::createTempFile (".wav");

    AudioRenderer::Options options;
    const auto result = AudioRenderer::renderToFile (source, slices, pattern, file, options);

    EXPECT_FALSE (result.ok);
    EXPECT_TRUE (result.error.isNotEmpty());
}

PHRASE_TEST (fileNameConvention)
{
    const auto name = AudioRenderer::buildFileName ("ACNA_PHRAZ3", 140.0, "FM", 1, 50);
    EXPECT_EQ (name, "ACNA_PHRAZ3_140BPM_FM_01.wav");

    const auto threeDigits = AudioRenderer::buildFileName ("ACNA_PHRAZ3", 174.0, "DnB", 12, 250);
    EXPECT_EQ (threeDigits, "ACNA_PHRAZ3_174BPM_DnB_012.wav");
}

PHRASE_TEST (projectRoundTripsThroughJson)
{
    ProjectState original;
    original.name = "Round Trip";
    original.tempo = 174.0;
    original.key = "F MINOR";
    original.timeSignature = { 4, 4 };
    original.masterGain = 0.75f;
    original.transposeSemitones = -2;
    original.sourcePath = "C:\\audio\\session.wav";

    original.slices = makeSlices (4, 12000);
    original.slices[1].pitch.midiNote = 33;
    original.slices[1].pitch.confidence = 0.82f;
    original.slices[1].tag = "F1";

    original.pattern = makePattern (4);
    original.pattern.seed = 99887766;
    original.pattern.params.density = 0.63f;
    original.pattern.params.seed = 99887766;

    auto file = juce::File::createTempFile (".phraz3");
    juce::String error;

    EXPECT_TRUE (original.save (file, error));

    ProjectState loaded;
    EXPECT_TRUE (loaded.load (file, error));

    EXPECT_EQ (loaded.name, original.name);
    EXPECT_NEAR (loaded.tempo, 174.0, 1.0e-9);
    EXPECT_EQ (loaded.transposeSemitones, -2);
    EXPECT_EQ ((int) loaded.slices.size(), 4);
    EXPECT_EQ (loaded.slices[1].pitch.midiNote, 33);
    EXPECT_EQ (loaded.slices[1].tag, "F1");
    EXPECT_EQ (loaded.pattern.getNumSteps(), original.pattern.getNumSteps());
    EXPECT_EQ (loaded.pattern.seed, original.pattern.seed);
    EXPECT_NEAR (loaded.pattern.params.density, 0.63f, 1.0e-6);

    for (int i = 0; i < loaded.pattern.getNumSteps(); ++i)
        EXPECT_EQ (loaded.pattern.steps[(size_t) i].sliceIndex,
                   original.pattern.steps[(size_t) i].sliceIndex);

    EXPECT_TRUE (loaded.pattern.steps[0].isActive());

    file.deleteFile();
}

PHRASE_TEST (projectRejectsForeignJson)
{
    juce::var notOurs = juce::JSON::parse ("{\"format\":\"something-else\"}");
    ProjectState state;
    juce::String error;

    EXPECT_FALSE (state.fromVar (notOurs, error));
    EXPECT_TRUE (error.isNotEmpty());
}

PHRASE_TEST (batchRenderingMultipleVariations)
{
    const auto source = makeRenderSource (1.0);
    const auto slices = makeSlices (8, 6000);
    const auto directory = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getChildFile ("phraz3_batch_test");
    directory.createDirectory();

    AudioRenderer::Options options;
    options.sampleRate = 48000.0;
    options.bpm = 140.0;
    options.bitDepth = 16;
    options.normalise = true;
    options.tailSeconds = 0.05;

    int successes = 0;

    for (int i = 0; i < 8; ++i)
    {
        auto params = makePattern (8).params;
        params.seed = 1000 + (uint64_t) i;
        params.bars = 1;
        params.stepsPerBar = 16;

        const auto pattern = PhraseGenerator::generate (params, 8);
        const auto file = directory.getChildFile (
            AudioRenderer::buildFileName ("TEST", 140.0, "VAR", i + 1, 8));

        if (AudioRenderer::renderToFile (source, slices, pattern, file, options).ok
             && file.existsAsFile())
            ++successes;
    }

    EXPECT_EQ (successes, 8);
    directory.deleteRecursively();
}
