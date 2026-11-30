#include "TestFramework.h"

#include "analysis/PitchDetector.h"
#include "analysis/TempoKeyDetector.h"
#include "audio/AudioSource.h"
#include "audio/LayerStack.h"
#include "export/MidiExporter.h"
#include "generation/PhraseGenerator.h"
#include "manipulation/SliceRenderCache.h"
#include "manipulation/VariantRenderCache.h"
#include "playback/MidiControl.h"
#include "playback/PhrasePlayer.h"
#include "project/PresetManager.h"
#include "project/ProjectState.h"
#include "slicing/SliceManager.h"
#include "slicing/Slicer.h"

#include <juce_audio_basics/juce_audio_basics.h>

using namespace phraz3;

namespace
{
    juce::AudioBuffer<float> makeTone (double sampleRate, double seconds, float frequency,
                                       float amplitude = 0.6f)
    {
        const auto numSamples = (int) (sampleRate * seconds);
        juce::AudioBuffer<float> buffer (1, numSamples);

        for (int i = 0; i < numSamples; ++i)
            buffer.setSample (0, i, (float) (amplitude
                                       * std::sin (2.0 * juce::MathConstants<double>::pi
                                                    * frequency * (double) i / sampleRate)));

        return buffer;
    }

    juce::AudioBuffer<float> makeClickTrack (double sampleRate, double seconds, double bpm)
    {
        const auto numSamples = (int) (sampleRate * seconds);
        const auto interval = juce::jmax (1, (int) std::lround (sampleRate * 60.0 / bpm));
        const auto clickLength = juce::jmax (1, (int) (sampleRate * 0.025));

        juce::AudioBuffer<float> buffer (1, numSamples);
        buffer.clear();

        for (int start = 0; start + clickLength < numSamples; start += interval)
        {
            for (int i = 0; i < clickLength; ++i)
            {
                const auto envelope = std::exp (-(double) i / (sampleRate * 0.004));
                const auto value = 0.8 * envelope
                                       * std::sin (2.0 * juce::MathConstants<double>::pi
                                                    * 1200.0 * (double) i / sampleRate);

                buffer.setSample (0, start + i, (float) value);
            }
        }

        return buffer;
    }

    juce::AudioBuffer<float> makeTriad (double sampleRate, double seconds,
                                        int rootMidiNote, bool minor)
    {
        static const int majorIntervals[] { 0, 4, 7 };
        static const int minorIntervals[] { 0, 3, 7 };
        const auto* intervals = minor ? minorIntervals : majorIntervals;

        const auto numSamples = (int) (sampleRate * seconds);
        const auto fadeSamples = juce::jmax (1, (int) (sampleRate * 0.02));

        juce::AudioBuffer<float> buffer (1, numSamples);
        buffer.clear();

        for (int i = 0; i < numSamples; ++i)
        {
            const auto time = (double) i / sampleRate;
            auto value = 0.0;

            for (int interval = 0; interval < 3; ++interval)
            {
                const auto frequency = 440.0 * std::pow (2.0, (double) (rootMidiNote + intervals[interval] - 69) / 12.0);
                value += 0.22 * std::sin (2.0 * juce::MathConstants<double>::pi * frequency * time);
            }

            const auto fade = juce::jmin (1.0, (double) i / fadeSamples,
                                          (double) (numSamples - 1 - i) / fadeSamples);
            buffer.setSample (0, i, (float) (value * juce::jmax (0.0, fade)));
        }

        return buffer;
    }

    AudioSource::Ptr makeSource (const juce::AudioBuffer<float>& buffer, double sampleRate)
    {
        return new AudioSource ("test", juce::AudioBuffer<float> (buffer), sampleRate);
    }

    Pattern oneStepPattern()
    {
        Pattern pattern;
        pattern.bars = 1;
        pattern.stepsPerBar = 8;
        pattern.rebuild();
        pattern.steps[0].sliceIndex = 0;
        pattern.steps[0].probability = 1.0f;
        pattern.steps[0].velocity = 1.0f;
        return pattern;
    }

    GenerationParams makeParamsForRoll()
    {
        GenerationParams params;
        params.seed = 424242;
        params.bars = 2;
        params.stepsPerBar = 16;
        params.density = 0.7f;
        params.mutation = 0.0f;
        return params;
    }

    Slice fullSlice (int length)
    {
        Slice slice;
        slice.startSample = 0;
        slice.endSample = length;
        return slice;
    }

    float renderPeak (const AudioSource::Ptr& source, const Slice& slice, const Pattern& pattern,
                      double seconds = 0.35)
    {
        PhrasePlayer player;
        player.prepare (48000.0, 512, 2);
        player.setSliceBank (source, { slice });
        player.setPattern (pattern);
        player.setTempo (120.0);
        player.setMasterGain (1.0f);
        player.start();

        juce::AudioBuffer<float> block (2, 512);
        float peak = 0.0f;
        const auto blocks = (int) (seconds * 48000.0 / 512.0);

        for (int i = 0; i < blocks; ++i)
        {
            player.process (block, 512);
            peak = juce::jmax (peak, block.getMagnitude (0, 512));
        }

        return peak;
    }

    double renderRms (const AudioSource::Ptr& source, const Slice& slice, const Pattern& pattern,
                      double seconds = 0.35)
    {
        PhrasePlayer player;
        player.prepare (48000.0, 512, 2);
        player.setSliceBank (source, { slice });
        player.setPattern (pattern);
        player.setTempo (120.0);
        player.setMasterGain (1.0f);
        player.start();

        juce::AudioBuffer<float> block (2, 512);
        double sum = 0.0;
        int counted = 0;
        const auto blocks = (int) (seconds * 48000.0 / 512.0);

        for (int i = 0; i < blocks; ++i)
        {
            player.process (block, 512);
            const auto* data = block.getReadPointer (0);

            for (int s = 0; s < 512; ++s)
            {
                sum += (double) data[s] * (double) data[s];
                ++counted;
            }
        }

        return counted > 0 ? std::sqrt (sum / counted) : 0.0;
    }

    double renderWindowRms (const AudioSource::Ptr& source, const Slice& slice,
                            const Pattern& pattern, double fromSeconds, double toSeconds,
                            float tighten, float chance)
    {
        PhrasePlayer player;
        player.prepare (48000.0, 512, 2);
        player.setSliceBank (source, { slice });
        player.setPattern (pattern);
        player.setTempo (120.0);
        player.setMasterGain (1.0f);
        player.setFeel (chance, 0.0f, 0.0f, tighten);
        player.start();

        juce::AudioBuffer<float> block (2, 512);
        const auto total = (int) (toSeconds * 48000.0);
        const auto from = (int) (fromSeconds * 48000.0);

        double sum = 0.0;
        int counted = 0;
        int position = 0;

        while (position < total)
        {
            player.process (block, 512);
            const auto* data = block.getReadPointer (0);

            for (int s = 0; s < 512; ++s)
            {
                const auto absolute = position + s;

                if (absolute >= from && absolute < total)
                {
                    sum += (double) data[s] * (double) data[s];
                    ++counted;
                }
            }

            position += 512;
        }

        return counted > 0 ? std::sqrt (sum / counted) : 0.0;
    }
}

PHRASE_TEST (sliceFilterShapesTheTone)
{
    const auto input = makeTone (48000.0, 1.0, 2000.0f);
    auto source = makeSource (input, 48000.0);
    auto slice = fullSlice (input.getNumSamples());
    const auto pattern = oneStepPattern();

    const auto dryPeak = renderPeak (source, slice, pattern);

    slice.fx.filterEnabled = true;
    slice.fx.filterType = 0;         // low pass
    slice.fx.cutoffHz = 300.0f;
    slice.fx.resonance = 0.1f;

    const auto filteredPeak = renderPeak (source, slice, pattern);

    EXPECT_TRUE (dryPeak > 0.2f);
    EXPECT_TRUE (filteredPeak < dryPeak * 0.6f);
}

PHRASE_TEST (sliceDriveAddsLevel)
{
    const auto input = makeTone (48000.0, 1.0, 220.0f, 0.08f);
    auto source = makeSource (input, 48000.0);
    auto slice = fullSlice (input.getNumSamples());
    const auto pattern = oneStepPattern();

    const auto cleanPeak = renderPeak (source, slice, pattern);

    slice.fx.drive = 0.9f;
    slice.fx.tone = 0.7f;

    const auto drivenPeak = renderPeak (source, slice, pattern);

    EXPECT_TRUE (drivenPeak > cleanPeak * 1.5f);
}

PHRASE_TEST (phraseRateChangesStepSpeed)
{
    const auto input = makeTone (48000.0, 1.0, 220.0f);
    auto source = makeSource (input, 48000.0);
    const auto slice = fullSlice (input.getNumSamples());

    auto pattern = oneStepPattern();
    pattern.stepsPerBar = 8;

    auto run = [&] (double rate)
    {
        PhrasePlayer player;
        player.prepare (48000.0, 512, 2);
        player.setSliceBank (source, { slice });
        player.setPattern (pattern);
        player.setTempo (120.0);
        player.setPhraseRate (rate);
        player.setMasterGain (0.0f);
        player.start();

        juce::AudioBuffer<float> block (2, 512);

        for (int i = 0; i < 24000 / 512; ++i)
            player.process (block, 512);

        return player.getCurrentStep();
    };

    const auto normal = run (1.0);
    const auto doubleTime = run (2.0);

    EXPECT_TRUE (doubleTime >= normal + 2);
}

PHRASE_TEST (variantCacheRendersInBackground)
{
    const auto input = makeTone (48000.0, 2.0, 220.0f);
    auto source = makeSource (input, 48000.0);

    std::vector<Slice> slices;

    for (int i = 0; i < 3; ++i)
    {
        auto slice = fullSlice (12000);
        slice.startSample = i * 12000;
        slice.endSample = slice.startSample + 12000;
        slices.push_back (slice);
    }

    Pattern pattern = oneStepPattern();
    pattern.stepsPerBar = 8;
    pattern.rebuild();
    pattern.steps[0].sliceIndex = 0;
    pattern.steps[0].semitones = 12;
    pattern.steps[2].sliceIndex = 1;
    pattern.steps[2].semitones = -12;

    VariantRenderCache cache (false);
    cache.syncTo (source, slices);

    const auto immediate = cache.request (pattern, 0, PitchMode::preserveDuration);
    EXPECT_TRUE (immediate.empty());
    EXPECT_TRUE (cache.getPendingCount() >= 2);

    cache.drainOnCurrentThread();
    EXPECT_EQ (cache.getPendingCount(), 0);

    const auto ready = cache.request (pattern, 0, PitchMode::preserveDuration);
    EXPECT_EQ ((int) ready.size(), 2);
    EXPECT_EQ (cache.getCachedCount(), 2);

    juce::ignoreUnused (immediate);
}

PHRASE_TEST (tripletGridUsesThreePerBeat)
{
    const auto input = makeTone (48000.0, 2.0, 220.0f);
    auto source = makeSource (input, 48000.0);

    SliceSettings settings;
    settings.mode = SliceMode::grid;
    settings.bpm = 120.0;
    settings.stepsPerBeat = 3;      // eighth-note triplets
    settings.analysePitch = false;

    const auto slices = Slicer::slice (*source, settings);
    EXPECT_EQ ((int) slices.size(), 12);
}

PHRASE_TEST (midiMapsSlicesChromatically)
{
    const auto note = juce::MidiMessage::noteOn (1, 38, (juce::uint8) 100);
    const auto action = MidiControl::decode (note, MidiTriggerMode::slices, 4);

    EXPECT_TRUE (action.type == MidiAction::Type::triggerSlice);
    EXPECT_EQ (action.sliceIndex, 2);
    EXPECT_NEAR (action.velocity, 100.0 / 127.0, 0.01);

    const auto below = MidiControl::decode (juce::MidiMessage::noteOn (1, 30, (juce::uint8) 100),
                                            MidiTriggerMode::slices, 4);
    EXPECT_TRUE (below.type == MidiAction::Type::none);

    const auto beyond = MidiControl::decode (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100),
                                             MidiTriggerMode::slices, 4);
    EXPECT_TRUE (beyond.type == MidiAction::Type::none);

    const auto off = MidiControl::decode (juce::MidiMessage::noteOff (1, 38),
                                          MidiTriggerMode::slices, 4);
    EXPECT_TRUE (off.type == MidiAction::Type::none);
}

PHRASE_TEST (midiPhraseModeStartsAndTransposes)
{
    const auto on = MidiControl::decode (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 90),
                                         MidiTriggerMode::phrase, 8);
    EXPECT_TRUE (on.type == MidiAction::Type::startPhrase);
    EXPECT_EQ (on.transpose, 4);

    const auto off = MidiControl::decode (juce::MidiMessage::noteOff (1, 64),
                                          MidiTriggerMode::phrase, 8);
    EXPECT_TRUE (off.type == MidiAction::Type::stopPhrase);

    const auto panic = MidiControl::decode (juce::MidiMessage::allNotesOff (1),
                                            MidiTriggerMode::phrase, 8);
    EXPECT_TRUE (panic.type == MidiAction::Type::stopPhrase);
}

PHRASE_TEST (midiNoteTriggersSliceWithPitchRatio)
{
    const auto input = makeTone (48000.0, 1.0, 220.0f);
    auto source = makeSource (input, 48000.0);
    auto slice = fullSlice (24000);

    PhrasePlayer player;
    player.prepare (48000.0, 512, 2);
    player.setSliceBank (source, { slice });
    player.setMasterGain (1.0f);
    player.triggerNote (0, 1.0f, 2.0f);

    const auto total = 8192;
    juce::AudioBuffer<float> captured (2, total);
    captured.clear();

    juce::AudioBuffer<float> block (2, 512);
    int position = 0;

    while (position < total)
    {
        const auto numSamples = juce::jmin (512, total - position);
        juce::AudioBuffer<float> view (block.getArrayOfWritePointers(), 2, numSamples);
        player.process (view, numSamples);

        for (int ch = 0; ch < 2; ++ch)
            captured.copyFrom (ch, position, view, ch, 0, numSamples);

        position += numSamples;
    }

    const auto estimate = PitchDetector::estimateBuffer (captured, 0, total, 48000.0);
    EXPECT_NEAR (estimate.frequencyHz, 440.0, 25.0);
}

PHRASE_TEST (fxChainOrderChangesTheSound)
{
    const auto input = makeTone (48000.0, 1.0, 220.0f, 0.08f);
    auto source = makeSource (input, 48000.0);
    auto slice = fullSlice (input.getNumSamples());
    const auto pattern = oneStepPattern();

    slice.fx.filterEnabled = true;
    slice.fx.filterType = 0;
    slice.fx.cutoffHz = 1800.0f;
    slice.fx.resonance = 0.4f;
    slice.fx.drive = 0.8f;
    slice.fx.crush = 0.85f;

    slice.fx.order[0] = 0;
    slice.fx.order[1] = 1;
    slice.fx.order[2] = 2;
    const auto driveFirst = renderRms (source, slice, pattern);

    slice.fx.order[0] = 2;
    slice.fx.order[1] = 0;
    slice.fx.order[2] = 1;
    const auto crushFirst = renderRms (source, slice, pattern);

    const auto reference = juce::jmax (0.001, juce::jmax (driveFirst, crushFirst));

    EXPECT_TRUE (driveFirst > 0.0);
    EXPECT_TRUE (std::abs (driveFirst - crushFirst) > reference * 0.02);
}

PHRASE_TEST (fixedCountSlicingIsExact)
{
    const auto input = makeTone (48000.0, 2.0, 220.0f, 0.5f);
    auto source = makeSource (input, 48000.0);

    SliceSettings settings;
    settings.mode = SliceMode::fixedCount;
    settings.fixedSliceCount = 7;
    settings.analysePitch = false;

    const auto slices = Slicer::slice (*source, settings);
    EXPECT_EQ ((int) slices.size(), 7);
    EXPECT_EQ (slices.front().startSample, 0);
    EXPECT_EQ (slices.back().endSample, input.getNumSamples());
}

PHRASE_TEST (rmsSlicingFindsBursts)
{
    const double sampleRate = 48000.0;
    juce::AudioBuffer<float> buffer (1, (int) (sampleRate * 2.0));
    buffer.clear();

    for (int burst = 0; burst < 4; ++burst)
    {
        const auto start = (int) (sampleRate * (0.2 + (double) burst * 0.45));

        for (int i = 0; i < (int) (sampleRate * 0.2); ++i)
            buffer.setSample (0, start + i, (float) (0.5 * std::sin (2.0 * juce::MathConstants<double>::pi
                                                                      * 300.0 * (double) i / sampleRate)));
    }

    AudioSource source ("bursts.wav", std::move (buffer), sampleRate);

    SliceSettings settings;
    settings.mode = SliceMode::rms;
    settings.sensitivity = 0.6f;
    settings.minSliceSeconds = 0.08;
    settings.analysePitch = false;

    const auto slices = Slicer::slice (source, settings);
    EXPECT_TRUE ((int) slices.size() >= 3);
    EXPECT_TRUE ((int) slices.size() <= 6);
}

PHRASE_TEST (rollKeepsLockedSteps)
{
    auto params = makeParamsForRoll();
    auto pattern = PhraseGenerator::generate (params, 12);

    auto& locked = pattern.steps[3];
    locked.sliceIndex = 5;
    locked.semitones = 7;
    locked.velocity = 0.66f;
    locked.locked = true;

    PhraseGenerator::roll (pattern, params, 12, 999);

    EXPECT_TRUE (pattern.steps[3].locked);
    EXPECT_EQ (pattern.steps[3].sliceIndex, 5);
    EXPECT_EQ (pattern.steps[3].semitones, 7);
    EXPECT_NEAR (pattern.steps[3].velocity, 0.66, 1.0e-6);

    int active = 0;

    for (const auto& step : pattern.steps)
        if (step.isActive())
            ++active;

    EXPECT_TRUE (active > 0);
}

PHRASE_TEST (mutateSkipsLockedSteps)
{
    const auto params = makeParamsForRoll();
    auto pattern = PhraseGenerator::generate (params, 12);

    for (auto& step : pattern.steps)
        if (step.isActive())
            step.locked = true;

    const auto before = pattern;
    PhraseGenerator::mutate (pattern, 1.0f, 4242);

    for (int i = 0; i < pattern.getNumSteps(); ++i)
    {
        EXPECT_EQ (pattern.steps[(size_t) i].sliceIndex, before.steps[(size_t) i].sliceIndex);
        EXPECT_EQ (pattern.steps[(size_t) i].semitones, before.steps[(size_t) i].semitones);
        EXPECT_EQ (pattern.steps[(size_t) i].reverse, before.steps[(size_t) i].reverse);
    }
}

PHRASE_TEST (feelTightenShortensNotes)
{
    const auto input = makeTone (48000.0, 0.4, 220.0f);
    auto source = makeSource (input, 48000.0);
    auto slice = fullSlice (input.getNumSamples());

    Pattern pattern;
    pattern.bars = 1;
    pattern.stepsPerBar = 8;
    pattern.rebuild();
    pattern.steps[0].sliceIndex = 0;
    pattern.steps[0].probability = 1.0f;

    const auto loose = renderWindowRms (source, slice, pattern, 0.15, 0.24, 0.0f, 0.0f);
    const auto tight = renderWindowRms (source, slice, pattern, 0.15, 0.24, 0.9f, 0.0f);

    EXPECT_TRUE (loose > 0.01);
    EXPECT_TRUE (tight < loose * 0.4);
}

PHRASE_TEST (feelChanceReducesTriggers)
{
    const auto input = makeTone (48000.0, 1.0, 220.0f);
    auto source = makeSource (input, 48000.0);
    auto slice = fullSlice (input.getNumSamples());

    Pattern pattern;
    pattern.bars = 2;
    pattern.stepsPerBar = 16;
    pattern.rebuild();

    for (int i = 0; i < pattern.getNumSteps(); i += 2)
    {
        pattern.steps[(size_t) i].sliceIndex = 0;
        pattern.steps[(size_t) i].probability = 1.0f;
    }

    const auto always = renderWindowRms (source, slice, pattern, 0.0, 2.0, 0.0f, 0.0f);
    const auto rare = renderWindowRms (source, slice, pattern, 0.0, 2.0, 0.0f, 1.0f);

    EXPECT_TRUE (always > 0.01);
    EXPECT_TRUE (rare < always * 0.75);
}

PHRASE_TEST (splitSlicePreservesCoverage)
{
    const auto input = makeTone (48000.0, 1.0, 220.0f);
    auto source = AudioSource::Ptr (new AudioSource ("tone.wav",
                                                     juce::AudioBuffer<float> (input), 48000.0));

    SliceManager manager;
    manager.setSource (source, 0);

    Slice slice;
    slice.startSample = 0;
    slice.endSample = input.getNumSamples();

    manager.addSlice (slice);

    const auto newIndex = manager.splitSlice (0, *source);
    EXPECT_TRUE (newIndex >= 0);
    EXPECT_EQ (manager.getNumSlices(), 2);

    const auto* first = manager.getSlice (0);
    const auto* second = manager.getSlice (1);

    if (first != nullptr && second != nullptr)
    {
        EXPECT_EQ (first->startSample, 0);
        EXPECT_EQ (first->endSample, second->startSample);
        EXPECT_EQ (second->endSample, input.getNumSamples());
    }
}

PHRASE_TEST (projectStoresFeelAndLocks)
{
    ProjectState original;
    original.feelChance = 0.25f;
    original.feelNudge = 0.5f;
    original.feelRandomPitch = 0.75f;
    original.feelTighten = 1.0f;

    original.pattern.bars = 1;
    original.pattern.stepsPerBar = 8;
    original.pattern.rebuild();
    original.pattern.steps[0].sliceIndex = 0;
    original.pattern.steps[0].locked = true;

    Slice slice;
    slice.startSample = 0;
    slice.endSample = 4800;
    slice.bus = 2;
    original.slices.push_back (slice);

    auto file = juce::File::createTempFile (".phraz3");
    juce::String error;

    EXPECT_TRUE (original.save (file, error));

    ProjectState loaded;
    EXPECT_TRUE (loaded.load (file, error));

    EXPECT_NEAR (loaded.feelChance, 0.25, 1.0e-6);
    EXPECT_NEAR (loaded.feelNudge, 0.5, 1.0e-6);
    EXPECT_NEAR (loaded.feelRandomPitch, 0.75, 1.0e-6);
    EXPECT_NEAR (loaded.feelTighten, 1.0, 1.0e-6);
    EXPECT_TRUE (loaded.pattern.steps[0].locked);
    EXPECT_EQ (loaded.slices[0].bus, 2);

    file.deleteFile();
}

PHRASE_TEST (busAFiltersRoutedSlices)
{
    const auto input = makeTone (48000.0, 0.5, 2000.0f);
    auto source = makeSource (input, 48000.0);
    auto slice = fullSlice (input.getNumSamples());
    const auto pattern = oneStepPattern();

    const auto dry = renderPeak (source, slice, pattern);

    slice.bus = 1;

    auto render = [&] (bool enabled)
    {
        PhrasePlayer player;
        player.prepare (48000.0, 512, 2);
        player.setSliceBank (source, { slice });
        player.setPattern (pattern);
        player.setTempo (120.0);
        player.setMasterGain (1.0f);

        BusASettings settings;
        settings.enabled = enabled;
        settings.filterType = 0;
        settings.cutoffHz = 200.0f;
        settings.resonance = 0.1f;
        settings.drive = 0.0f;
        settings.level = 1.0f;
        player.setBusA (settings);

        player.start();

        juce::AudioBuffer<float> block (2, 512);
        float peak = 0.0f;

        for (int i = 0; i < 20; ++i)
        {
            player.process (block, 512);
            peak = juce::jmax (peak, block.getMagnitude (0, 512));
        }

        return peak;
    };

    const auto busOff = render (false);
    const auto filtered = render (true);

    EXPECT_TRUE (dry > 0.1f);
    EXPECT_TRUE (busOff > dry * 0.5f);
    EXPECT_TRUE (filtered < dry * 0.4f);
}

PHRASE_TEST (busBTailRingsAfterTheSlice)
{
    const auto input = makeTone (48000.0, 0.1, 440.0f);
    auto source = makeSource (input, 48000.0);
    auto slice = fullSlice (input.getNumSamples());
    const auto pattern = oneStepPattern();

    auto renderTail = [&] (bool enabled, int bus)
    {
        slice.bus = bus;

        PhrasePlayer player;
        player.prepare (48000.0, 512, 2);
        player.setSliceBank (source, { slice });
        player.setPattern (pattern);
        player.setTempo (120.0);
        player.setMasterGain (1.0f);

        BusBSettings settings;
        settings.enabled = enabled;
        settings.delayBeats = 0.25f;
        settings.feedback = 0.5f;
        settings.reverbMix = 0.4f;
        settings.reverbSize = 0.7f;
        settings.level = 1.0f;
        player.setBusB (settings);

        player.start();

        juce::AudioBuffer<float> block (2, 512);
        double sum = 0.0;
        int counted = 0;
        int position = 0;
        const auto total = 48000; // 1 second

        while (position < total)
        {
            player.process (block, 512);
            const auto* data = block.getReadPointer (0);

            for (int i = 0; i < 512; ++i)
            {
                const auto absolute = position + i;

                if (absolute >= 24000 && absolute < 40000)
                {
                    sum += (double) data[i] * (double) data[i];
                    ++counted;
                }
            }

            position += 512;
        }

        return counted > 0 ? std::sqrt (sum / counted) : 0.0;
    };

    const auto dryTail = renderTail (false, 1);
    const auto wetTail = renderTail (true, 2);

    EXPECT_TRUE (wetTail > 0.002);
    EXPECT_TRUE (wetTail > dryTail * 4.0);
}

PHRASE_TEST (sliceFadeSoftensTheAttack)
{
    const auto input = makeTone (48000.0, 0.4, 220.0f);
    auto source = makeSource (input, 48000.0);
    auto slice = fullSlice (input.getNumSamples());
    const auto pattern = oneStepPattern();

    const auto hardAttack = renderWindowRms (source, slice, pattern, 0.005, 0.06, 0.0f, 0.0f);

    slice.fade = 1.0f;
    const auto softAttack = renderWindowRms (source, slice, pattern, 0.005, 0.06, 0.0f, 0.0f);

    EXPECT_TRUE (hardAttack > 0.02);
    EXPECT_TRUE (softAttack < hardAttack * 0.6);
}

PHRASE_TEST (presetRoundTripEmbedsAudio)
{
    const auto input = makeTone (48000.0, 0.5, 220.0f);
    auto source = AudioSource::Ptr (new AudioSource ("tone", juce::AudioBuffer<float> (input), 48000.0));

    ProjectState project;
    project.name = "Preset Test";
    project.tempo = 128.0;
    project.feelChance = 0.5f;

    Slice slice;
    slice.startSample = 0;
    slice.endSample = input.getNumSamples();
    project.slices.push_back (slice);

    project.pattern.bars = 1;
    project.pattern.stepsPerBar = 8;
    project.pattern.rebuild();
    project.pattern.steps[0].sliceIndex = 0;

    auto file = juce::File::createTempFile (".phraz3p");
    file.deleteFile();

    juce::String error;
    EXPECT_TRUE (PresetManager::save (project, source, file, error));
    EXPECT_TRUE (file.existsAsFile());

    ProjectState loaded;
    AudioSource::Ptr loadedSource;
    EXPECT_TRUE (PresetManager::load (file, loaded, loadedSource, 48000.0, error));

    EXPECT_EQ (loaded.name, "Preset Test");
    EXPECT_NEAR (loaded.tempo, 128.0, 1.0e-9);
    EXPECT_NEAR (loaded.feelChance, 0.5, 1.0e-6);
    EXPECT_EQ ((int) loaded.slices.size(), 1);
    EXPECT_TRUE (loadedSource != nullptr);

    if (loadedSource != nullptr)
    {
        EXPECT_NEAR (loadedSource->getLengthSeconds(), 0.5, 0.02);
        EXPECT_EQ (loadedSource->getNumChannels(), 1);
    }

    file.deleteFile();
}

PHRASE_TEST (midiExportWritesNotesAndTempo)
{
    const auto input = makeTone (48000.0, 1.0, 220.0f);
    auto source = makeSource (input, 48000.0);

    auto slice = fullSlice (10000);
    slice.pitch.midiNote = 45;      // A2
    slice.pitch.voiced = true;

    std::vector<Slice> slices { slice, slice };

    Pattern pattern = oneStepPattern();
    pattern.stepsPerBar = 8;
    pattern.rebuild();
    pattern.steps[0].sliceIndex = 0;
    pattern.steps[0].semitones = 0;
    pattern.steps[0].velocity = 1.0f;
    pattern.steps[4].sliceIndex = 1;
    pattern.steps[4].semitones = 12;
    pattern.steps[4].velocity = 0.5f;

    auto file = juce::File::createTempFile (".mid");
    file.deleteFile();

    MidiExporter::Options options;
    options.bpm = 125.0;
    options.transposeSemitones = 2;

    juce::String error;
    EXPECT_TRUE (MidiExporter::exportToFile (pattern, slices, file, options, error));
    EXPECT_TRUE (file.existsAsFile());

    juce::MidiFile midi;
    std::unique_ptr<juce::FileInputStream> stream (file.createInputStream());
    EXPECT_TRUE (stream != nullptr);

    if (stream != nullptr)
    {
        EXPECT_TRUE (midi.readFrom (*stream));

        const auto* track = midi.getTrack (0);
        EXPECT_TRUE (track != nullptr);

        int noteCount = 0;
        int firstNote = -1;
        int tempo = 0;

        if (track != nullptr)
        {
            for (int i = 0; i < track->getNumEvents(); ++i)
            {
                const auto message = track->getEventPointer (i)->message;

                if (message.isNoteOn())
                {
                    if (firstNote < 0)
                        firstNote = message.getNoteNumber();

                    ++noteCount;
                }

                if (message.isTempoMetaEvent())
                    tempo = (int) std::lround (60.0 / message.getTempoSecondsPerQuarterNote());
            }
        }

        EXPECT_EQ (noteCount, 2);
        EXPECT_EQ (firstNote, 47);      // 45 + 0 + transpose 2
        EXPECT_TRUE (tempo >= 124 && tempo <= 126);
    }

    file.deleteFile();
}

PHRASE_TEST (tempoDetectsClickTrack)
{
    const auto input = makeClickTrack (48000.0, 8.0, 120.0);
    const auto estimate = TempoKeyDetector::detectTempo (input, 48000.0);

    EXPECT_TRUE (estimate.valid);
    EXPECT_NEAR (estimate.bpm, 120.0, 2.0);
    EXPECT_TRUE (estimate.confidence > 0.15f);
}

PHRASE_TEST (keyDetectsCMajorTriad)
{
    const auto input = makeTriad (48000.0, 3.0, 60, false);
    const auto estimate = TempoKeyDetector::detectKey (input, 48000.0);

    EXPECT_TRUE (estimate.valid);
    EXPECT_EQ (estimate.root, 0);
    EXPECT_FALSE (estimate.minor);
    EXPECT_EQ (estimate.toString(), juce::String ("C MAJOR"));
}

PHRASE_TEST (layerStackAutoMatchAndMix)
{
    EXPECT_EQ (LayerStack::nearestTranspose (11, 0), 1);
    EXPECT_EQ (LayerStack::nearestTranspose (0, 11), -1);
    EXPECT_EQ (LayerStack::nearestTranspose (0, 6), 6);
    EXPECT_EQ (LayerStack::nearestTranspose (0, 7), -5);
    EXPECT_EQ (LayerStack::nearestTranspose (9, 5), -4);
    EXPECT_NEAR (LayerStack::tempoStretch (90.0, 120.0), 0.75, 1.0e-9);
    EXPECT_NEAR (LayerStack::tempoStretch (0.0, 120.0), 1.0, 1.0e-9);

    LayerStack stack;
    juce::String error;

    auto clickSource = makeSource (makeClickTrack (48000.0, 4.0, 90.0), 48000.0);
    auto triadSource = makeSource (makeTriad (48000.0, 2.0, 57, true), 48000.0);   // A minor

    EXPECT_TRUE (stack.addSource (clickSource, 0, error));
    EXPECT_TRUE (stack.addSource (triadSource, 1, error));
    EXPECT_EQ (stack.getNumLayers(), 2);

    auto& first = stack.getLayer (0);
    first.tempo = { 90.0, 1.0f, true };
    first.key = { 0, false, 1.0f, true };

    auto& second = stack.getLayer (1);
    second.tempo = { 120.0, 1.0f, true };
    second.key = { 9, true, 1.0f, true };

    stack.autoMatchAll (120.0, 5);      // project is F minor

    EXPECT_NEAR (first.stretch, 0.75, 0.001);
    EXPECT_EQ (first.transpose, 5);
    EXPECT_NEAR (second.stretch, 1.0, 0.001);
    EXPECT_EQ (second.transpose, -4);   // A up/down to F

    const auto mix = stack.renderMix (48000.0);
    EXPECT_EQ (mix.getNumChannels(), 2);
    EXPECT_TRUE (mix.getNumSamples() > 0);
    EXPECT_TRUE (mix.getMagnitude (0, mix.getNumSamples()) > 0.05f);
    EXPECT_TRUE (mix.getMagnitude (0, mix.getNumSamples()) <= 0.951f);
}

PHRASE_TEST (scaleRootShiftsGeneratedPitches)
{
    GenerationParams params;
    params.seed = 98765;
    params.bars = 1;
    params.stepsPerBar = 16;
    params.density = 0.9f;
    params.pitchVariation = 1.0f;
    params.mutation = 0.0f;
    params.complexity = 0.6f;
    params.scaleType = 0;
    params.scaleRoot = 0;

    const auto base = PhraseGenerator::generate (params, 4);

    params.scaleRoot = 5;
    const auto shifted = PhraseGenerator::generate (params, 4);

    EXPECT_EQ (base.getNumSteps(), shifted.getNumSteps());

    bool foundPitchedStep = false;

    for (int i = 0; i < base.getNumSteps(); ++i)
    {
        const auto before = base.steps[(size_t) i].semitones;

        if (before == 0)
            continue;

        foundPitchedStep = true;
        EXPECT_EQ (shifted.steps[(size_t) i].semitones,
                   juce::jlimit (-24, 24, before + 5));
    }

    EXPECT_TRUE (foundPitchedStep);
}
