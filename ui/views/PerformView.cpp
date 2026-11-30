#include "views/PerformView.h"

namespace phraz3
{
    PerformView::PerformView (AppState& stateIn)
        : state (stateIn),
          constellation (stateIn),
          sequencer (stateIn),
          keyboard (stateIn)
    {
        waveform.setEmptyMessage ("DROP A LOOP OR USE SOURCE TO IMPORT");
        waveform.onSliceClicked = [this] (int index) { state.auditionSlice (index); };
        waveform.onSliceEdited = [this] (int index, int start, int end)
        {
            state.setSliceBounds (index, start, end);
        };

        constellation.onLoadRequested = [this] (int slot) { loadLayer (slot); };
        constellation.onLayerClicked = [this] (int)
        {
            if (onOpenLayers)
                onOpenLayers();
        };

        addAndMakeVisible (constellation);
        addAndMakeVisible (waveform);
        addAndMakeVisible (sequencer);
        addAndMakeVisible (keyboard);

        // ---- title bar -----------------------------------------------------
        dragButton.setColour (juce::TextButton::buttonColourId, theme::accentCool.withAlpha (0.18f));
        dragButton.setColour (juce::TextButton::textColourOffId, theme::accentCool);
        dragButton.onClick = [this] { dragToDaw(); };
        addAndMakeVisible (dragButton);

        randomizeButton.setColour (juce::TextButton::buttonColourId, theme::accent.withAlpha (0.18f));
        randomizeButton.setColour (juce::TextButton::textColourOffId, theme::accent);
        randomizeButton.onClick = [this] { state.randomizeAll(); };
        addAndMakeVisible (randomizeButton);

        savePresetButton.setColour (juce::TextButton::buttonColourId, theme::panelRaised);
        savePresetButton.setColour (juce::TextButton::textColourOffId, theme::textDim);
        savePresetButton.onClick = [this] { savePreset(); };
        addAndMakeVisible (savePresetButton);

        layersButton.setColour (juce::TextButton::buttonColourId, theme::panelRaised);
        layersButton.setColour (juce::TextButton::textColourOffId, theme::accentViolet);
        layersButton.onClick = [this]
        {
            if (onOpenLayers)
                onOpenLayers();
        };
        addAndMakeVisible (layersButton);

        guideLabel.setText ("GUIDE", juce::dontSendNotification);
        guideLabel.setColour (juce::Label::textColourId, theme::textDim);
        guideLabel.setFont (theme::monoFont (8.5f));
        addAndMakeVisible (guideLabel);

        static const char* rootNames[] { "C", "C#", "D", "D#", "E", "F",
                                         "F#", "G", "G#", "A", "A#", "B" };

        for (int i = 0; i < 12; ++i)
            rootBox.addItem (rootNames[i], i + 1);

        rootBox.setSelectedId (state.params.scaleRoot + 1, juce::dontSendNotification);
        rootBox.onChange = [this]
        {
            if (! updating)
                state.setScaleRoot (rootBox.getSelectedId() - 1);
        };
        addAndMakeVisible (rootBox);

        for (int i = 0; i < PhraseGenerator::numScales(); ++i)
            scaleBox.addItem (PhraseGenerator::scaleName (i), i + 1);

        scaleBox.setSelectedId (state.params.scaleType + 1, juce::dontSendNotification);
        scaleBox.onChange = [this]
        {
            if (! updating)
                state.setScaleType (scaleBox.getSelectedId() - 1);
        };
        addAndMakeVisible (scaleBox);

        // ---- feel rail -----------------------------------------------------
        auto bindFeel = [this] (Knob& knob)
        {
            knob.setDecimals (2);
            knob.onChange = [this] (double)
            {
                if (updating)
                    return;

                state.setFeel ((float) chanceKnob.getValue(),
                               (float) nudgeKnob.getValue(),
                               (float) randomPitchKnob.getValue(),
                               (float) tightenKnob.getValue());
            };

            addAndMakeVisible (knob);
        };

        bindFeel (chanceKnob);
        bindFeel (nudgeKnob);
        bindFeel (randomPitchKnob);
        bindFeel (tightenKnob);

        gainKnob.setDecimals (1);
        gainKnob.onChange = [this] (double value)
        {
            if (! updating)
                state.setMasterGainDb ((float) value);
        };
        addAndMakeVisible (gainKnob);

        transposeKnob.setDecimals (0);
        transposeKnob.onChange = [this] (double value)
        {
            if (! updating)
                state.setTransposeSemitones ((int) value);
        };
        addAndMakeVisible (transposeKnob);

        varispeedButton.setClickingTogglesState (true);
        varispeedButton.setRadioGroupId (0x9a11);
        varispeedButton.setColour (juce::TextButton::buttonOnColourId, theme::accentWarm);
        varispeedButton.onClick = [this] { state.setPitchMode (PitchMode::varispeed); };
        addAndMakeVisible (varispeedButton);

        preserveButton.setClickingTogglesState (true);
        preserveButton.setRadioGroupId (0x9a11);
        preserveButton.setColour (juce::TextButton::buttonOnColourId, theme::accentCool);
        preserveButton.onClick = [this] { state.setPitchMode (PitchMode::preserveDuration); };
        addAndMakeVisible (preserveButton);

        autoMatchButton.setColour (juce::TextButton::buttonColourId, theme::panelRaised);
        autoMatchButton.setColour (juce::TextButton::textColourOffId, theme::accentCool);
        autoMatchButton.onClick = [this] { state.autoMatchLayers(); };
        addAndMakeVisible (autoMatchButton);

        mixButton.setColour (juce::TextButton::buttonColourId, theme::accentViolet.withAlpha (0.18f));
        mixButton.setColour (juce::TextButton::textColourOffId, theme::accentViolet);
        mixButton.onClick = [this]
        {
            juce::String error;

            if (! state.mixLayersToSource (error))
            {
                state.setStatus (error);
                state.sendChangeMessage();
            }
        };
        addAndMakeVisible (mixButton);

        // ---- bottom deck tabs ---------------------------------------------
        auto setupPage = [this] (juce::TextButton& button, Page page)
        {
            button.setClickingTogglesState (true);
            button.setRadioGroupId (0x9b22);
            button.setColour (juce::TextButton::buttonColourId, theme::panelRaised);
            button.setColour (juce::TextButton::buttonOnColourId, theme::accent);
            button.setColour (juce::TextButton::textColourOnId, theme::bg);
            button.setColour (juce::TextButton::textColourOffId, theme::textDim);
            button.onClick = [this, page] { showPage (page); };
            addAndMakeVisible (button);
        };

        setupPage (pageSequenceButton, Page::sequence);
        setupPage (pageGenerateButton, Page::generate);
        setupPage (pageKeyboardButton, Page::keyboard);
        setupPage (pageEffectsButton, Page::effects);

        undoButton.setColour (juce::TextButton::buttonColourId, theme::panelRaised);
        undoButton.setColour (juce::TextButton::textColourOffId, theme::textDim);
        undoButton.onClick = [this] { state.undo(); };
        addAndMakeVisible (undoButton);

        redoButton.setColour (juce::TextButton::buttonColourId, theme::panelRaised);
        redoButton.setColour (juce::TextButton::textColourOffId, theme::textDim);
        redoButton.onClick = [this] { state.redo(); };
        addAndMakeVisible (redoButton);

        // ---- sequence page ------------------------------------------------
        generateButton.onClick = [this] { state.generate (0); };
        generateButton.setColour (juce::TextButton::buttonColourId, theme::accent);
        generateButton.setColour (juce::TextButton::textColourOffId, theme::bg);

        rollButton.onClick = [this] { state.roll(); };
        rollButton.setColour (juce::TextButton::buttonColourId, theme::accentCool.withAlpha (0.18f));
        rollButton.setColour (juce::TextButton::textColourOffId, theme::accentCool);

        newSeedButton.onClick = [this] { state.newSeedAndGenerate(); };
        mutateButton.onClick = [this] { state.mutate(); };
        clearButton.onClick = [this] { state.clearPattern(); };

        for (auto* button : { &newSeedButton, &mutateButton, &clearButton })
            button->setColour (juce::TextButton::buttonColourId, theme::panelRaised);

        for (auto* button : { &generateButton, &rollButton, &newSeedButton,
                              &mutateButton, &clearButton })
            addAndMakeVisible (*button);

        for (auto* label : { &barsLabel, &stepsLabel, &rateLabel })
        {
            label->setColour (juce::Label::textColourId, theme::textDim);
            label->setFont (theme::monoFont (8.5f));
            addAndMakeVisible (*label);
        }

        barsLabel.setText ("BARS", juce::dontSendNotification);
        stepsLabel.setText ("STEPS", juce::dontSendNotification);
        rateLabel.setText ("RATE", juce::dontSendNotification);

        for (int bars : { 1, 2, 4, 8 })
            barsBox.addItem (juce::String (bars), bars);

        barsBox.setSelectedId (state.bars, juce::dontSendNotification);
        barsBox.onChange = [this]
        {
            if (! updating)
                state.setBars (barsBox.getSelectedId());
        };
        addAndMakeVisible (barsBox);

        stepsBox.addItem ("16", 16);
        stepsBox.addItem ("32", 32);
        stepsBox.setSelectedId (state.stepsPerBar == 32 ? 32 : 16, juce::dontSendNotification);
        stepsBox.onChange = [this]
        {
            if (! updating)
                state.setStepsPerBar (stepsBox.getSelectedId());
        };
        addAndMakeVisible (stepsBox);

        rateBox.addItem ("1/2", 1);
        rateBox.addItem ("1", 2);
        rateBox.addItem ("3/2", 3);
        rateBox.addItem ("2", 4);
        rateBox.onChange = [this]
        {
            if (updating)
                return;

            static const double rates[] { 0.5, 1.0, 1.5, 2.0 };
            state.setPhraseRate (rates[juce::jlimit (0, 3, rateBox.getSelectedId() - 1)]);
        };
        addAndMakeVisible (rateBox);

        // ---- generate page ------------------------------------------------
        auto bindGenerationKnob = [this] (Knob& knob, float GenerationParams::*member)
        {
            knob.setValue (state.params.*member, juce::dontSendNotification);
            knob.onChange = [this, &knob, member] (double value)
            {
                if (updating)
                    return;

                state.params.*member = (float) value;
                regenerate();
            };

            addAndMakeVisible (knob);
        };

        bindGenerationKnob (complexityKnob, &GenerationParams::complexity);
        bindGenerationKnob (randomnessKnob, &GenerationParams::randomness);
        bindGenerationKnob (repetitionKnob, &GenerationParams::repetition);
        bindGenerationKnob (syncopationKnob, &GenerationParams::syncopation);
        bindGenerationKnob (diversityKnob, &GenerationParams::diversity);
        bindGenerationKnob (densityKnob, &GenerationParams::density);
        bindGenerationKnob (pitchVarKnob, &GenerationParams::pitchVariation);
        bindGenerationKnob (mutationKnob, &GenerationParams::mutation);

        seedLabel.setText ("SEED", juce::dontSendNotification);
        seedLabel.setColour (juce::Label::textColourId, theme::textDim);
        seedLabel.setFont (theme::monoFont (8.5f));
        addAndMakeVisible (seedLabel);

        seedEditor.setFont (theme::monoFont (11.0f));
        seedEditor.setInputRestrictions (12, "0123456789");
        seedEditor.setText (juce::String (state.params.seed), juce::dontSendNotification);
        seedEditor.onReturnKey = [this] { applySeedFromEditor(); };
        seedEditor.onFocusLost = [this] { applySeedFromEditor(); };
        addAndMakeVisible (seedEditor);

        // ---- effects page -------------------------------------------------
        auto setupBusKnob = [this] (Knob& knob, int decimals, std::function<void()> apply)
        {
            knob.setDecimals (decimals);
            knob.onChange = [this, apply = std::move (apply)] (double)
            {
                if (! updating)
                    apply();
            };
            addAndMakeVisible (knob);
        };

        busACutoffKnob.setSkewFactorFromMidPoint (1200.0);
        setupBusKnob (busACutoffKnob, 0, [this] { applyBusA(); });
        setupBusKnob (busAResonanceKnob, 2, [this] { applyBusA(); });
        setupBusKnob (busADriveKnob, 2, [this] { applyBusA(); });
        setupBusKnob (busALevelKnob, 2, [this] { applyBusA(); });
        setupBusKnob (busBDelayKnob, 2, [this] { applyBusB(); });
        setupBusKnob (busBFeedbackKnob, 2, [this] { applyBusB(); });
        setupBusKnob (busBReverbKnob, 2, [this] { applyBusB(); });
        setupBusKnob (busBLevelKnob, 2, [this] { applyBusB(); });

        auto setupBusToggle = [this] (juce::TextButton& button, juce::Colour colour)
        {
            button.setClickingTogglesState (true);
            button.setColour (juce::TextButton::buttonColourId, theme::panelRaised);
            button.setColour (juce::TextButton::buttonOnColourId, colour.withAlpha (0.30f));
            button.setColour (juce::TextButton::textColourOnId, colour);
            button.setColour (juce::TextButton::textColourOffId, theme::textDim);
            addAndMakeVisible (button);
        };

        setupBusToggle (busAButton, theme::accent);
        setupBusToggle (busBButton, theme::accentCool);

        busAButton.onClick = [this]
        {
            auto settings = state.getBusA();
            settings.enabled = busAButton.getToggleState();
            state.setBusA (settings);
        };

        busBButton.onClick = [this]
        {
            auto settings = state.getBusB();
            settings.enabled = busBButton.getToggleState();
            state.setBusB (settings);
        };

        showPage (Page::sequence);
        refresh();
    }

    PerformView::~PerformView() = default;

    void PerformView::showPageByName (const juce::String& name)
    {
        const auto page = name.trim().toLowerCase();

        if (page == "generate")      showPage (Page::generate);
        else if (page == "keyboard") showPage (Page::keyboard);
        else if (page == "effects")  showPage (Page::effects);
        else                         showPage (Page::sequence);
    }

    void PerformView::showPage (Page page)
    {
        currentPage = page;

        pageSequenceButton.setToggleState (page == Page::sequence, juce::dontSendNotification);
        pageGenerateButton.setToggleState (page == Page::generate, juce::dontSendNotification);
        pageKeyboardButton.setToggleState (page == Page::keyboard, juce::dontSendNotification);
        pageEffectsButton.setToggleState (page == Page::effects, juce::dontSendNotification);

        sequencer.setVisible (page == Page::sequence);

        const auto sequence = page == Page::sequence;

        for (auto* component : { (juce::Component*) &generateButton, (juce::Component*) &rollButton,
                                 (juce::Component*) &newSeedButton, (juce::Component*) &mutateButton,
                                 (juce::Component*) &clearButton, (juce::Component*) &barsLabel,
                                 (juce::Component*) &stepsLabel, (juce::Component*) &rateLabel,
                                 (juce::Component*) &barsBox, (juce::Component*) &stepsBox,
                                 (juce::Component*) &rateBox })
            component->setVisible (sequence);

        const auto generatePage = page == Page::generate;

        for (auto* knob : { &complexityKnob, &randomnessKnob, &repetitionKnob, &syncopationKnob,
                            &diversityKnob, &densityKnob, &pitchVarKnob, &mutationKnob })
            knob->setVisible (generatePage);

        seedLabel.setVisible (generatePage);
        seedEditor.setVisible (generatePage);

        keyboard.setVisible (page == Page::keyboard);

        const auto effects = page == Page::effects;
        busAButton.setVisible (effects);
        busBButton.setVisible (effects);

        for (auto* knob : { &busACutoffKnob, &busAResonanceKnob, &busADriveKnob, &busALevelKnob,
                            &busBDelayKnob, &busBFeedbackKnob, &busBReverbKnob, &busBLevelKnob })
            knob->setVisible (effects);

        repaint();
    }

    void PerformView::regenerate()
    {
        state.generate (0);
    }

    void PerformView::applySeedFromEditor()
    {
        const auto text = seedEditor.getText().trim();
        const auto seed = (uint64_t) text.getLargeIntValue();

        if (seed == 0 || seed == state.params.seed)
            return;

        state.generate (seed);
    }

    void PerformView::loadLayer (int slot)
    {
        fileChooser = std::make_unique<juce::FileChooser> (
            "Load loop into layer " + juce::String (slot + 1),
            juce::File::getSpecialLocation (juce::File::userMusicDirectory),
            "*.wav;*.aif;*.aiff;*.flac");

        fileChooser->launchAsync (juce::FileBrowserComponent::openMode
                                   | juce::FileBrowserComponent::canSelectFiles,
                                  [this, slot] (const juce::FileChooser& chooser)
                                  {
                                      const auto file = chooser.getResult();

                                      if (! file.existsAsFile())
                                          return;

                                      juce::String error;

                                      if (! state.addLayerFile (file, error, slot))
                                      {
                                          state.setStatus (error);
                                          state.sendChangeMessage();
                                      }
                                  });
    }

    void PerformView::dragToDaw()
    {
        juce::File file;
        juce::String error;

        if (! state.renderDragFile (file, error))
        {
            state.setStatus (error);
            state.sendChangeMessage();
            return;
        }

        juce::StringArray files;
        files.add (file.getFullPathName());

        juce::DragAndDropContainer::performExternalDragDropOfFiles (files, false, this);

        state.setStatus ("Dragging " + file.getFileName() + " to the DAW.");
        state.sendChangeMessage();
    }

    void PerformView::savePreset()
    {
        fileChooser = std::make_unique<juce::FileChooser> (
            "Save preset (with audio)",
            juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                .getChildFile (state.projectName + ".phraz3p"),
            "*.phraz3p");

        fileChooser->launchAsync (juce::FileBrowserComponent::saveMode
                                   | juce::FileBrowserComponent::canSelectFiles
                                   | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [this] (const juce::FileChooser& chooser)
                                  {
                                      auto file = chooser.getResult();

                                      if (file == juce::File())
                                          return;

                                      if (! file.hasFileExtension ("phraz3p"))
                                          file = file.withFileExtension ("phraz3p");

                                      juce::String error;

                                      if (! state.savePreset (file, error))
                                          state.setStatus (error);

                                      state.sendChangeMessage();
                                  });
    }

    void PerformView::applyBusA()
    {
        auto settings = state.getBusA();
        settings.cutoffHz = (float) busACutoffKnob.getValue();
        settings.resonance = (float) busAResonanceKnob.getValue();
        settings.drive = (float) busADriveKnob.getValue();
        settings.level = (float) busALevelKnob.getValue();
        state.setBusA (settings);
    }

    void PerformView::applyBusB()
    {
        auto settings = state.getBusB();
        settings.delayBeats = (float) busBDelayKnob.getValue();
        settings.feedback = (float) busBFeedbackKnob.getValue();
        settings.reverbMix = (float) busBReverbKnob.getValue();
        settings.level = (float) busBLevelKnob.getValue();
        state.setBusB (settings);
    }

    void PerformView::updateEnabledStates()
    {
        const auto hasSlices = state.sliceManager.getNumSlices() > 0;
        const auto hasSource = state.getSource() != nullptr;
        const auto hasSteps = state.pattern.getNumActive() > 0;

        generateButton.setEnabled (hasSlices);
        rollButton.setEnabled (hasSlices);
        newSeedButton.setEnabled (hasSlices);
        mutateButton.setEnabled (hasSteps);
        clearButton.setEnabled (hasSteps);
        dragButton.setEnabled (hasSource && hasSteps);
        mixButton.setEnabled (state.layerStack.getNumActive() > 0);
        autoMatchButton.setEnabled (state.layerStack.getNumLayers() > 0);
        undoButton.setEnabled (state.canUndo());
        redoButton.setEnabled (state.canRedo());
    }

    void PerformView::refresh()
    {
        updating = true;

        constellation.refresh();

        waveform.setSource (state.getSource());
        waveform.setSlices (state.sliceManager.getSlices());
        waveform.setSelectedSlice (state.getSelectedSlice());

        sequencer.refresh();
        keyboard.refresh();

        rootBox.setSelectedId (state.params.scaleRoot + 1, juce::dontSendNotification);
        scaleBox.setSelectedId (state.params.scaleType + 1, juce::dontSendNotification);

        complexityKnob.setValue (state.params.complexity, juce::dontSendNotification);
        randomnessKnob.setValue (state.params.randomness, juce::dontSendNotification);
        repetitionKnob.setValue (state.params.repetition, juce::dontSendNotification);
        syncopationKnob.setValue (state.params.syncopation, juce::dontSendNotification);
        diversityKnob.setValue (state.params.diversity, juce::dontSendNotification);
        densityKnob.setValue (state.params.density, juce::dontSendNotification);
        pitchVarKnob.setValue (state.params.pitchVariation, juce::dontSendNotification);
        mutationKnob.setValue (state.params.mutation, juce::dontSendNotification);

        chanceKnob.setValue (state.getFeelChance(), juce::dontSendNotification);
        nudgeKnob.setValue (state.getFeelNudge(), juce::dontSendNotification);
        randomPitchKnob.setValue (state.getFeelRandomPitch(), juce::dontSendNotification);
        tightenKnob.setValue (state.getFeelTighten(), juce::dontSendNotification);

        gainKnob.setValue (state.getMasterGainDb(), juce::dontSendNotification);
        transposeKnob.setValue (state.transposeSemitones, juce::dontSendNotification);

        varispeedButton.setToggleState (state.getPitchMode() == PitchMode::varispeed,
                                        juce::dontSendNotification);
        preserveButton.setToggleState (state.getPitchMode() == PitchMode::preserveDuration,
                                       juce::dontSendNotification);

        barsBox.setSelectedId (state.bars, juce::dontSendNotification);
        stepsBox.setSelectedId (state.stepsPerBar == 32 ? 32 : 16, juce::dontSendNotification);

        const auto rate = state.getPhraseRate();
        rateBox.setSelectedId (rate < 0.75 ? 1 : (rate < 1.25 ? 2 : (rate < 1.75 ? 3 : 4)),
                               juce::dontSendNotification);

        if (! seedEditor.hasKeyboardFocus (true))
            seedEditor.setText (juce::String (state.params.seed), juce::dontSendNotification);

        const auto busA = state.getBusA();
        busAButton.setToggleState (busA.enabled, juce::dontSendNotification);
        busACutoffKnob.setValue (busA.cutoffHz, juce::dontSendNotification);
        busAResonanceKnob.setValue (busA.resonance, juce::dontSendNotification);
        busADriveKnob.setValue (busA.drive, juce::dontSendNotification);
        busALevelKnob.setValue (busA.level, juce::dontSendNotification);

        const auto busB = state.getBusB();
        busBButton.setToggleState (busB.enabled, juce::dontSendNotification);
        busBDelayKnob.setValue (busB.delayBeats, juce::dontSendNotification);
        busBFeedbackKnob.setValue (busB.feedback, juce::dontSendNotification);
        busBReverbKnob.setValue (busB.reverbMix, juce::dontSendNotification);
        busBLevelKnob.setValue (busB.level, juce::dontSendNotification);

        pageSequenceButton.setToggleState (currentPage == Page::sequence, juce::dontSendNotification);
        pageGenerateButton.setToggleState (currentPage == Page::generate, juce::dontSendNotification);
        pageKeyboardButton.setToggleState (currentPage == Page::keyboard, juce::dontSendNotification);
        pageEffectsButton.setToggleState (currentPage == Page::effects, juce::dontSendNotification);

        updating = false;

        updateEnabledStates();
        repaint();
    }

    void PerformView::paint (juce::Graphics& g)
    {
        g.fillAll (theme::bg);

        theme::drawPanel (g, rightRailArea, "FEEL / OUTPUT");

        {
            auto info = rightRailArea.reduced (12).removeFromBottom (88);

            g.setColour (theme::textDim);
            g.setFont (theme::monoFont (8.5f));
            g.drawText ("PROJECT", info.removeFromTop (12), juce::Justification::centredLeft);

            g.setColour (theme::text);
            g.setFont (theme::displayFont (11.0f));
            g.drawFittedText (state.projectName, info.removeFromTop (18),
                              juce::Justification::centredLeft, 1);

            info.removeFromTop (4);
            g.setColour (theme::textFaint);
            g.setFont (theme::monoFont (8.0f));
            g.drawFittedText ("DRAG LOOPS ONTO THE ORBITS.\n"
                              "WHEEL A LOADED ORBIT TO TRIM GAIN.\n"
                              "MIX TO SOURCE RENDERS THE STACK.",
                              info, juce::Justification::topLeft, 4);
        }

        if (currentPage == Page::effects)
        {
            theme::drawPanel (g, busAArea, "BUS A  -  FILTER / DRIVE");
            theme::drawPanel (g, busBArea, "BUS B  -  DELAY / REVERB");
        }
    }

    void PerformView::resized()
    {
        auto area = getLocalBounds().reduced (10);

        topBarArea = area.removeFromTop (30);
        area.removeFromTop (8);

        const auto railWidth = juce::jlimit (230, 300, area.getWidth() / 4);
        auto left = area.removeFromLeft (juce::jmax (300, area.getWidth() - railWidth - 8));
        area.removeFromLeft (8);
        rightRailArea = area;

        layoutTitleBar (topBarArea);

        const auto leftHeight = left.getHeight();
        constellation.setBounds (left.removeFromTop (juce::jlimit (140, 224, (int) (leftHeight * 0.34f))));
        left.removeFromTop (8);
        waveform.setBounds (left.removeFromTop (juce::jlimit (88, 132, (int) (leftHeight * 0.21f))));
        left.removeFromTop (8);

        auto tabRow = left.removeFromTop (26);
        const auto tabWidth = 86;
        const auto tabGap = 5;

        for (auto* button : { &pageSequenceButton, &pageGenerateButton,
                              &pageKeyboardButton, &pageEffectsButton })
        {
            button->setBounds (tabRow.removeFromLeft (tabWidth));
            tabRow.removeFromLeft (tabGap);
        }

        redoButton.setBounds (tabRow.removeFromRight (58));
        tabRow.removeFromRight (6);
        undoButton.setBounds (tabRow.removeFromRight (58));

        left.removeFromTop (5);
        pageArea = left;

        layoutSequencePage (pageArea);
        layoutGeneratePage (pageArea);
        layoutEffectsPage (pageArea);
        keyboard.setBounds (pageArea);
        layoutRightRail (rightRailArea);
    }

    void PerformView::layoutTitleBar (juce::Rectangle<int> area)
    {
        auto bar = area;

        dragButton.setBounds (bar.removeFromLeft (138));
        bar.removeFromLeft (8);
        randomizeButton.setBounds (bar.removeFromLeft (116));
        bar.removeFromLeft (8);
        savePresetButton.setBounds (bar.removeFromLeft (116));
        bar.removeFromLeft (8);
        layersButton.setBounds (bar.removeFromLeft (84));

        auto guide = bar.removeFromRight (juce::jmin (250, bar.getWidth()));
        scaleBox.setBounds (guide.removeFromRight (118));
        guide.removeFromRight (6);
        rootBox.setBounds (guide.removeFromRight (56));
        guide.removeFromRight (6);
        guideLabel.setBounds (guide.removeFromRight (46));
    }

    void PerformView::layoutRightRail (juce::Rectangle<int> area)
    {
        auto rail = area.reduced (10);
        rail.removeFromTop (18);

        auto row = rail.removeFromTop (84);
        chanceKnob.setBounds (row.removeFromLeft (row.getWidth() / 2));
        nudgeKnob.setBounds (row);

        rail.removeFromTop (8);

        row = rail.removeFromTop (84);
        randomPitchKnob.setBounds (row.removeFromLeft (row.getWidth() / 2));
        tightenKnob.setBounds (row);

        rail.removeFromTop (10);

        row = rail.removeFromTop (80);
        gainKnob.setBounds (row.removeFromLeft (row.getWidth() / 2));
        transposeKnob.setBounds (row);

        rail.removeFromTop (10);

        row = rail.removeFromTop (24);
        varispeedButton.setBounds (row.removeFromLeft (row.getWidth() / 2 - 3));
        row.removeFromLeft (6);
        preserveButton.setBounds (row);

        rail.removeFromTop (6);

        row = rail.removeFromTop (24);
        autoMatchButton.setBounds (row.removeFromLeft (row.getWidth() / 2 - 3));
        row.removeFromLeft (6);
        mixButton.setBounds (row);
    }

    void PerformView::layoutSequencePage (juce::Rectangle<int> area)
    {
        auto content = area;
        auto controls = content.removeFromBottom (28);
        content.removeFromBottom (4);
        sequencer.setBounds (content);

        auto row = controls;
        generateButton.setBounds (row.removeFromLeft (94));
        row.removeFromLeft (6);
        rollButton.setBounds (row.removeFromLeft (64));
        row.removeFromLeft (6);
        newSeedButton.setBounds (row.removeFromLeft (88));
        row.removeFromLeft (6);
        mutateButton.setBounds (row.removeFromLeft (74));
        row.removeFromLeft (6);
        clearButton.setBounds (row.removeFromLeft (60));

        auto right = row.removeFromRight (juce::jmin (248, row.getWidth()));
        rateBox.setBounds (right.removeFromRight (54));
        right.removeFromRight (4);
        rateLabel.setBounds (right.removeFromRight (30));
        right.removeFromRight (8);
        stepsBox.setBounds (right.removeFromRight (52));
        right.removeFromRight (4);
        stepsLabel.setBounds (right.removeFromRight (34));
        right.removeFromRight (8);
        barsBox.setBounds (right.removeFromRight (48));
        right.removeFromRight (4);
        barsLabel.setBounds (right.removeFromRight (30));
    }

    void PerformView::layoutGeneratePage (juce::Rectangle<int> area)
    {
        auto content = area.reduced (6, 2);
        const auto knobHeight = juce::jmin (82, juce::jmax (60, content.getHeight() - 36));

        auto row = content.removeFromTop (knobHeight);
        const auto width = row.getWidth() / 4;

        for (auto* knob : { &complexityKnob, &randomnessKnob, &repetitionKnob, &syncopationKnob })
            knob->setBounds (row.removeFromLeft (width));

        content.removeFromTop (6);
        row = content.removeFromTop (knobHeight);

        for (auto* knob : { &diversityKnob, &densityKnob, &pitchVarKnob, &mutationKnob })
            knob->setBounds (row.removeFromLeft (width));

        content.removeFromTop (4);

        auto seedRow = content.removeFromTop (30);
        seedLabel.setBounds (seedRow.removeFromLeft (44));
        seedEditor.setBounds (seedRow.removeFromLeft (140));
    }

    void PerformView::layoutEffectsPage (juce::Rectangle<int> area)
    {
        auto content = area.reduced (4, 2);
        busAArea = content.removeFromLeft ((content.getWidth() - 8) / 2);
        content.removeFromLeft (8);
        busBArea = content;

        auto setupBus = [this] (juce::Rectangle<int> busArea, juce::TextButton& toggle,
                                std::array<Knob*, 4> knobs)
        {
            auto inner = busArea.reduced (10);
            inner.removeFromTop (18);
            toggle.setBounds (inner.removeFromTop (24).removeFromLeft (96));
            inner.removeFromTop (6);

            auto row = inner.removeFromTop (juce::jmin (88, inner.getHeight()));
            const auto width = row.getWidth() / 4;

            for (auto* knob : knobs)
                knob->setBounds (row.removeFromLeft (width));
        };

        setupBus (busAArea, busAButton, { &busACutoffKnob, &busAResonanceKnob,
                                           &busADriveKnob, &busALevelKnob });
        setupBus (busBArea, busBButton, { &busBDelayKnob, &busBFeedbackKnob,
                                           &busBReverbKnob, &busBLevelKnob });
    }
}
