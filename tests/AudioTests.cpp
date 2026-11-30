#include "TestFramework.h"

#include "analysis/PitchDetector.h"
#include "audio/Recorder.h"
#include "audio/SourceManager.h"
#include "audio/Transport.h"

using namespace phraz3;

namespace
{
    juce::AudioBuffer<float> makeSine (double sampleRate, double seconds, float frequency,
                                       float amplitude = 0.5f, int channels = 2)
    {
        const auto numSamples = (int) (sampleRate * seconds);
        juce::AudioBuffer<float> buffer (channels, numSamples);

        for (int ch = 0; ch < channels; ++ch)
            for (int i = 0; i < numSamples; ++i)
                buffer.setSample (ch, i, amplitude
                                           * std::sin (2.0 * juce::MathConstants<double>::pi
                                                        * frequency * (double) i / sampleRate));

        return buffer;
    }
}

PHRASE_TEST (recorderCapturesInput)
{
    Recorder recorder;
    recorder.prepare (48000.0, 2, 2.0);

    EXPECT_FALSE (recorder.isRecording());

    recorder.start();
    EXPECT_TRUE (recorder.isRecording());

    const auto block = makeSine (48000.0, 0.1, 220.0f, 0.5f);
    recorder.processBlock (block);

    EXPECT_NEAR (recorder.getRecordedSeconds(), 0.1, 0.001);
    EXPECT_TRUE (recorder.getLevel() > 0.4f);

    auto source = recorder.takeRecording ("take");
    EXPECT_TRUE (source != nullptr);

    if (source != nullptr)
    {
        EXPECT_EQ (source->getNumSamples(), (int) (48000 * 0.1));
        EXPECT_EQ (source->getNumChannels(), 2);
        EXPECT_NEAR (source->getPeakLevel(), 0.5, 0.01);
    }
}

PHRASE_TEST (recorderIgnoresBlocksWhenStopped)
{
    Recorder recorder;
    recorder.prepare (48000.0, 2, 1.0);

    const auto block = makeSine (48000.0, 0.05, 440.0f);
    recorder.processBlock (block);

    EXPECT_NEAR (recorder.getRecordedSeconds(), 0.0, 0.0001);
    EXPECT_TRUE (recorder.takeRecording ("empty") == nullptr);
}

PHRASE_TEST (sourceManagerResamplesToEngineRate)
{
    SourceManager manager;
    manager.setEngineSampleRate (48000.0);

    juce::AudioBuffer<float> input (2, 44100);
    input.clear();

    const auto output = SourceManager::resample (input, 44100.0, 48000.0);
    EXPECT_EQ (output.getNumSamples(), 48000);

    const auto same = SourceManager::resample (input, 48000.0, 48000.0);
    EXPECT_EQ (same.getNumSamples(), 44100);
}

PHRASE_TEST (resamplingKeepsPitchAndDuration)
{
    // 1 second of 440 Hz at 44.1 kHz must still be 1 second of 440 Hz at 48 kHz.
    const auto sampleRate = 44100.0;
    const auto numSamples = (int) sampleRate;

    juce::AudioBuffer<float> input (1, numSamples);

    for (int i = 0; i < numSamples; ++i)
        input.setSample (0, i, 0.6f * std::sin (2.0 * juce::MathConstants<double>::pi
                                                 * 440.0 * (double) i / sampleRate));

    const auto output = SourceManager::resample (input, sampleRate, 48000.0);

    EXPECT_EQ (output.getNumSamples(), 48000);
    EXPECT_NEAR (PitchDetector::estimateBuffer (output, 0, output.getNumSamples(), 48000.0).frequencyHz,
                 440.0, 4.0);
}

PHRASE_TEST (transportAdvancesInMusicalTime)
{
    Transport transport;
    transport.prepare (48000.0);
    transport.setTempo (120.0);

    EXPECT_FALSE (transport.isPlaying());
    transport.advance (48000);
    EXPECT_EQ (transport.getPositionSamples(), (juce::int64) 0);

    transport.setPlaying (true);
    transport.advance (24000);

    EXPECT_NEAR (transport.getPositionSeconds(), 0.5, 1.0e-9);
    EXPECT_NEAR (transport.getPpqPosition(), 1.0, 1.0e-9);
    EXPECT_NEAR (transport.getSamplesPerStep (16), 6000.0, 1.0e-9);

    transport.reset();
    EXPECT_EQ (transport.getPositionSamples(), (juce::int64) 0);
}
