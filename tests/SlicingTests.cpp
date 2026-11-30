#include "TestFramework.h"

#include "audio/AudioSource.h"
#include "audio/DemoMaterial.h"
#include "slicing/SliceManager.h"
#include "slicing/Slicer.h"

using namespace phraz3;

namespace
{
    AudioSource::Ptr makeTestSource (double seconds = 2.0, double sampleRate = 48000.0)
    {
        juce::AudioBuffer<float> buffer (2, (int) (seconds * sampleRate));
        buffer.clear();

        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < buffer.getNumSamples(); ++i)
                buffer.setSample (ch, i, (float) (0.4 * std::sin (2.0 * juce::MathConstants<double>::pi
                                                           * 220.0 * (double) i / sampleRate)));

        return new AudioSource ("test.wav", std::move (buffer), sampleRate);
    }
}

PHRASE_TEST (gridSlicingProducesMusicalDivisions)
{
    const auto source = makeTestSource (4.0);

    SliceSettings settings;
    settings.mode = SliceMode::grid;
    settings.bpm = 120.0;
    settings.stepsPerBeat = 1;
    settings.analysePitch = false;

    const auto slices = Slicer::slice (*source, settings);

    EXPECT_EQ ((int) slices.size(), 8);

    if (slices.size() == 8)
    {
        EXPECT_EQ (slices[0].startSample, 0);
        EXPECT_EQ (slices[1].startSample, 24000);
        EXPECT_EQ (slices[7].endSample, source->getNumSamples());
    }
}

PHRASE_TEST (manualSlicingUsesMarkers)
{
    const auto source = makeTestSource (1.0);

    SliceSettings settings;
    settings.mode = SliceMode::manual;
    settings.manualMarkers = { 12000, 24000, 36000 };
    settings.analysePitch = false;

    const auto slices = Slicer::slice (*source, settings);

    EXPECT_EQ ((int) slices.size(), 4);
    EXPECT_EQ (slices[0].startSample, 0);
    EXPECT_EQ (slices[1].startSample, 12000);
    EXPECT_EQ (slices[3].endSample, source->getNumSamples());
}

PHRASE_TEST (minSliceLengthIsRespected)
{
    const auto source = makeTestSource (1.0);

    SliceSettings settings;
    settings.mode = SliceMode::manual;
    settings.manualMarkers = { 100, 5000, 20000, 47000 };
    settings.minSliceSeconds = 0.1;
    settings.analysePitch = false;

    const auto slices = Slicer::slice (*source, settings);

    EXPECT_EQ ((int) slices.size(), 3);
    EXPECT_EQ (slices[0].startSample, 0);

    for (const auto& slice : slices)
        EXPECT_TRUE (slice.getLengthSamples() >= 4800);
}

PHRASE_TEST (silenceSlicingFindsBursts)
{
    const double sampleRate = 48000.0;
    juce::AudioBuffer<float> buffer (1, (int) (sampleRate * 2.0));
    buffer.clear();

    // Three 200 ms bursts separated by 200 ms of silence.
    for (int burst = 0; burst < 3; ++burst)
    {
        const auto start = (int) (sampleRate * (0.2 + (double) burst * 0.6));

        for (int i = 0; i < (int) (sampleRate * 0.2); ++i)
            buffer.setSample (0, start + i, (float) (0.5 * std::sin (2.0 * juce::MathConstants<double>::pi
                                                              * 300.0 * (double) i / sampleRate)));
    }

    AudioSource source ("bursts.wav", std::move (buffer), sampleRate);

    SliceSettings settings;
    settings.mode = SliceMode::silence;
    settings.minSliceSeconds = 0.05;
    settings.minSilenceDb = -40.0;
    settings.analysePitch = false;

    const auto slices = Slicer::slice (source, settings);
    EXPECT_EQ ((int) slices.size(), 3);
}

PHRASE_TEST (transientSlicingFindsClickBoundaries)
{
    const double sampleRate = 48000.0;
    juce::AudioBuffer<float> buffer (1, (int) (sampleRate * 2.0));
    buffer.clear();

    const std::vector<int> clickPositions { 12000, 36000, 60000, 84000 };

    for (auto position : clickPositions)
        for (int i = 0; i < 32; ++i)
            buffer.addSample (0, position + i, 0.9f * (1.0f - (float) i / 32.0f)
                                                    * (i % 2 == 0 ? 1.0f : -1.0f));

    AudioSource source ("clicks.wav", std::move (buffer), sampleRate);

    SliceSettings settings;
    settings.mode = SliceMode::transient;
    settings.sensitivity = 0.6f;
    settings.analysePitch = false;

    const auto slices = Slicer::slice (source, settings);
    EXPECT_TRUE ((int) slices.size() >= 4);
    EXPECT_TRUE (slices.size() <= 7);
}

PHRASE_TEST (demoMaterialSlicesIntoMusicalHits)
{
    auto source = DemoMaterial::create (48000.0);

    SliceSettings settings;
    settings.mode = SliceMode::transient;
    settings.sensitivity = 0.6f;
    settings.minSliceSeconds = 0.05;
    settings.analysePitch = false;

    const auto slices = Slicer::slice (*source, settings);

    // Twelve bass hits plus one sweep: over-slicing a decaying bass note is the
    // failure mode this test exists to catch.
    EXPECT_TRUE ((int) slices.size() >= 10);
    EXPECT_TRUE ((int) slices.size() <= 22);
}

PHRASE_TEST (sliceManagerOwnsPitchAnalysis){
    auto source = makeTestSource (1.0);

    SliceManager manager;
    manager.setSource (source, 0);

    Slice slice;
    slice.startSample = 0;
    slice.endSample = 24000;

    const auto index = manager.addSlice (slice);
    EXPECT_EQ (index, 0);
    EXPECT_EQ (manager.getNumSlices(), 1);

    const auto analysed = manager.analysePitch (true);
    EXPECT_EQ (analysed, 1);

    const auto* stored = manager.getSlice (0);

    if (stored != nullptr)
    {
        EXPECT_TRUE (stored->pitch.voiced);
        EXPECT_EQ (stored->pitch.midiNote, 57);   // A3 = 220 Hz
    }
}
