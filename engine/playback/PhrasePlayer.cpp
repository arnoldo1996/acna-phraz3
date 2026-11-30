#include "playback/PhrasePlayer.h"

#include <algorithm>

namespace phraz3
{
    PhrasePlayer::PhrasePlayer() = default;

    void PhrasePlayer::prepare (double sampleRateIn, int maximumBlockSize, int numChannels)
    {
        juce::ignoreUnused (numChannels);

        sampleRate = sampleRateIn > 0.0 ? sampleRateIn : 48000.0;
        preparedBlockSize = juce::jmax (32, maximumBlockSize);

        for (auto& voice : voices)
            voice.prepare (sampleRate);

        busProcessor.prepare (sampleRate, preparedBlockSize);

        for (auto& buffer : busBuffers)
            buffer.setSize (2, preparedBlockSize, false, true, false);

        samplesToNextStep = 0.0;
        smoothedMasterGain = masterGain.load (std::memory_order_relaxed);
    }

    void PhrasePlayer::reset()
    {
        playing.store (false, std::memory_order_release);

        for (auto& voice : voices)
            voice.stopNow();

        busProcessor.reset();

        nextVoiceIndex = 0;
        currentStep.store (0, std::memory_order_relaxed);
        playheadSamples.store (0, std::memory_order_relaxed);
        samplesToNextStep = 0.0;
        activeVoiceCount.store (0, std::memory_order_relaxed);
        outputLevel.store (0.0f, std::memory_order_relaxed);
    }

    void PhrasePlayer::setSliceBank (AudioSource::Ptr source, const std::vector<Slice>& slices)
    {
        // Entry index always matches slice index, so a skipped or invalid slice
        // cannot shift every step onto the wrong sample.
        model.numEntries = juce::jlimit (0, kMaxSlices, (int) slices.size());
        modelVariants.clear();

        for (int i = 0; i < model.numEntries; ++i)
        {
            model.entries[(size_t) i] = PlaybackSlice {};

            const auto& slice = slices[(size_t) i];

            if (source == nullptr || ! slice.isValid())
                continue;

            auto& entry = model.entries[(size_t) i];
            entry.source      = source;
            entry.startSample = slice.startSample;
            entry.endSample   = slice.endSample;
            entry.gain        = slice.gain;
            entry.pan         = slice.pan;
            entry.rate        = slice.playbackRate;
            entry.reversed    = slice.reversed;
            entry.bus         = slice.bus;
            entry.fade        = slice.fade;
            entry.fx          = slice.fx;
        }

        modelBaseCount = model.numEntries;
        publishModel();
    }

    void PhrasePlayer::setVariants (const std::vector<RenderedVariant>& variants)
    {
        model.numEntries = modelBaseCount;
        modelVariants.clear();

        for (const auto& variant : variants)
        {
            if (variant.audio == nullptr
                 || ! juce::isPositiveAndBelow (variant.sliceIndex, modelBaseCount))
                continue;

            if (model.numEntries >= kMaxPlaybackEntries)
                break;

            const auto entryIndex = model.numEntries;
            const auto& base = model.entries[(size_t) variant.sliceIndex];

            auto& entry = model.entries[(size_t) entryIndex];
            entry = PlaybackSlice {};
            entry.source      = variant.audio;
            entry.startSample = 0;
            entry.endSample   = variant.audio->getNumSamples();
            entry.rate        = 1.0f;
            entry.gain        = base.gain;
            entry.pan         = base.pan;
            entry.reversed    = base.reversed;
            entry.bus         = base.bus;
            entry.fade        = base.fade;
            entry.fx          = base.fx;

            modelVariants.push_back ({ variant.sliceIndex, variant.semitones, entryIndex });
            ++model.numEntries;
        }

        publishModel();
    }

    int PhrasePlayer::findVariant (int sliceIndex, int semitones) const noexcept
    {
        for (const auto& key : modelVariants)
            if (key.sliceIndex == sliceIndex && key.semitones == semitones)
                return key.entryIndex;

        return -1;
    }

    void PhrasePlayer::setPattern (const Pattern& pattern)
    {
        model.numSteps = juce::jlimit (0, kMaxSteps, pattern.getNumSteps());
        model.stepsPerBar = juce::jlimit (4, 32, pattern.stepsPerBar);

        const auto transpose = transposeSemitones.load (std::memory_order_relaxed);

        for (int i = 0; i < model.numSteps; ++i)
        {
            const auto& step = pattern.steps[(size_t) i];
            auto& target = model.steps[(size_t) i];

            target = PlaybackStep {};
            target.sliceIndex = step.sliceIndex;

            if (! step.isActive())
                continue;

            target.velocity    = step.velocity;
            target.ratchets    = step.ratchets;
            target.probability = step.probability;
            target.reverse     = step.reverse;

            const auto absoluteSemitones = step.semitones + transpose;
            const auto variantEntry = findVariant (step.sliceIndex, absoluteSemitones);

            if (variantEntry >= 0)
            {
                target.entryIndex = variantEntry;
                target.pitchRatio = 1.0f;
            }
            else if (juce::isPositiveAndBelow (step.sliceIndex, modelBaseCount))
            {
                target.entryIndex = step.sliceIndex;
                target.pitchRatio = (float) std::pow (2.0, (double) absoluteSemitones / 12.0);
            }
        }

        publishModel();
    }

    void PhrasePlayer::publishModel()
    {
        // The writer never touches the buffer the audio thread has claimed.
        // Publishing blocks only the message thread, never the audio thread.
        const juce::SpinLock::ScopedLockType lock (publishLock);

        const auto live = liveIndex.load (std::memory_order_relaxed);
        const auto reading = readerIndex.load (std::memory_order_acquire);

        int target = 0;

        while (target == live || target == reading)
            ++target;

        snapshots[(size_t) target] = model;
        liveIndex.store (target, std::memory_order_release);

        contentReady.store (model.numSteps > 0 && model.numEntries > 0, std::memory_order_release);
    }

    void PhrasePlayer::setTempo (double bpm) noexcept
    {
        tempo.store (juce::jlimit (20.0, 300.0, bpm), std::memory_order_relaxed);
    }

    void PhrasePlayer::setPhraseRate (double rate) noexcept
    {
        phraseRate.store (juce::jlimit (0.25, 4.0, rate), std::memory_order_relaxed);
    }

    void PhrasePlayer::fillScope (float* destination, int numSamples) const noexcept
    {
        if (destination == nullptr || numSamples <= 0)
            return;

        const auto write = scopeWrite.load (std::memory_order_relaxed);
        const auto count = juce::jmin (numSamples, kScopeSize);

        for (int i = 0; i < count; ++i)
        {
            const auto index = (write - count + i + kScopeSize * 2) % kScopeSize;
            destination[i] = scopeSamples[(size_t) index];
        }
    }

    void PhrasePlayer::setMasterGain (float gain) noexcept
    {
        masterGain.store (juce::jlimit (0.0f, 2.0f, gain), std::memory_order_relaxed);
    }

    void PhrasePlayer::setTransposeSemitones (int semitones) noexcept
    {
        transposeSemitones.store (juce::jlimit (-24, 24, semitones), std::memory_order_relaxed);
    }

    void PhrasePlayer::setLooping (bool shouldLoop) noexcept
    {
        looping.store (shouldLoop, std::memory_order_relaxed);
    }

    void PhrasePlayer::setFeel (float chance, float nudge, float randomPitch, float tighten) noexcept
    {
        feelChance.store (juce::jlimit (0.0f, 1.0f, chance), std::memory_order_relaxed);
        feelNudge.store (juce::jlimit (0.0f, 1.0f, nudge), std::memory_order_relaxed);
        feelRandomPitch.store (juce::jlimit (0.0f, 1.0f, randomPitch), std::memory_order_relaxed);
        feelTighten.store (juce::jlimit (0.0f, 1.0f, tighten), std::memory_order_relaxed);
    }

    void PhrasePlayer::triggerPreview (int sliceIndex, float velocity) noexcept
    {
        triggerNote (sliceIndex, velocity, 1.0f);
    }

    void PhrasePlayer::triggerNote (int sliceIndex, float velocity, float pitchRatio) noexcept
    {
        if (sliceIndex < 0)
            return;

        const auto write = previewWrite.load (std::memory_order_relaxed);
        previewQueue[(size_t) (write % (int) previewQueue.size())] = { sliceIndex, velocity, pitchRatio };
        previewWrite.store (write + 1, std::memory_order_release);
    }

    void PhrasePlayer::start() noexcept
    {
        currentStep.store (0, std::memory_order_relaxed);
        playheadSamples.store (0, std::memory_order_relaxed);
        samplesToNextStep = 0.0;
        playing.store (true, std::memory_order_release);
    }

    void PhrasePlayer::stop() noexcept
    {
        playing.store (false, std::memory_order_release);
    }

    void PhrasePlayer::resetPosition() noexcept
    {
        currentStep.store (0, std::memory_order_relaxed);
        playheadSamples.store (0, std::memory_order_relaxed);
        samplesToNextStep = 0.0;
    }

    void PhrasePlayer::consumePreviews (const Snapshot& snapshot) noexcept
    {
        auto read = previewRead.load (std::memory_order_relaxed);
        const auto write = previewWrite.load (std::memory_order_acquire);

        while (read < write)
        {
            const auto& request = previewQueue[(size_t) (read % (int) previewQueue.size())];
            ++read;

            if (! juce::isPositiveAndBelow (request.sliceIndex, snapshot.numEntries))
                continue;

            auto& voice = voices[(size_t) (nextVoiceIndex++ % kMaxVoices)];
            const auto& slice = snapshot.entries[(size_t) request.sliceIndex];
            voice.start (slice, 0, juce::jlimit (0.0f, 2.0f, request.velocity),
                         juce::jlimit (0.05f, 16.0f, request.pitchRatio),
                         slice.reversed);
        }

        previewRead.store (read, std::memory_order_release);
    }

    void PhrasePlayer::startVoice (const Snapshot& snapshot, const PlaybackStep& step, int delaySamples,
                                   float velocityScale, float gateRatio, int randomSemitones) noexcept
    {
        if (! juce::isPositiveAndBelow (step.entryIndex, snapshot.numEntries))
            return;

        const auto& slice = snapshot.entries[(size_t) step.entryIndex];

        const auto semitones = randomSemitones;
        const auto pitchRatio = step.pitchRatio * (float) std::pow (2.0, (double) semitones / 12.0);

        auto& voice = voices[(size_t) (nextVoiceIndex++ % kMaxVoices)];
        voice.start (slice, delaySamples,
                     juce::jlimit (0.0f, 2.0f, step.velocity * velocityScale),
                     juce::jlimit (0.05f, 16.0f, pitchRatio),
                     slice.reversed != step.reverse,
                     gateRatio);
    }

    void PhrasePlayer::triggerStep (const Snapshot& snapshot, double stepLength) noexcept
    {
        const auto index = juce::jlimit (0, snapshot.numSteps - 1,
                                         currentStep.load (std::memory_order_relaxed));

        const auto& step = snapshot.steps[(size_t) index];

        if (step.entryIndex >= 0)
        {
            auto randomFloat = [this]() -> float
            {
                probabilityState ^= probabilityState << 13;
                probabilityState ^= probabilityState >> 17;
                probabilityState ^= probabilityState << 5;

                return (float) (probabilityState & 0xffffff) / (float) 0xffffff;
            };

            const auto chance = feelChance.load (std::memory_order_relaxed);
            const auto nudge = feelNudge.load (std::memory_order_relaxed);
            const auto randomPitch = feelRandomPitch.load (std::memory_order_relaxed);
            const auto tighten = feelTighten.load (std::memory_order_relaxed);

            const auto effectiveProbability = juce::jlimit (0.0f, 1.0f,
                                                            step.probability * (1.0f - chance * 0.9f));

            bool shouldTrigger = effectiveProbability >= 0.999f;

            if (! shouldTrigger)
                shouldTrigger = randomFloat() < effectiveProbability;

            if (shouldTrigger)
            {
                const auto ratchets = juce::jlimit (1, 4, step.ratchets);
                const auto gateRatio = juce::jlimit (0.05f, 1.0f, 1.0f - tighten * 0.8f);

                const auto randomSemitones = randomPitch > 0.001f
                                               ? (int) std::lround ((randomFloat() * 2.0f - 1.0f)
                                                                     * randomPitch * 7.0f)
                                               : 0;

                for (int r = 0; r < ratchets; ++r)
                {
                    auto delay = (int) std::lround ((double) r * stepLength / (double) ratchets);

                    if (nudge > 0.001f)
                        delay += (int) std::lround ((double) (randomFloat() * 2.0f - 1.0f)
                                                     * (double) nudge * stepLength * 0.25);

                    startVoice (snapshot, step, juce::jmax (0, delay),
                                r == 0 ? 1.0f : 0.72f, gateRatio, randomSemitones);
                }
            }
        }

        auto next = index + 1;

        if (next >= snapshot.numSteps)
        {
            if (looping.load (std::memory_order_relaxed))
                next = 0;
            else
            {
                playing.store (false, std::memory_order_release);
                next = 0;
            }
        }

        currentStep.store (next, std::memory_order_relaxed);
    }

    void PhrasePlayer::renderVoices (juce::AudioBuffer<float>& output, int startSample, int numSamples) noexcept
    {
        const auto busesReady = numSamples <= preparedBlockSize;

        for (auto& voice : voices)
        {
            if (! voice.isActive())
                continue;

            const auto bus = voice.getBus();

            if (busesReady && bus == 1)
                voice.render (busBuffers[0], startSample, numSamples);
            else if (busesReady && bus == 2)
                voice.render (busBuffers[1], startSample, numSamples);
            else
                voice.render (output, startSample, numSamples);
        }
    }

    void PhrasePlayer::process (juce::AudioBuffer<float>& output, int numSamples) noexcept
    {
        output.clear();

        if (numSamples <= 0 || output.getNumChannels() <= 0)
            return;

        const auto busesReady = numSamples <= preparedBlockSize;

        if (busesReady)
        {
            for (auto& buffer : busBuffers)
                buffer.clear (0, numSamples);
        }

        auto index = readerIndex.load (std::memory_order_relaxed);

        {
            // Claim the newest snapshot if the message thread is not mid-publish.
            // If it is, keep the previous snapshot: the writer guarantees it never
            // writes the buffer the audio thread has claimed.
            const juce::SpinLock::ScopedTryLockType lock (publishLock);

            if (lock.isLocked())
            {
                const auto newest = liveIndex.load (std::memory_order_acquire);

                if (newest != index)
                {
                    index = newest;
                    readerIndex.store (index, std::memory_order_release);
                }
            }
        }

        const auto& snapshot = snapshots[(size_t) index];

        consumePreviews (snapshot);

        int offset = 0;
        int remaining = numSamples;

        if (playing.load (std::memory_order_acquire) && snapshot.numSteps > 0)
        {
            const auto rate = juce::jlimit (0.25, 4.0, phraseRate.load (std::memory_order_relaxed));
            const auto stepLength = samplesPerStep (sampleRate,
                                                    tempo.load (std::memory_order_relaxed),
                                                    snapshot.stepsPerBar) / rate;

            if (stepLength > 1.0)
            {
                while (remaining > 0)
                {
                    if (samplesToNextStep <= 0.0)
                    {
                        triggerStep (snapshot, stepLength);
                        samplesToNextStep += stepLength;
                    }

                    const auto chunk = juce::jmax (1, juce::jmin (remaining,
                                                                  (int) std::ceil (samplesToNextStep)));

                    renderVoices (output, offset, chunk);

                    offset += chunk;
                    remaining -= chunk;
                    samplesToNextStep -= (double) chunk;
                }
            }
        }
        else
        {
            renderVoices (output, offset, remaining);
        }

        if (playing.load (std::memory_order_relaxed))
            playheadSamples.fetch_add (numSamples, std::memory_order_relaxed);

        if (busesReady)
        {
            busProcessor.process (busBuffers[0], busBuffers[1], numSamples,
                                  tempo.load (std::memory_order_relaxed));

            for (int ch = 0; ch < output.getNumChannels(); ++ch)
            {
                output.addFrom (ch, 0, busBuffers[0], juce::jmin (ch, 1), 0, numSamples);
                output.addFrom (ch, 0, busBuffers[1], juce::jmin (ch, 1), 0, numSamples);
            }
        }

        const auto targetGain = masterGain.load (std::memory_order_relaxed);

        if (std::abs (targetGain - smoothedMasterGain) > 1.0e-4f)
        {
            const auto startGain = smoothedMasterGain;

            for (int ch = 0; ch < output.getNumChannels(); ++ch)
                output.applyGainRamp (ch, 0, numSamples, startGain, targetGain);

            smoothedMasterGain = targetGain;
        }
        else if (std::abs (targetGain - 1.0f) > 1.0e-4f)
        {
            output.applyGain (targetGain);
        }

        int active = 0;

        for (const auto& voice : voices)
            if (voice.isActive())
                ++active;

        activeVoiceCount.store (active, std::memory_order_relaxed);
        outputLevel.store (output.getMagnitude (0, numSamples), std::memory_order_relaxed);

        // Feed the UI scope with a mono mix of what actually left the engine.
        auto write = scopeWrite.load (std::memory_order_relaxed);
        const auto* left = output.getReadPointer (0, 0);
        const auto* right = output.getNumChannels() > 1 ? output.getReadPointer (1, 0) : left;
        const auto channels = output.getNumChannels();

        for (int i = 0; i < numSamples; ++i)
        {
            const auto mono = channels > 1 ? 0.5f * (left[i] + right[i]) : left[i];
            scopeSamples[(size_t) write] = mono;
            write = (write + 1) % kScopeSize;
        }

        scopeWrite.store (write, std::memory_order_relaxed);
    }
}
