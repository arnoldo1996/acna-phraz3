#include "TestFramework.h"

#include "analysis/PitchDetector.h"
#include "audio/AudioSource.h"
#include "export/AudioRenderer.h"
#include "manipulation/SliceRenderCache.h"
#include "manipulation/TimeStretcher.h"
#include "manipulation/VariantRenderCache.h"
#include "playback/PhrasePlayer.h"
#include "project/ProjectState.h"

using namespace phraz3;

namespace
{
    juce::AudioBuffer<float> makeTone (double sampleRate, double seconds, float frequency,
                                       float amplitude = 0.6f, int channels = 1)
    {
        const auto numSamples = (int) (sampleRate * seconds);
        juce::AudioBuffer<float> buffer (channels, numSamples);

        for (int ch = 0; ch < channels; ++ch)
            for (int i = 0; i < numSamples; ++i)
                buffer.setSample (ch, i, (float) (amplitude
                                           * std::sin (2.0 * juce::MathConstants<double>::pi
                                                        * frequency * (double) i / sampleRate)));

        return buffer;
    }

    float dominantFrequency (const juce::AudioBuffer<float>& buffer, double sampleRate)
    {
        const auto estimate = PitchDetector::estimateBuffer (buffer, 0, buffer.getNumSamples(),
                                                             sampleRate);
        return estimate.frequencyHz;
    }

    AudioSource::Ptr makeSource (const juce::AudioBuffer<float>& buffer, double sampleRate,
                                 const juce::String& name = "test")
    {
        return new AudioSource (name, juce::AudioBuffer<float> (buffer), sampleRate);
    }
}

PHRASE_TEST (timeStretchLengthensWithoutChangingPitch)
{
    const auto input = makeTone (48000.0, 0.4, 440.0f);
    const auto stretched = TimeStretcher::stretch (input, 2.0, 48000.0);

    EXPECT_NEAR ((double) stretched.getNumSamples() / 48000.0, 0.8, 0.02);
    EXPECT_NEAR (dominantFrequency (stretched, 48000.0), 440.0, 8.0);
}

PHRASE_TEST (timeStretchShortensWithoutChangingPitch)
{
    const auto input = makeTone (48000.0, 0.4, 330.0f);
    const auto stretched = TimeStretcher::stretch (input, 0.5, 48000.0);

    EXPECT_NEAR ((double) stretched.getNumSamples() / 48000.0, 0.2, 0.02);
    EXPECT_NEAR (dominantFrequency (stretched, 48000.0), 330.0, 8.0);
}

PHRASE_TEST (timeStretchIsTransparentAtUnity)
{
    const auto input = makeTone (48000.0, 0.3, 220.0f);
    const auto same = TimeStretcher::stretch (input, 1.0, 48000.0);

    EXPECT_EQ (same.getNumSamples(), input.getNumSamples());
    EXPECT_NEAR (same.getSample (0, 100), input.getSample (0, 100), 1.0e-6);
}

PHRASE_TEST (pitchShiftUpOctaveKeepsDuration)
{
    const auto input = makeTone (48000.0, 0.5, 220.0f);
    auto source = makeSource (input, 48000.0);

    Slice slice;
    slice.startSample = 0;
    slice.endSample = input.getNumSamples();

    auto shifted = SliceRenderCache::renderSlice (*source, slice, 12, 48000.0);
    EXPECT_TRUE (shifted != nullptr);

    if (shifted != nullptr)
    {
        EXPECT_NEAR (shifted->getLengthSeconds(), 0.5, 0.02);
        EXPECT_NEAR (dominantFrequency (shifted->getBuffer(), 48000.0), 440.0, 12.0);
    }
}

PHRASE_TEST (pitchShiftDownOctaveKeepsDuration)
{
    const auto input = makeTone (48000.0, 0.5, 440.0f);
    auto source = makeSource (input, 48000.0);

    Slice slice;
    slice.startSample = 0;
    slice.endSample = input.getNumSamples();

    auto shifted = SliceRenderCache::renderSlice (*source, slice, -12, 48000.0);
    EXPECT_TRUE (shifted != nullptr);

    if (shifted != nullptr)
    {
        EXPECT_NEAR (shifted->getLengthSeconds(), 0.5, 0.02);
        EXPECT_NEAR (dominantFrequency (shifted->getBuffer(), 48000.0), 220.0, 8.0);
    }
}

PHRASE_TEST (sliceStretchChangesDurationNotPitch)
{
    const auto input = makeTone (48000.0, 0.4, 220.0f);
    auto source = makeSource (input, 48000.0);

    Slice slice;
    slice.startSample = 0;
    slice.endSample = input.getNumSamples();
    slice.stretch = 1.5f;

    auto stretched = SliceRenderCache::renderSlice (*source, slice, 0, 48000.0);
    EXPECT_TRUE (stretched != nullptr);

    if (stretched != nullptr)
    {
        EXPECT_NEAR (stretched->getLengthSeconds(), 0.6, 0.02);
        EXPECT_NEAR (dominantFrequency (stretched->getBuffer(), 48000.0), 220.0, 8.0);
    }
}

PHRASE_TEST (renderCacheRendersOnlyUsedVariants)
{
    const auto input = makeTone (48000.0, 2.0, 220.0f, 0.5f, 2);
    auto source = makeSource (input, 48000.0);

    std::vector<Slice> slices;

    for (int i = 0; i < 4; ++i)
    {
        Slice slice;
        slice.id = i;
        slice.startSample = i * 12000;
        slice.endSample = slice.startSample + 12000;
        slices.push_back (slice);
    }

    Pattern pattern;
    pattern.bars = 1;
    pattern.stepsPerBar = 8;
    pattern.rebuild();
    pattern.steps[0].sliceIndex = 0;   // identity, needs no render
    pattern.steps[2].sliceIndex = 1;
    pattern.steps[2].semitones = 12;
    pattern.steps[4].sliceIndex = 3;
    pattern.steps[4].semitones = 12;

    SliceRenderCache cache;
    cache.setSource (source, slices);

    const auto variants = cache.prepare (pattern, 0, PitchMode::preserveDuration);
    EXPECT_EQ ((int) variants.size(), 2);
    EXPECT_EQ (cache.getNumCached(), 2);

    // Re-preparing the same pattern reuses the cache.
    const auto again = cache.prepare (pattern, 0, PitchMode::preserveDuration);
    EXPECT_EQ ((int) again.size(), 2);
    EXPECT_EQ (cache.getNumCached(), 2);

    // Varispeed mode needs no renders at all.
    const auto none = cache.prepare (pattern, 0, PitchMode::varispeed);
    EXPECT_EQ ((int) none.size(), 0);
}

PHRASE_TEST (playerUsesRenderedVariantWhenAvailable)
{
    // The raw slice is silent; only the rendered variant has signal. If the player
    // resolves the variant, the output is loud, otherwise it is silent.
    juce::AudioBuffer<float> silent (1, 4800);
    silent.clear();
    auto raw = new AudioSource ("raw", std::move (silent), 48000.0);

    juce::AudioBuffer<float> variantBuffer (1, 4800);
    for (int i = 0; i < variantBuffer.getNumSamples(); ++i)
        variantBuffer.setSample (0, i, 0.5f);

    auto variantAudio = new AudioSource ("variant", std::move (variantBuffer), 48000.0);

    Slice slice;
    slice.startSample = 0;
    slice.endSample = 4800;

    Pattern pattern;
    pattern.bars = 1;
    pattern.stepsPerBar = 8;
    pattern.rebuild();
    pattern.steps[0].sliceIndex = 0;
    pattern.steps[0].semitones = 12;
    pattern.steps[0].probability = 1.0f;

    PhrasePlayer player;
    player.prepare (48000.0, 512, 2);
    player.setSliceBank (raw, { slice });
    player.setVariants ({ RenderedVariant { 0, 12, variantAudio } });
    player.setPattern (pattern);
    player.setTempo (120.0);
    player.setMasterGain (1.0f);
    player.start();

    juce::AudioBuffer<float> block (2, 512);
    float peak = 0.0f;

    for (int i = 0; i < 20; ++i)
    {
        player.process (block, 512);
        peak = juce::jmax (peak, block.getMagnitude (0, 512));
    }

    EXPECT_TRUE (peak > 0.2f);
}

PHRASE_TEST (preserveModeRendersAPhrase){
    const auto input = makeTone (48000.0, 2.0, 220.0f, 0.5f, 2);
    auto source = makeSource (input, 48000.0);

    std::vector<Slice> slices;

    for (int i = 0; i < 4; ++i)
    {
        Slice slice;
        slice.id = i;
        slice.startSample = i * 12000;
        slice.endSample = slice.startSample + 12000;
        slices.push_back (slice);
    }

    Pattern pattern;
    pattern.bars = 1;
    pattern.stepsPerBar = 16;
    pattern.rebuild();

    for (int i = 0; i < 4; ++i)
    {
        auto& step = pattern.steps[(size_t) (i * 4)];
        step.sliceIndex = i;
        step.semitones = i % 2 == 0 ? 12 : -12;
        step.probability = 1.0f;
    }

    AudioRenderer::Options options;
    options.sampleRate = 48000.0;
    options.bpm = 120.0;
    options.tailSeconds = 0.1;
    options.pitchMode = PitchMode::preserveDuration;
    options.normalise = true;

    float peak = 0.0f;
    const auto buffer = AudioRenderer::renderBuffer (source, slices, pattern, options, peak);

    const auto expected = (int) std::ceil ((60.0 / 120.0 * 4.0 + 0.1) * 48000.0);

    EXPECT_NEAR (buffer.getNumSamples(), expected, 600.0);
    EXPECT_TRUE (peak > 0.05f);
}

PHRASE_TEST (projectStoresPitchModeAndSliceStretch){
    ProjectState original;
    original.pitchMode = PitchMode::preserveDuration;
    original.tempo = 140.0;

    Slice slice;
    slice.startSample = 0;
    slice.endSample = 4800;
    slice.stretch = 1.75f;
    slice.gain = 0.8f;
    slice.pan = -0.4f;
    original.slices.push_back (slice);

    auto file = juce::File::createTempFile (".phraz3");
    juce::String error;

    EXPECT_TRUE (original.save (file, error));

    ProjectState loaded;
    EXPECT_TRUE (loaded.load (file, error));
    EXPECT_TRUE (loaded.pitchMode == PitchMode::preserveDuration);
    EXPECT_EQ ((int) loaded.slices.size(), 1);

    if (! loaded.slices.empty())
    {
        EXPECT_NEAR (loaded.slices[0].stretch, 1.75, 1.0e-6);
        EXPECT_NEAR (loaded.slices[0].gain, 0.8, 1.0e-6);
        EXPECT_NEAR (loaded.slices[0].pan, -0.4, 1.0e-6);
    }

    file.deleteFile();
}
