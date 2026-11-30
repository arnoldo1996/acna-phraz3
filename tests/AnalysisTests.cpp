#include "TestFramework.h"

#include "analysis/PitchDetector.h"
#include "analysis/SpectralAnalyzer.h"
#include "analysis/TransientDetector.h"
#include "audio/AudioSource.h"

using namespace phraz3;

namespace
{
    juce::AudioBuffer<float> makeTone (double sampleRate, double seconds, float frequency,
                                       float amplitude = 0.6f)
    {
        const auto numSamples = (int) (sampleRate * seconds);
        juce::AudioBuffer<float> buffer (1, numSamples);

        for (int i = 0; i < numSamples; ++i)
            buffer.setSample (0, i, amplitude
                                       * std::sin (2.0 * juce::MathConstants<double>::pi
                                                    * frequency * (double) i / sampleRate));

        return buffer;
    }

    juce::AudioBuffer<float> makeClickTrain (double sampleRate, double seconds,
                                             const std::vector<double>& times)
    {
        const auto numSamples = (int) (sampleRate * seconds);
        juce::AudioBuffer<float> buffer (1, numSamples);
        buffer.clear();

        for (auto time : times)
        {
            const auto index = (int) (time * sampleRate);

            for (int i = 0; i < 24 && index + i < numSamples; ++i)
            {
                const auto envelope = 1.0f - (float) i / 24.0f;
                buffer.addSample (0, index + i, 0.9f * envelope * (i % 2 == 0 ? 1.0f : -1.0f));
            }
        }

        return buffer;
    }
}

PHRASE_TEST (pitchDetectorFindsA2)
{
    const auto tone = makeTone (48000.0, 0.5, 110.0f);
    const auto estimate = PitchDetector::estimateBuffer (tone, 0, tone.getNumSamples(), 48000.0);

    EXPECT_TRUE (estimate.voiced);
    EXPECT_EQ (estimate.midiNote, 45);
    EXPECT_NEAR (estimate.frequencyHz, 110.0, 2.0);
    EXPECT_TRUE (estimate.confidence > 0.6f);
    EXPECT_TRUE (estimate.type == PitchClass::tonal);
}

PHRASE_TEST (pitchDetectorFlagsSilence)
{
    juce::AudioBuffer<float> silence (1, 4800);
    silence.clear();

    const auto estimate = PitchDetector::estimateBuffer (silence, 0, silence.getNumSamples(), 48000.0);
    EXPECT_FALSE (estimate.voiced);
}

PHRASE_TEST (pitchDetectorHandlesHarmonicBass)
{
    juce::AudioBuffer<float> bass (1, 24000);
    bass.clear();

    const double frequency = 55.0;

    for (int i = 0; i < bass.getNumSamples(); ++i)
    {
        const auto phase = 2.0 * juce::MathConstants<double>::pi * frequency * (double) i / 48000.0;
        const auto value = 0.5 * std::sin (phase)
                            + 0.28 * std::sin (phase * 2.0)
                            + 0.16 * std::sin (phase * 3.0);
        bass.setSample (0, i, (float) value);
    }

    const auto estimate = PitchDetector::estimateBuffer (bass, 0, bass.getNumSamples(), 48000.0);

    EXPECT_TRUE (estimate.confidence > 0.4f);
    EXPECT_EQ (estimate.midiNote, 33);
    EXPECT_NEAR (estimate.frequencyHz, 55.0, 2.0);
}

PHRASE_TEST (transientDetectorFindsClicks)
{
    const std::vector<double> times { 0.25, 0.75, 1.25, 1.75 };
    const auto audio = makeClickTrain (48000.0, 2.0, times);

    TransientDetector::Settings settings;
    settings.sensitivity = 0.6f;

    const auto onsets = TransientDetector::detect (audio, 48000.0, settings);
    EXPECT_EQ ((int) onsets.size(), 4);

    if (onsets.size() == 4)
    {
        for (size_t i = 0; i < onsets.size(); ++i)
            EXPECT_NEAR (onsets[i].sample, times[i] * 48000.0, 480.0);
    }
}

PHRASE_TEST (transientDetectorIgnoresSteadyTone)
{
    const auto tone = makeTone (48000.0, 2.0, 220.0f);
    const auto onsets = TransientDetector::detect (tone, 48000.0, {});

    EXPECT_TRUE (onsets.size() <= 1);
}

PHRASE_TEST (spectralCentroidTracksTone)
{
    const auto tone = makeTone (48000.0, 0.5, 1000.0f);
    const auto summary = SpectralAnalyzer::summarise (tone, 0, tone.getNumSamples(), 48000.0);

    EXPECT_NEAR (summary.centroidHz, 1000.0, 150.0);
    EXPECT_TRUE (summary.flatness < 0.2f);
    EXPECT_TRUE (summary.midEnergy > 0.5f);
}

PHRASE_TEST (spectralOnsetsFindClicks)
{
    const std::vector<double> times { 0.2, 0.6, 1.0, 1.4 };
    const auto audio = makeClickTrain (48000.0, 1.6, times);
    const auto onsets = SpectralAnalyzer::detectOnsets (audio, 48000.0, 0.5f);

    EXPECT_EQ ((int) onsets.size(), 4);
}
