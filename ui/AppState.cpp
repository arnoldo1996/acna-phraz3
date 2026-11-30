#include "AppState.h"
#include "project/PresetManager.h"

#include "audio/DemoMaterial.h"

namespace phraz3
{
    AppState::AppState()
    {
        // The render worker notifies through AsyncUpdater, which is safe to call
        // from any thread and cancels pending updates when AppState is destroyed.
        variantCache.onVariantsChanged = [this] { triggerAsyncUpdate(); };

        // A brand-new session (especially a freshly loaded plug-in) has to have a
        // real step grid before any view paints: Pattern::getNumSteps() is the
        // vector size, so an unbuilt pattern is empty, not "bars * stepsPerBar".
        pattern.stepsPerBar = stepsPerBar;
        pattern.bars = bars;
        pattern.params = params;
        pattern.seed = params.seed;
        pattern.rebuild();

        // The guide follows the project key on a fresh session.
        params.scaleRoot = getProjectRootPitchClass();
        pattern.params = params;

        patternUndo.clear();
        patternRedo.clear();
        lastPatternState = pattern;
    }

    AppState::~AppState() = default;

    void AppState::handleAsyncUpdate()
    {
        publishToPlayer();
        sendChangeMessage();
    }

    void AppState::prepareToPlay (double sampleRateIn, int blockSizeIn)
    {
        engineSampleRate = sampleRateIn > 0.0 ? sampleRateIn : 48000.0;
        blockSize = juce::jmax (32, blockSizeIn);

        sources.setEngineSampleRate (engineSampleRate);

        player.prepare (engineSampleRate, blockSize, 2);
        recorder.prepare (engineSampleRate, 2, 120.0);

        transport.prepare (engineSampleRate);
        transport.setTempo (tempo);

        player.setTempo (tempo);
        player.setPhraseRate (phraseRate);
        player.setMasterGain (masterGain);
    }

    AudioSource::Ptr AppState::loadFile (const juce::File& file, juce::String& error)
    {
        auto source = sources.loadFile (file, error);

        if (source == nullptr)
            return nullptr;

        adoptSource (source, true);
        sourcePath = file.getFullPathName();

        setStatus ("Loaded " + file.getFileName() + " ("
                    + juce::String (source->getLengthSeconds(), 2) + " s, "
                    + juce::String (source->getNumChannels()) + " ch)");

        return source;
    }

    void AppState::loadDemo()
    {
        auto source = DemoMaterial::create (engineSampleRate);
        sources.addSource (source);
        adoptSource (source, true);
        sourcePath.clear();
        projectName = "ACNA Demo";

        sliceMode = SliceMode::transient;
        sliceSettings.mode = sliceMode;
        sliceSettings.bpm = tempo;
        sliceCurrent (sliceSettings);

        if (sliceManager.getNumSlices() > 0 && pattern.getNumActive() == 0)
            generate (0);

        setStatus ("Demo loaded: " + juce::String (sliceManager.getNumSlices()) + " slices, "
                    + juce::String (pattern.getNumActive()) + " steps. Press PLAY.");
        sendChangeMessage();
    }

    void AppState::adoptSource (AudioSource::Ptr source, bool resetSession)
    {
        currentSource = std::move (source);

        if (currentSource == nullptr)
        {
            currentSourceIndex = -1;
            return;
        }

        currentSourceIndex = juce::jmax (0, sources.indexOf (currentSource.get()));

        if (resetSession)
        {
            resetSessionForSource();
        }
        else
        {
            sliceManager.setSource (currentSource, currentSourceIndex);
            publishToPlayer();
        }

        sendChangeMessage();
    }

    void AppState::resetSessionForSource()
    {
        sliceManager.clear();
        sliceManager.setSource (currentSource, currentSourceIndex);
        selectedSlice = -1;

        pattern = Pattern {};
        pattern.stepsPerBar = stepsPerBar;
        pattern.bars = bars;
        pattern.params = params;
        pattern.seed = params.seed;
        pattern.rebuild();

        patternUndo.clear();
        patternRedo.clear();
        lastPatternState = pattern;

        publishToPlayer();
        player.stop();

        sendChangeMessage();
    }

    juce::String AppState::getSourceName() const
    {
        return currentSource != nullptr ? currentSource->getName() : juce::String ("--");
    }

    bool AppState::beginRecording (double maxSeconds)
    {
        if (recorder.isRecording())
            return false;

        recorder.prepare (engineSampleRate, 2, juce::jlimit (2.0, 600.0, maxSeconds));
        recorder.start();

        setStatus ("Recording... press REC again to stop.");
        sendChangeMessage();
        return true;
    }

    AudioSource::Ptr AppState::endRecording()
    {
        if (currentSource == nullptr && ! recorder.isRecording())
            return nullptr;

        const auto recorded = recorder.takeRecording ("Recording " + juce::Time::getCurrentTime().formatted ("%H%M%S"));

        if (recorded == nullptr)
        {
            setStatus ("Nothing captured.");
            sendChangeMessage();
            return nullptr;
        }

        sources.addSource (recorded);
        adoptSource (recorded, true);
        sourcePath.clear();

        setStatus ("Recorded " + juce::String (recorded->getLengthSeconds(), 2) + " s.");
        sendChangeMessage();
        return recorded;
    }

    void AppState::sliceCurrent (const SliceSettings& settings)
    {
        if (currentSource == nullptr)
        {
            setStatus ("Load or record a source before slicing.");
            sendChangeMessage();
            return;
        }

        auto settingsToUse = settings;
        settingsToUse.bpm = tempo;

        auto newSlices = Slicer::slice (*currentSource, settingsToUse);
        sliceManager.replaceSlices (std::move (newSlices));
        selectedSlice = sliceManager.getNumSlices() > 0 ? 0 : -1;

        if (pattern.getNumActive() == 0)
        {
            generate (0);
        }
        else
        {
            clampPatternToSliceBank();
            publishToPlayer();
        }

        setStatus ("Sliced with " + juce::String (sliceModeName (settingsToUse.mode))
                    + " mode: " + juce::String (sliceManager.getNumSlices()) + " slices.");
        sendChangeMessage();
    }

    void AppState::clearSlices()
    {
        sliceManager.clearSlices();
        selectedSlice = -1;
        publishToPlayer();
        setStatus ("Slices cleared.");
        sendChangeMessage();
    }

    void AppState::selectSlice (int index)
    {
        if (! juce::isPositiveAndBelow (index, sliceManager.getNumSlices()))
            index = -1;

        if (selectedSlice == index)
            return;

        selectedSlice = index;
        sendChangeMessage();
    }

    void AppState::auditionSlice (int index)
    {
        if (! juce::isPositiveAndBelow (index, sliceManager.getNumSlices()))
            return;

        selectSlice (index);
        player.triggerPreview (index);
    }

    void AppState::auditionSelectedSlice()
    {
        auditionSlice (selectedSlice);
    }

    void AppState::setSliceGain (int index, float gain)
    {
        if (auto* slice = sliceManager.getSlice (index))
        {
            slice->gain = juce::jlimit (0.0f, 2.0f, gain);
            publishToPlayer();
            sendChangeMessage();
        }
    }

    void AppState::setSlicePan (int index, float pan)
    {
        if (auto* slice = sliceManager.getSlice (index))
        {
            slice->pan = juce::jlimit (-1.0f, 1.0f, pan);
            publishToPlayer();
            sendChangeMessage();
        }
    }

    void AppState::setSliceStretch (int index, float stretch)
    {
        if (auto* slice = sliceManager.getSlice (index))
        {
            slice->stretch = juce::jlimit (0.25f, 4.0f, stretch);
            publishToPlayer();
            sendChangeMessage();
        }
    }

    void AppState::setSliceFade (int index, float fade)
    {
        if (auto* slice = sliceManager.getSlice (index))
        {
            slice->fade = juce::jlimit (0.0f, 1.0f, fade);
            publishToPlayer();
            sendChangeMessage();
        }
    }

    void AppState::setSliceBus (int index, int bus)    {
        if (auto* slice = sliceManager.getSlice (index))
        {
            slice->bus = juce::jlimit (0, 2, bus);
            publishToPlayer();
            sendChangeMessage();
        }
    }

    void AppState::setBusA (const BusASettings& settings)
    {
        busA = settings;
        player.setBusA (busA);
        sendChangeMessage();
    }

    void AppState::setBusB (const BusBSettings& settings)
    {
        busB = settings;
        player.setBusB (busB);
        sendChangeMessage();
    }

    void AppState::setFeel (float chance, float nudge, float randomPitch, float tighten)
    {
        feelChance = juce::jlimit (0.0f, 1.0f, chance);
        feelNudge = juce::jlimit (0.0f, 1.0f, nudge);
        feelRandomPitch = juce::jlimit (0.0f, 1.0f, randomPitch);
        feelTighten = juce::jlimit (0.0f, 1.0f, tighten);

        player.setFeel (feelChance, feelNudge, feelRandomPitch, feelTighten);
        sendChangeMessage();
    }

    void AppState::roll()
    {
        if (sliceManager.getNumSlices() <= 0)
        {
            setStatus ("Slice a source before rolling a phrase.");
            sendChangeMessage();
            return;
        }

        juce::Random random;
        const auto seed = (uint64_t) ((juce::int64) random.nextInt (1000000) * 1000
                                       + random.nextInt (1000) + 1);

        params.seed = seed;
        params.stepsPerBar = stepsPerBar;
        params.bars = bars;

        PhraseGenerator::roll (pattern, params, sliceManager.getNumSlices(), seed);
        publishToPlayer();
        capturePatternUndo();

        int locked = 0;

        for (const auto& step : pattern.steps)
            if (step.locked)
                ++locked;

        setStatus ("Rolled a new groove" + (locked > 0 ? " (kept " + juce::String (locked)
                                                          + " locked steps)."
                                                       : juce::String (".")));
        sendChangeMessage();
    }

    void AppState::splitSelectedSlice()
    {
        if (selectedSlice < 0 || currentSource == nullptr)
        {
            setStatus ("Select a slice to split.");
            sendChangeMessage();
            return;
        }

        const auto newIndex = sliceManager.splitSlice (selectedSlice, *currentSource);

        if (newIndex < 0)
        {
            setStatus ("Slice is too short to split.");
            sendChangeMessage();
            return;
        }

        selectedSlice = newIndex;
        publishToPlayer();
        setStatus ("Split slice into two.");
        sendChangeMessage();
    }

    void AppState::addManualSlice (int startSample, int endSample)
    {
        if (currentSource == nullptr)
            return;

        const auto minimum = (int) (kMinSliceSeconds * engineSampleRate);

        startSample = juce::jlimit (0, currentSource->getNumSamples() - 1, startSample);
        endSample = juce::jlimit (startSample + 1, currentSource->getNumSamples(), endSample);

        if (endSample - startSample < minimum)
        {
            setStatus ("Slice is too short. Drag a longer region.");
            sendChangeMessage();
            return;
        }

        Slice slice;
        slice.startSample = startSample;
        slice.endSample = endSample;
        slice.pitch = PitchDetector::estimateSource (*currentSource, startSample,
                                                      endSample - startSample);
        slice.tag = slice.pitch.isTonal() ? slice.pitch.noteName() : juce::String();

        sliceManager.addSlice (slice);
        selectedSlice = sliceManager.getNumSlices() - 1;

        clampPatternToSliceBank();
        publishToPlayer();

        setStatus ("Added slice " + juce::String (sliceManager.getNumSlices()) + ".");
        sendChangeMessage();
    }

    void AppState::setSelectedStep (int index)
    {
        selectedStep = juce::jlimit (0, juce::jmax (0, pattern.getNumSteps() - 1), index);
        sendChangeMessage();
    }

    void AppState::analyseSlices()
    {
        const auto analysed = sliceManager.analysePitch (false);
        player.setSliceBank (currentSource, sliceManager.getSlices());

        setStatus ("Analysed pitch on " + juce::String (analysed) + " slices.");
        sendChangeMessage();
    }

    void AppState::generate (uint64_t seed)
    {
        if (seed != 0)
            params.seed = seed;

        params.stepsPerBar = stepsPerBar;
        params.bars = bars;
        params.clampToLimits();

        pattern = PhraseGenerator::generate (params, sliceManager.getNumSlices());
        publishToPlayer();
        capturePatternUndo (true);

        setStatus ("Generated " + juce::String (pattern.getNumActive()) + " steps from "
                    + juce::String (pattern.getNumSteps()) + " with seed "
                    + juce::String (pattern.seed) + ".");
        sendChangeMessage();
    }

    void AppState::newSeedAndGenerate()
    {
        juce::Random random;
        const auto seed = (uint64_t) ((juce::int64) random.nextInt (1000000) * 1000
                                       + random.nextInt (1000) + 1);

        generate (seed);
    }

    void AppState::mutate()
    {
        if (pattern.getNumActive() == 0)
        {
            setStatus ("Nothing to mutate yet. Generate a phrase first.");
            sendChangeMessage();
            return;
        }

        PhraseGenerator::mutate (pattern, juce::jmax (0.15f, params.mutation), pattern.seed * 6364136223846793005ull + 1442695040888963407ull);
        publishToPlayer();
        capturePatternUndo();

        setStatus ("Mutated the current phrase.");
        sendChangeMessage();
    }

    void AppState::patternEdited()
    {
        pattern.params.stepsPerBar = stepsPerBar;
        pattern.params.bars = bars;
        pattern.seed = params.seed;
        params.seed = pattern.seed;

        clampPatternToSliceBank();
        publishToPlayer();
        capturePatternUndo (true);
        sendChangeMessage();
    }

    void AppState::setBars (int newBars)
    {
        bars = juce::jlimit (1, 8, newBars);
        params.bars = bars;
        pattern.bars = bars;
        pattern.stepsPerBar = stepsPerBar;
        pattern.rebuild();

        generate (0);
    }

    void AppState::setStepsPerBar (int steps)
    {
        stepsPerBar = juce::jlimit (8, 32, steps);
        params.stepsPerBar = stepsPerBar;
        setBars (bars);
    }

    void AppState::clearPattern()
    {
        pattern.clearSteps();
        publishToPlayer();
        capturePatternUndo();
        setStatus ("Pattern cleared.");
        sendChangeMessage();
    }

    void AppState::setScaleRoot (int root)
    {
        params.scaleRoot = juce::jlimit (0, 11, root);
        updateKeyFromScale();

        if (pattern.getNumActive() > 0)
            generate (0);
        else
            sendChangeMessage();
    }

    void AppState::setScaleType (int type)
    {
        params.scaleType = juce::jlimit (0, PhraseGenerator::numScales() - 1, type);
        updateKeyFromScale();

        if (pattern.getNumActive() > 0)
            generate (0);
        else
            sendChangeMessage();
    }

    void AppState::updateKeyFromScale()
    {
        key = TempoKeyDetector::pitchClassName (params.scaleRoot) + " "
                + PhraseGenerator::scaleName (params.scaleType);
    }

    void AppState::capturePatternUndo (bool coalesce)
    {
        const auto now = juce::Time::getMillisecondCounterHiRes();

        if (coalesce && ! patternUndo.empty() && now - lastUndoCaptureMs < 600.0)
        {
            // Keep the snapshot from before the gesture, but remember the newest state.
            lastPatternState = pattern;
            patternRedo.clear();
            lastUndoCaptureMs = now;
            return;
        }

        patternUndo.push_back (lastPatternState);
        patternRedo.clear();
        lastPatternState = pattern;
        lastUndoCaptureMs = now;

        if (patternUndo.size() > 64)
            patternUndo.erase (patternUndo.begin());
    }

    void AppState::undo()
    {
        if (patternUndo.empty())
        {
            setStatus ("Nothing to undo.");
            sendChangeMessage();
            return;
        }

        patternRedo.push_back (pattern);
        pattern = patternUndo.back();
        patternUndo.pop_back();
        lastPatternState = pattern;

        bars = juce::jlimit (1, 8, pattern.bars);
        stepsPerBar = juce::jlimit (8, 32, pattern.stepsPerBar);
        params = pattern.params;

        clampPatternToSliceBank();
        publishToPlayer();
        setStatus ("Undo.");
        sendChangeMessage();
    }

    void AppState::redo()
    {
        if (patternRedo.empty())
        {
            setStatus ("Nothing to redo.");
            sendChangeMessage();
            return;
        }

        patternUndo.push_back (pattern);
        pattern = patternRedo.back();
        patternRedo.pop_back();
        lastPatternState = pattern;

        bars = juce::jlimit (1, 8, pattern.bars);
        stepsPerBar = juce::jlimit (8, 32, pattern.stepsPerBar);
        params = pattern.params;

        clampPatternToSliceBank();
        publishToPlayer();
        setStatus ("Redo.");
        sendChangeMessage();
    }

    void AppState::randomizeAll()
    {
        juce::Random random;

        params.complexity     = random.nextFloat();
        params.randomness     = random.nextFloat();
        params.repetition     = random.nextFloat();
        params.syncopation    = random.nextFloat();
        params.diversity      = random.nextFloat();
        params.density        = random.nextFloat();
        params.pitchVariation = random.nextFloat();
        params.mutation       = random.nextFloat() * 0.35f;

        const auto seed = ((uint64_t) random.nextInt() << 32)
                            | (uint64_t) (uint32_t) random.nextInt();

        generate (seed != 0 ? seed : 1);
        setStatus ("Randomised the generator and rolled a new phrase.");
        sendChangeMessage();
    }

    void AppState::clampPatternToSliceBank()
    {
        const auto count = sliceManager.getNumSlices();

        for (auto& step : pattern.steps)
        {
            if (step.sliceIndex < 0)
                continue;

            if (count <= 0)
            {
                step.sliceIndex = -1;
            }
            else if (step.sliceIndex >= count)
            {
                step.sliceIndex %= count;
            }
        }
    }

    void AppState::play()
    {
        if (! player.hasContent())
        {
            setStatus ("Nothing to play yet. Load audio, slice it, then generate a phrase.");
            sendChangeMessage();
            return;
        }

        player.start();
        sendChangeMessage();
    }

    void AppState::stop()
    {
        player.stop();
        player.resetPosition();
        sendChangeMessage();
    }

    void AppState::togglePlay()
    {
        if (player.isPlaying())
            stop();
        else
            play();
    }

    void AppState::setTempo (double bpm)
    {
        tempo = juce::jlimit (20.0, 300.0, bpm);
        sliceSettings.bpm = tempo;

        transport.setTempo (tempo);
        player.setTempo (tempo);
        sendChangeMessage();
    }

    void AppState::setMasterGainDb (float db)
    {
        masterGain = juce::Decibels::decibelsToGain (juce::jlimit (-60.0f, 6.0f, db), -60.0f);
        player.setMasterGain (masterGain);
        sendChangeMessage();
    }

    void AppState::setTransposeSemitones (int semitones)
    {
        const auto limited = juce::jlimit (-24, 24, semitones);

        if (limited == transposeSemitones)
            return;

        transposeSemitones = limited;
        publishToPlayer();
        sendChangeMessage();
    }

    void AppState::setPitchMode (PitchMode mode)
    {
        if (mode == pitchMode)
            return;

        pitchMode = mode;
        publishToPlayer();

        const auto pending = variantCache.getPendingCount();

        setStatus (mode == PitchMode::preserveDuration
                     ? "Pitch mode: preserve duration (" + juce::String (getRenderedVariantCount())
                         + " rendered, " + juce::String (pending) + " rendering)."
                     : "Pitch mode: varispeed (pitch and duration linked).");
        sendChangeMessage();
    }

    void AppState::setPhraseRate (double rate)
    {
        phraseRate = juce::jlimit (0.25, 4.0, rate);
        player.setPhraseRate (phraseRate);
        setStatus ("Phrase rate: " + juce::String (phraseRate, 2) + "x.");
        sendChangeMessage();
    }

    void AppState::setMonitorInput (bool shouldMonitor)
    {
        monitorInput = shouldMonitor;
        setStatus (monitorInput ? "Input monitoring on." : "Input monitoring off.");
        sendChangeMessage();
    }

    void AppState::setMonitorInputGainDb (float db)
    {
        monitorInputGain = juce::Decibels::decibelsToGain (juce::jlimit (-60.0f, 6.0f, db), -60.0f);
        sendChangeMessage();
    }

    void AppState::setMidiTriggerMode (MidiTriggerMode mode)
    {
        midiTriggerMode = mode;
        setStatus (juce::String ("MIDI trigger: ") + midiTriggerModeName (mode) + ".");
        sendChangeMessage();
    }

    void AppState::handleMidiMessage (const juce::MidiMessage& message) noexcept
    {
        const auto action = MidiControl::decode (message, midiTriggerMode,
                                                 sliceManager.getNumSlices());

        if (action.type == MidiAction::Type::none)
            return;

        midiActivity.fetch_add (1, std::memory_order_relaxed);

        switch (action.type)
        {
            case MidiAction::Type::triggerSlice:
                player.triggerNote (action.sliceIndex, action.velocity * 1.1f, 1.0f);
                break;

            case MidiAction::Type::startPhrase:
                player.setTransposeSemitones (action.transpose);
                if (! player.isPlaying())
                    player.start();
                break;

            case MidiAction::Type::stopPhrase:
                player.stop();
                break;

            default:
                break;
        }
    }

    SliceFx AppState::getSliceFx (int index) const
    {
        if (const auto* slice = sliceManager.getSlice (index))
            return slice->fx;

        return {};
    }

    void AppState::setSliceFx (int index, const SliceFx& fx)
    {
        if (auto* slice = sliceManager.getSlice (index))
        {
            slice->fx = fx;
            publishToPlayer();
            sendChangeMessage();
        }
    }

    void AppState::setSliceBounds (int index, int startSample, int endSample)
    {
        auto* slice = sliceManager.getSlice (index);

        if (slice == nullptr || currentSource == nullptr)
            return;

        const auto minimum = juce::jmax (32, (int) (kMinSliceSeconds * engineSampleRate));
        const auto total = currentSource->getNumSamples();

        startSample = juce::jlimit (0, total - minimum, startSample);
        endSample = juce::jlimit (startSample + minimum, total, endSample);

        slice->startSample = startSample;
        slice->endSample = endSample;

        publishToPlayer();
        sendChangeMessage();
    }

    void AppState::publishToPlayer()
    {
        const auto& bank = sliceManager.getSlices();

        player.setSliceBank (currentSource, bank);
        variantCache.syncTo (currentSource, bank);

        if (pitchMode == PitchMode::preserveDuration && currentSource != nullptr)
            player.setVariants (variantCache.request (pattern, transposeSemitones, pitchMode));
        else
            player.setVariants ({});

        player.setPattern (pattern);
        player.setTempo (tempo);
        player.setPhraseRate (phraseRate);
        player.setMasterGain (masterGain);
        player.setTransposeSemitones (transposeSemitones);
        player.setFeel (feelChance, feelNudge, feelRandomPitch, feelTighten);
        player.setBusA (busA);
        player.setBusB (busB);
    }

    ProjectState AppState::buildProjectState() const
    {
        ProjectState project;
        project.name = projectName;
        project.tempo = tempo;
        project.timeSignature = transport.getTimeSignature();
        project.key = key;
        project.masterGain = masterGain;
        project.transposeSemitones = transposeSemitones;
        project.pitchMode = pitchMode;
        project.phraseRate = phraseRate;
        project.monitorInput = monitorInput;
        project.monitorInputGain = monitorInputGain;
        project.midiTriggerMode = (int) midiTriggerMode;
        project.feelChance = feelChance;
        project.feelNudge = feelNudge;
        project.feelRandomPitch = feelRandomPitch;
        project.feelTighten = feelTighten;
        project.busA = busA;
        project.busB = busB;
        project.sourcePath = sourcePath;
        project.sourceSampleRate = currentSource != nullptr ? currentSource->getSampleRate() : engineSampleRate;
        project.sourceChannels = currentSource != nullptr ? currentSource->getNumChannels() : 2;
        project.slices = sliceManager.getSlices();
        project.pattern = pattern;

        return project;
    }

    void AppState::applyProjectState (const ProjectState& project)
    {
        projectName = project.name;
        tempo = project.tempo;
        key = project.key;
        masterGain = project.masterGain;
        transposeSemitones = project.transposeSemitones;
        pitchMode = project.pitchMode;
        phraseRate = project.phraseRate;
        monitorInput = project.monitorInput;
        monitorInputGain = project.monitorInputGain;
        midiTriggerMode = midiTriggerModeFromInt (project.midiTriggerMode);
        feelChance = project.feelChance;
        feelNudge = project.feelNudge;
        feelRandomPitch = project.feelRandomPitch;
        feelTighten = project.feelTighten;
        busA = project.busA;
        busB = project.busB;
        sourcePath = project.sourcePath;
        pattern = project.pattern;
        params = project.pattern.params;
        stepsPerBar = juce::jlimit (8, 32, pattern.stepsPerBar);
        bars = juce::jlimit (1, 8, pattern.bars);

        transport.setTempo (tempo);

        if (currentSource == nullptr && sourcePath.isNotEmpty())
        {
            juce::String error;
            auto loaded = sources.loadFile (juce::File (sourcePath), error);

            if (loaded != nullptr)
                adoptSource (loaded, false);
        }

        sliceManager.setSource (currentSource, currentSourceIndex);
        sliceManager.replaceSlices (project.slices);
        selectedSlice = sliceManager.getNumSlices() > 0 ? 0 : -1;

        patternUndo.clear();
        patternRedo.clear();
        lastPatternState = pattern;

        publishToPlayer();
        sendChangeMessage();
    }

    bool AppState::saveProject (const juce::File& file, juce::String& error)
    {
        auto project = buildProjectState();

        if (! project.save (file, error))
            return false;

        setStatus ("Saved " + file.getFileName());
        sendChangeMessage();
        return true;
    }

    bool AppState::loadProject (const juce::File& file, juce::String& error)
    {
        ProjectState project;

        if (! project.load (file, error))
            return false;

        applyProjectState (project);
        setStatus ("Opened " + file.getFileName());
        sendChangeMessage();
        return true;
    }

    bool AppState::savePreset (const juce::File& file, juce::String& error)
    {
        if (currentSource == nullptr)
        {
            error = "Load audio before saving a preset.";
            return false;
        }

        auto project = buildProjectState();

        if (! PresetManager::save (project, currentSource, file, error))
            return false;

        setStatus ("Saved preset " + file.getFileName() + " (audio embedded).");
        sendChangeMessage();
        return true;
    }

    bool AppState::loadPreset (const juce::File& file, juce::String& error)
    {
        ProjectState project;
        AudioSource::Ptr source;

        if (! PresetManager::load (file, project, source, engineSampleRate, error))
            return false;

        if (source != nullptr)
            adoptSource (source, true);
        else
            resetSessionForSource();

        applyProjectState (project);
        setStatus ("Loaded preset " + file.getFileName());
        sendChangeMessage();
        return true;
    }

    int AppState::getProjectRootPitchClass() const
    {
        const auto token = key.trim().toUpperCase()
                              .upToFirstOccurrenceOf (" ", false, false)
                              .trim();

        static const char* sharpNames[] { "C", "C#", "D", "D#", "E", "F",
                                          "F#", "G", "G#", "A", "A#", "B" };
        static const char* flatNames[]  { "DB", "EB", "GB", "AB", "BB" };
        static const int flatClasses[]  { 1, 3, 6, 8, 10 };

        for (int i = 0; i < 12; ++i)
            if (token == sharpNames[i])
                return i;

        for (int i = 0; i < 5; ++i)
            if (token == flatNames[i])
                return flatClasses[i];

        return 0;
    }

    bool AppState::isProjectMinor() const
    {
        return key.containsIgnoreCase ("min");
    }

    bool AppState::addLayerFile (const juce::File& file, juce::String& error, int preferredSlot)
    {
        auto slot = -1;

        if (juce::isPositiveAndBelow (preferredSlot, LayerStack::maxLayers)
             && layerStack.getLayer (preferredSlot).isEmpty())
        {
            slot = preferredSlot;
        }
        else
        {
            for (int i = 0; i < LayerStack::maxLayers; ++i)
            {
                if (layerStack.getLayer (i).isEmpty())
                {
                    slot = i;
                    break;
                }
            }
        }

        if (slot < 0)
        {
            error = "All four layer slots are full. Remove a loop first.";
            return false;
        }

        auto source = sources.loadFile (file, error);

        if (source == nullptr)
            return false;

        if (! layerStack.addSource (source, slot, error))
            return false;

        const auto& layer = layerStack.getLayer (slot);
        juce::StringArray details;

        details.add (layer.tempo.valid ? layer.tempo.toString() : juce::String ("NO TEMPO"));
        details.add (layer.key.valid ? layer.key.toString() : juce::String ("NO KEY"));

        setStatus ("Layer " + juce::String (slot + 1) + ": " + source->getName()
                    + "  |  " + details.joinIntoString ("  |  "));
        sendChangeMessage();
        return true;
    }

    void AppState::autoMatchLayers()
    {
        if (layerStack.isEmpty())
        {
            setStatus ("Load a loop into the layer stack first.");
            sendChangeMessage();
            return;
        }

        layerStack.autoMatchAll (tempo, getProjectRootPitchClass());

        setStatus ("Auto-matched " + juce::String (layerStack.getNumActive())
                    + " layers to " + juce::String (tempo, 1) + " BPM / "
                    + (isProjectMinor() ? "MINOR" : "MAJOR"));
        sendChangeMessage();
    }

    bool AppState::mixLayersToSource (juce::String& error)
    {
        auto mix = layerStack.renderSource ("Layer Mix", engineSampleRate);

        if (mix == nullptr)
        {
            error = "Add at least one unmuted layer before mixing.";
            return false;
        }

        sources.addSource (mix);
        adoptSource (mix, true);
        sourcePath.clear();
        projectName = "Layer Mix";

        sliceSettings.bpm = tempo;
        sliceCurrent (sliceSettings);

        if (pattern.getNumActive() == 0)
            generate (0);

        setStatus ("Mixed " + juce::String (layerStack.getNumActive()) + " layers into the source: "
                    + juce::String (mix->getLengthSeconds(), 2) + " s.");
        sendChangeMessage();
        return true;
    }

    bool AppState::renderDragFile (juce::File& file, juce::String& error)
    {
        error.clear();

        if (currentSource == nullptr || pattern.getNumActive() == 0)
        {
            error = "Load audio and generate a phrase before dragging.";
            return false;
        }

        auto directory = juce::File::getSpecialLocation (juce::File::tempDirectory)
                             .getChildFile ("PHRAZ3 Drag");
        directory.createDirectory();

        file = AudioRenderer::makeUniqueFile (
            directory, AudioRenderer::buildFileName ("ACNA_PHRAZ3", tempo, "DRAG", 1, 1));

        AudioRenderer::Options options;
        options.sampleRate = engineSampleRate;
        options.bpm = tempo;
        options.bitDepth = 24;
        options.normalise = true;
        options.tailSeconds = 0.30;
        options.masterGain = masterGain;
        options.transposeSemitones = transposeSemitones;
        options.pitchMode = pitchMode;
        options.phraseRate = phraseRate;

        const auto result = AudioRenderer::renderToFile (currentSource, sliceManager.getSlices(),
                                                         pattern, file, options);

        if (! result.ok)
        {
            error = result.error;
            return false;
        }

        return true;
    }

    void AppState::setStatus (const juce::String& message)
    {
        status = message;
    }
}
