#include "views/SourceView.h"

namespace phraz3
{
    class SourceView::SourceListModel : public juce::ListBoxModel
    {
    public:
        explicit SourceListModel (AppState& stateIn) : state (stateIn) {}

        int getNumRows() override
        {
            return state.sources.getNumSources();
        }

        void paintListBoxItem (int row, juce::Graphics& g, int width, int height,
                               bool rowIsSelected) override
        {
            auto source = state.sources.getSource (row);

            if (source == nullptr)
                return;

            const auto current = row == state.getSourceIndex();

            if (current)
            {
                g.setColour (theme::accent.withAlpha (0.12f));
                g.fillRect (0, 0, width, height);

                g.setColour (theme::accent);
                g.fillRect (0, 0, 2, height);
            }
            else if (rowIsSelected)
            {
                g.setColour (theme::panelRaised);
                g.fillRect (0, 0, width, height);
            }

            g.setColour (current ? theme::accent : theme::text);
            g.setFont (theme::monoFont (11.0f));
            g.drawText (juce::String (row + 1).paddedLeft ('0', 2) + "   " + source->getName(),
                        8, 0, width - 100, height, juce::Justification::centredLeft);

            g.setColour (theme::textDim);
            g.setFont (theme::monoFont (9.0f));
            g.drawText (juce::String (source->getLengthSeconds(), 1) + "s  "
                         + juce::String (source->getNumChannels()) + "ch",
                        width - 92, 0, 84, height, juce::Justification::centredRight);
        }

        void listBoxItemClicked (int row, const juce::MouseEvent&) override
        {
            state.adoptSource (state.sources.getSource (row), true);
        }

    private:
        AppState& state;
    };

    SourceView::SourceView (AppState& stateIn)
        : state (stateIn)
    {
        sourceModel = std::make_unique<SourceListModel> (state);
        sourceList.setModel (sourceModel.get());
        sourceList.setRowHeight (24);
        sourceList.setOutlineThickness (1);
        sourceList.setColour (juce::ListBox::backgroundColourId, theme::panelDeep);
        addAndMakeVisible (sourceList);

        importButton.onClick = [this] { importAudio(); };
        recordButton.onClick = [this] { toggleRecording(); };
        openButton.onClick = [this] { openProject(); };
        saveButton.onClick = [this] { saveProject(); };
        demoButton.onClick = [this] { state.loadDemo(); };

        presetSaveButton.setColour (juce::TextButton::buttonColourId, theme::panelRaised);
        presetSaveButton.setColour (juce::TextButton::textColourOffId, theme::accentCool);
        presetSaveButton.onClick = [this] { savePreset(); };
        addAndMakeVisible (presetSaveButton);

        presetLoadButton.setColour (juce::TextButton::buttonColourId, theme::panelRaised);
        presetLoadButton.setColour (juce::TextButton::textColourOffId, theme::accentCool);
        presetLoadButton.onClick = [this] { loadPreset(); };
        addAndMakeVisible (presetLoadButton);
        recordButton.setColour (juce::TextButton::buttonColourId, theme::danger.withAlpha (0.22f));
        recordButton.setColour (juce::TextButton::textColourOffId, theme::danger);

        for (auto* button : { &importButton, &recordButton, &openButton, &saveButton })
        {
            button->setColour (juce::TextButton::buttonColourId, theme::panelRaised);
            addAndMakeVisible (*button);
        }

        demoButton.setColour (juce::TextButton::buttonColourId, theme::accentCool.withAlpha (0.14f));
        demoButton.setColour (juce::TextButton::textColourOffId, theme::accentCool);
        addAndMakeVisible (demoButton);

        monitorButton.setClickingTogglesState (true);
        monitorButton.setColour (juce::TextButton::buttonColourId, theme::panelRaised);
        monitorButton.setColour (juce::TextButton::buttonOnColourId, theme::accentCool);
        monitorButton.setColour (juce::TextButton::textColourOnId, theme::bg);
        monitorButton.onClick = [this] { state.setMonitorInput (monitorButton.getToggleState()); };
        addAndMakeVisible (monitorButton);

        monitorGain.setSliderStyle (juce::Slider::LinearBar);
        monitorGain.setRange (-60.0, 6.0, 0.5);
        monitorGain.setValue (0.0, juce::dontSendNotification);
        monitorGain.setTextValueSuffix (" dB");
        monitorGain.setColour (juce::Slider::trackColourId, theme::accentCool.withAlpha (0.45f));
        monitorGain.setColour (juce::Slider::textBoxTextColourId, theme::text);
        monitorGain.onValueChange = [this]
        {
            state.setMonitorInputGainDb ((float) monitorGain.getValue());
        };
        addAndMakeVisible (monitorGain);

        midiLabel.setText ("MIDI TRIG", juce::dontSendNotification);
        midiLabel.setColour (juce::Label::textColourId, theme::textDim);
        midiLabel.setFont (theme::monoFont (9.0f));
        addAndMakeVisible (midiLabel);

        midiBox.addItem ("SLICES", 1);
        midiBox.addItem ("PHRASE", 2);
        midiBox.setSelectedId (state.getMidiTriggerMode() == MidiTriggerMode::phrase ? 2 : 1,
                               juce::dontSendNotification);
        midiBox.onChange = [this]
        {
            state.setMidiTriggerMode (midiBox.getSelectedId() == 2 ? MidiTriggerMode::phrase
                                                                   : MidiTriggerMode::slices);
        };
        addAndMakeVisible (midiBox);

        recordButton.setColour (juce::TextButton::buttonColourId, theme::danger.withAlpha (0.20f));
        recordButton.setColour (juce::TextButton::textColourOffId, theme::danger);

        waveform.setEmptyMessage ("DROP AUDIO HERE OR PRESS IMPORT");
        waveform.onSliceClicked = [this] (int index) { state.auditionSlice (index); };
        addAndMakeVisible (waveform);
    }

    SourceView::~SourceView() = default;

    void SourceView::refresh()
    {
        sourceList.updateContent();

        if (state.getSourceIndex() >= 0)
            sourceList.selectRow (state.getSourceIndex(), false, true);

        if (waveform.isVisible())
        {
            waveform.setSource (state.getSource());
            waveform.setSlices (state.sliceManager.getSlices());
            waveform.setSelectedSlice (state.getSelectedSlice());
        }

        const auto recording = state.isRecording();
        recordButton.setButtonText (recording ? "STOP REC" : "REC");

        monitorButton.setToggleState (state.isMonitoringInput(), juce::dontSendNotification);

        midiBox.setSelectedId (state.getMidiTriggerMode() == MidiTriggerMode::phrase ? 2 : 1,
                               juce::dontSendNotification);

        const auto activity = state.getMidiActivityCount();

        if (activity != lastMidiActivity)
        {
            lastMidiActivity = activity;
            midiFlash = 18;
        }
        else if (midiFlash > 0)
        {
            --midiFlash;
        }

        repaint();
    }

    void SourceView::paint (juce::Graphics& g)
    {
        g.fillAll (theme::bg);

        auto area = getLocalBounds().reduced (12);
        auto caption = area.removeFromTop (22);

        g.setColour (theme::textDim);
        g.setFont (theme::monoFont (10.0f));
        g.drawText ("SOURCE MATERIAL", caption, juce::Justification::centredLeft);

        g.setColour (theme::textFaint);
        g.drawText ("WAV / AIFF / FLAC / LIVE INPUT", caption, juce::Justification::centredRight);

        auto left = getLocalBounds().reduced (12);
        left.removeFromTop (22);
        left = left.removeFromLeft (276);

        auto footer = left.removeFromBottom (110);
        footer.removeFromTop (34);
        auto meterArea = footer.removeFromTop (8).withTrimmedRight (8);

        g.setColour (theme::panelRaised);
        g.fillRoundedRectangle (meterArea.toFloat(), 3.0f);

        if (state.isRecording())
        {
            const auto level = juce::jlimit (0.0f, 1.0f, state.getRecordLevel());
            auto filled = meterArea.toFloat();
            filled.setWidth (juce::jmax (2.0f, filled.getWidth() * level));

            g.setColour (level > 0.95f ? theme::danger : theme::accent);
            g.fillRoundedRectangle (filled, 3.0f);
        }

        // MIDI activity lamp next to the trigger selector.
        {
            const auto lamp = juce::Rectangle<int> (midiBox.getRight() + 8, midiBox.getY() + 5, 8, 8);
            const auto lit = midiFlash > 0;

            g.setColour (lit ? theme::accentCool : theme::line);
            g.fillEllipse (lamp.toFloat());

            if (lit)
            {
                g.setColour (theme::accentCool.withAlpha (0.35f));
                g.fillEllipse (lamp.toFloat().expanded (3.0f));
                g.setColour (theme::accentCool);
                g.fillEllipse (lamp.toFloat());
            }
        }

        if (dragActive)
        {
            g.setColour (theme::accent.withAlpha (0.08f));
            g.fillRoundedRectangle (waveform.getBounds().toFloat(), 8.0f);

            g.setColour (theme::accent);
            g.drawRoundedRectangle (waveform.getBounds().toFloat().reduced (1.0f), 8.0f, 1.5f);
        }

        footer.removeFromTop (8);

        g.setColour (theme::textDim);
        g.setFont (theme::monoFont (9.5f));
        g.drawFittedText ("RECORDING CAPTURES THE SELECTED INPUT. "
                          "PRE-ROLL, LOOP CAPTURE AND INTERNAL RESAMPLING ARRIVE IN V1.1.",
                          footer, juce::Justification::topLeft, 4);
    }

    void SourceView::resized()
    {
        auto area = getLocalBounds().reduced (12);
        area.removeFromTop (22);

        auto left = area.removeFromLeft (276);
        area.removeFromLeft (12);

        auto buttonsRow = left.removeFromTop (28);
        const auto buttonWidth = (buttonsRow.getWidth() - 8) / 2;

        importButton.setBounds (buttonsRow.removeFromLeft (buttonWidth));
        buttonsRow.removeFromLeft (8);
        recordButton.setBounds (buttonsRow.removeFromLeft (buttonWidth));

        left.removeFromTop (8);
        buttonsRow = left.removeFromTop (26);

        openButton.setBounds (buttonsRow.removeFromLeft (buttonWidth));
        buttonsRow.removeFromLeft (8);
        saveButton.setBounds (buttonsRow.removeFromLeft (buttonWidth));

        left.removeFromTop (8);

        auto presetRow = left.removeFromTop (24);
        presetSaveButton.setBounds (presetRow.removeFromLeft (buttonWidth));
        presetRow.removeFromLeft (8);
        presetLoadButton.setBounds (presetRow.removeFromLeft (buttonWidth));

        left.removeFromTop (8);

        auto monitorRow = left.removeFromTop (24);
        monitorButton.setBounds (monitorRow.removeFromLeft (96));
        monitorRow.removeFromLeft (8);
        monitorGain.setBounds (monitorRow);

        left.removeFromTop (8);

        auto midiRow = left.removeFromTop (34);
        midiLabel.setBounds (midiRow.removeFromTop (12));
        midiBox.setBounds (midiRow.removeFromTop (20).removeFromLeft (110));

        left.removeFromTop (8);

        auto footer = left.removeFromBottom (110);
        left.removeFromBottom (10);
        sourceList.setBounds (left);

        auto demoArea = footer.removeFromTop (28);
        demoArea.removeFromRight (8);
        demoButton.setBounds (demoArea);

        waveform.setBounds (area);
    }

    bool SourceView::isInterestedInFileDrag (const juce::StringArray& files)
    {
        for (const auto& path : files)
        {
            const auto extension = juce::File (path).getFileExtension().toLowerCase();

            if (extension == ".wav" || extension == ".aif" || extension == ".aiff"
                 || extension == ".flac" || extension == ".phraz3")
                return true;
        }

        return false;
    }

    void SourceView::fileDragEnter (const juce::StringArray&, int, int)
    {
        dragActive = true;
        repaint();
    }

    void SourceView::fileDragExit (const juce::StringArray&)
    {
        dragActive = false;
        repaint();
    }

    void SourceView::filesDropped (const juce::StringArray& files, int, int)
    {
        dragActive = false;
        repaint();

        for (const auto& path : files)
        {
            const auto file = juce::File (path);

            if (file.getFileExtension().equalsIgnoreCase (".phraz3"))
            {
                juce::String error;

                if (! state.loadProject (file, error))
                    state.setStatus (error);
            }
            else
            {
                importFile (file);
            }

            break;
        }
    }

    void SourceView::importFile (const juce::File& file)
    {
        juce::String error;

        if (state.loadFile (file, error) == nullptr)
        {
            state.setStatus (error);
            state.sendChangeMessage();
        }
    }

    void SourceView::importAudio()
    {
        fileChooser = std::make_unique<juce::FileChooser> ("Import audio",
                                                          juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                          "*.wav;*.aif;*.aiff;*.flac");

        fileChooser->launchAsync (juce::FileBrowserComponent::openMode
                                   | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& chooser)
                                  {
                                      const auto file = chooser.getResult();

                                      if (file.existsAsFile())
                                          importFile (file);
                                  });
    }

    void SourceView::openProject()
    {
        fileChooser = std::make_unique<juce::FileChooser> ("Open project",
                                                          juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                                                          "*.phraz3");

        fileChooser->launchAsync (juce::FileBrowserComponent::openMode
                                   | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& chooser)
                                  {
                                      const auto file = chooser.getResult();

                                      if (! file.existsAsFile())
                                          return;

                                      juce::String error;

                                      if (! state.loadProject (file, error))
                                          state.setStatus (error);

                                      state.sendChangeMessage();
                                  });
    }

    void SourceView::saveProject()
    {
        fileChooser = std::make_unique<juce::FileChooser> ("Save project",
                                                          juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                                              .getChildFile (state.projectName + ".phraz3"),
                                                          "*.phraz3");

        fileChooser->launchAsync (juce::FileBrowserComponent::saveMode
                                   | juce::FileBrowserComponent::canSelectFiles
                                   | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [this] (const juce::FileChooser& chooser)
                                  {
                                      auto file = chooser.getResult();

                                      if (file == juce::File())
                                          return;

                                      if (! file.hasFileExtension ("phraz3"))
                                          file = file.withFileExtension ("phraz3");

                                      juce::String error;

                                      if (! state.saveProject (file, error))
                                          state.setStatus (error);

                                      state.sendChangeMessage();
                                  });
    }

    void SourceView::toggleRecording()
    {
        if (state.isRecording())
        {
            state.endRecording();
        }
        else if (state.beginRecording())
        {
            state.setStatus ("Recording started. Press STOP REC to finish.");
            state.sendChangeMessage();
        }
    }

    void SourceView::savePreset()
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

    void SourceView::loadPreset()
    {
        fileChooser = std::make_unique<juce::FileChooser> (
            "Load preset",
            juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
            "*.phraz3p");

        fileChooser->launchAsync (juce::FileBrowserComponent::openMode
                                   | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& chooser)
                                  {
                                      const auto file = chooser.getResult();

                                      if (! file.existsAsFile())
                                          return;

                                      juce::String error;

                                      if (! state.loadPreset (file, error))
                                          state.setStatus (error);

                                      state.sendChangeMessage();
                                  });
    }
}
