#include "views/ExportView.h"

#include "export/MidiExporter.h"

namespace phraz3
{
    ExportView::ExportView (AppState& stateIn)
        : state (stateIn)
    {
        bitDepthLabel.setText ("BIT DEPTH", juce::dontSendNotification);
        bitDepthLabel.setColour (juce::Label::textColourId, theme::textDim);
        bitDepthLabel.setFont (theme::monoFont (9.0f));
        addAndMakeVisible (bitDepthLabel);

        bitDepthBox.addItem ("24 bit", 24);
        bitDepthBox.addItem ("16 bit", 16);
        bitDepthBox.addItem ("32 bit float", 32);
        bitDepthBox.setSelectedId (24, juce::dontSendNotification);
        addAndMakeVisible (bitDepthBox);

        normaliseButton.setColour (juce::ToggleButton::textColourId, theme::text);
        normaliseButton.setColour (juce::ToggleButton::tickColourId, theme::accent);
        normaliseButton.setToggleState (true, juce::dontSendNotification);
        addAndMakeVisible (normaliseButton);

        tailLabel.setText ("TAIL", juce::dontSendNotification);
        tailLabel.setColour (juce::Label::textColourId, theme::textDim);
        tailLabel.setFont (theme::monoFont (9.0f));

        tailKnob.setDecimals (2);
        tailKnob.setSuffix ("s");
        tailKnob.setValue (0.3);
        addAndMakeVisible (tailKnob);

        variationsLabel.setText ("COUNT", juce::dontSendNotification);
        variationsLabel.setColour (juce::Label::textColourId, theme::textDim);
        variationsLabel.setFont (theme::monoFont (9.0f));

        variationsKnob.setDecimals (0);
        variationsKnob.setValue (8);
        addAndMakeVisible (variationsKnob);

        prefixLabel.setText ("FILE PREFIX", juce::dontSendNotification);
        prefixLabel.setColour (juce::Label::textColourId, theme::textDim);
        prefixLabel.setFont (theme::monoFont (9.0f));
        addAndMakeVisible (prefixLabel);

        prefixEditor.setFont (theme::monoFont (12.0f));
        prefixEditor.setText ("ACNA_PHRAZ3", juce::dontSendNotification);
        prefixEditor.setInputRestrictions (48, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-");
        addAndMakeVisible (prefixEditor);

        exportButton.onClick = [this] { exportSingle(); };
        exportButton.setColour (juce::TextButton::buttonColourId, theme::accent);
        exportButton.setColour (juce::TextButton::textColourOffId, theme::bg);

        batchButton.onClick = [this] { exportBatch(); };
        batchButton.setColour (juce::TextButton::buttonColourId, theme::panelRaised);

        midiButton.onClick = [this] { exportMidi(); };
        midiButton.setColour (juce::TextButton::buttonColourId, theme::panelRaised);

        dragButton.onClick = [this] { dragOut(); };
        dragButton.setColour (juce::TextButton::buttonColourId, theme::accentCool.withAlpha (0.18f));
        dragButton.setColour (juce::TextButton::textColourOffId, theme::accentCool);

        addAndMakeVisible (exportButton);
        addAndMakeVisible (batchButton);
        addAndMakeVisible (midiButton);
        addAndMakeVisible (dragButton);

        log.setMultiLine (true);
        log.setReadOnly (true);
        log.setFont (theme::monoFont (10.5f));
        log.setColour (juce::TextEditor::backgroundColourId, theme::panelDeep);
        log.setColour (juce::TextEditor::textColourId, theme::textDim);
        log.setScrollbarsShown (true);
        addAndMakeVisible (log);

        appendLog ("Export engine ready. Renders use the same player as live playback.");
    }

    juce::String ExportView::prefix() const
    {
        auto text = prefixEditor.getText().trim();
        return text.isEmpty() ? juce::String ("ACNA_PHRAZ3") : text;
    }

    AudioRenderer::Options ExportView::buildOptions() const
    {
        AudioRenderer::Options options;
        options.sampleRate = state.getSampleRate();
        options.bpm = state.tempo;
        options.bitDepth = juce::jmax (16, bitDepthBox.getSelectedId());
        options.normalise = normaliseButton.getToggleState();
        options.tailSeconds = tailKnob.getValue();
        options.masterGain = state.masterGain;
        options.transposeSemitones = state.transposeSemitones;
        options.pitchMode = state.getPitchMode();
        options.phraseRate = state.getPhraseRate();
        return options;
    }

    void ExportView::appendLog (const juce::String& line, bool error)
    {
        log.setColour (juce::TextEditor::textColourId, error ? theme::danger : theme::textDim);
        log.moveCaretToEnd();
        log.insertTextAtCaret ((error ? "! " : "> ") + line + "\n");
        log.moveCaretToEnd();
    }

    void ExportView::refresh()
    {
        exportButton.setEnabled (state.getSource() != nullptr && state.pattern.getNumActive() > 0);
        batchButton.setEnabled (state.getSource() != nullptr && state.sliceManager.getNumSlices() > 0);
        midiButton.setEnabled (state.pattern.getNumActive() > 0);
        dragButton.setEnabled (state.getSource() != nullptr && state.pattern.getNumActive() > 0);

        repaint();
    }

    void ExportView::exportSingle()
    {
        const auto suggested = AudioRenderer::buildFileName (prefix(), state.tempo, "PHRASE", 1, 1);

        fileChooser = std::make_unique<juce::FileChooser> (
            "Export phrase",
            juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile (suggested),
            "*.wav");

        fileChooser->launchAsync (juce::FileBrowserComponent::saveMode
                                   | juce::FileBrowserComponent::canSelectFiles
                                   | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [this] (const juce::FileChooser& chooser)
                                  {
                                      auto file = chooser.getResult();

                                      if (file == juce::File())
                                          return;

                                      if (! file.hasFileExtension ("wav"))
                                          file = file.withFileExtension ("wav");

                                      juce::MouseCursor::showWaitCursor();

                                      const auto result = AudioRenderer::renderToFile (state.getSource(),
                                                                                       state.sliceManager.getSlices(),
                                                                                       state.pattern, file,
                                                                                       buildOptions());

                                      juce::MouseCursor::hideWaitCursor();

                                      if (result.ok)
                                      {
                                          appendLog ("Wrote " + file.getFileName() + "  ("
                                                      + juce::String (result.durationSeconds, 2) + " s, peak "
                                                      + juce::String (juce::Decibels::gainToDecibels (result.peak), 1)
                                                      + " dBFS)");
                                          state.setStatus ("Exported " + file.getFileName());
                                      }
                                      else
                                      {
                                          appendLog (result.error, true);
                                          state.setStatus (result.error);
                                      }

                                      state.sendChangeMessage();
                                  });
    }

    void ExportView::exportBatch()
    {
        fileChooser = std::make_unique<juce::FileChooser> (
            "Choose a folder for the variation bank",
            juce::File::getSpecialLocation (juce::File::userMusicDirectory),
            juce::String());

        fileChooser->launchAsync (juce::FileBrowserComponent::openMode
                                   | juce::FileBrowserComponent::canSelectDirectories,
                                  [this] (const juce::FileChooser& chooser)
                                  {
                                      auto directory = chooser.getResult();

                                      if (directory == juce::File())
                                          return;

                                      if (! directory.isDirectory())
                                          directory = directory.getParentDirectory();

                                      auto options = buildOptions();
                                      const auto count = juce::jlimit (1, 64, (int) variationsKnob.getValue());
                                      const auto numSlices = state.sliceManager.getNumSlices();

                                      if (numSlices <= 0)
                                      {
                                          appendLog ("Slice the source before exporting.", true);
                                          return;
                                      }

                                      auto params = state.params;
                                      params.bars = state.bars;
                                      params.stepsPerBar = state.stepsPerBar;

                                      juce::MouseCursor::showWaitCursor();

                                      int written = 0;
                                      appendLog ("Rendering " + juce::String (count) + " variations...");

                                      for (int i = 1; i <= count; ++i)
                                      {
                                          params.seed = state.params.seed + (uint64_t) i * 2654435761ull;
                                          const auto pattern = PhraseGenerator::generate (params, numSlices);

                                          const auto file = AudioRenderer::makeUniqueFile (
                                              directory,
                                              AudioRenderer::buildFileName (prefix(), state.tempo,
                                                                            "PHRASE", i, count));

                                          const auto result = AudioRenderer::renderToFile (state.getSource(),
                                                                                           state.sliceManager.getSlices(),
                                                                                           pattern, file, options);

                                          if (result.ok)
                                              ++written;
                                          else
                                              appendLog ("Variation " + juce::String (i) + ": " + result.error, true);
                                      }

                                      juce::MouseCursor::hideWaitCursor();

                                      appendLog ("Exported " + juce::String (written) + " of "
                                                  + juce::String (count) + " variations to "
                                                  + directory.getFullPathName());

                                      state.setStatus ("Exported " + juce::String (written) + " variations.");
                                      state.sendChangeMessage();
                                  });
    }

    void ExportView::exportMidi()
    {
        const auto suggested = prefix() + "_" + juce::String (juce::roundToInt (state.tempo)) + "BPM.mid";

        fileChooser = std::make_unique<juce::FileChooser> (
            "Export MIDI",
            juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile (suggested),
            "*.mid");

        fileChooser->launchAsync (juce::FileBrowserComponent::saveMode
                                   | juce::FileBrowserComponent::canSelectFiles
                                   | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [this] (const juce::FileChooser& chooser)
                                  {
                                      auto file = chooser.getResult();

                                      if (file == juce::File())
                                          return;

                                      if (! file.hasFileExtension ("mid"))
                                          file = file.withFileExtension ("mid");

                                      MidiExporter::Options options;
                                      options.bpm = state.tempo;
                                      options.transposeSemitones = state.transposeSemitones;
                                      options.phraseRate = state.getPhraseRate();

                                      juce::String error;

                                      if (MidiExporter::exportToFile (state.pattern,
                                                                      state.sliceManager.getSlices(),
                                                                      file, options, error))
                                      {
                                          appendLog ("Wrote MIDI " + file.getFileName() + "  ("
                                                      + juce::String (MidiExporter::countNotes (state.pattern))
                                                      + " notes)");
                                          state.setStatus ("Exported " + file.getFileName());
                                      }
                                      else
                                      {
                                          appendLog (error, true);
                                          state.setStatus (error);
                                      }

                                      state.sendChangeMessage();
                                  });
    }

    void ExportView::dragOut()
    {
        if (state.getSource() == nullptr || state.pattern.getNumActive() == 0)
        {
            appendLog ("Load audio and generate a phrase before dragging.", true);
            return;
        }

        auto directory = juce::File::getSpecialLocation (juce::File::tempDirectory)
                             .getChildFile ("PHRAZ3 Drag");
        directory.createDirectory();

        const auto file = AudioRenderer::makeUniqueFile (
            directory, AudioRenderer::buildFileName (prefix(), state.tempo, "DRAG", 1, 1));

        auto options = buildOptions();
        const auto result = AudioRenderer::renderToFile (state.getSource(),
                                                          state.sliceManager.getSlices(),
                                                          state.pattern, file, options);

        if (! result.ok)
        {
            appendLog (result.error, true);
            state.setStatus (result.error);
            return;
        }

        juce::StringArray files;
        files.add (file.getFullPathName());

        juce::DragAndDropContainer::performExternalDragDropOfFiles (files, false, this);

        appendLog ("Dragging " + file.getFileName() + " to the DAW.");
        state.setStatus ("Dragging " + file.getFileName());
        state.sendChangeMessage();
    }

    void ExportView::paint (juce::Graphics& g)
    {
        g.fillAll (theme::bg);

        auto area = getLocalBounds().reduced (12);
        auto caption = area.removeFromTop (22);

        g.setColour (theme::textDim);
        g.setFont (theme::monoFont (10.0f));
        g.drawText ("EXPORT & VARIATION BANK", caption, juce::Justification::centredLeft);

        g.setColour (theme::textFaint);
        g.drawText ("WAV / 16 - 24 - 32F", caption, juce::Justification::centredRight);

        auto summary = area.removeFromTop (54);
        theme::drawPanel (g, summary, "CURRENT PHRASE");

        const auto text = juce::String (juce::roundToInt (state.tempo)) + " BPM   |   "
                           + juce::String (state.bars) + " BARS   |   "
                           + juce::String (state.pattern.getNumActive()) + " STEPS   |   "
                           + juce::String (state.sliceManager.getNumSlices()) + " SLICES   |   SEED "
                           + juce::String (state.pattern.seed);

        g.setColour (theme::text);
        g.setFont (theme::monoFont (11.0f));
        g.drawText (text, summary.reduced (12, 0).withTrimmedTop (22),
                    juce::Justification::centredLeft);

        area.removeFromTop (10);

        auto optionsArea = area.removeFromTop (96);
        theme::drawPanel (g, optionsArea, "RENDER SETTINGS");
    }

    void ExportView::resized()
    {
        auto area = getLocalBounds().reduced (12);
        area.removeFromTop (22);
        area.removeFromTop (54);
        area.removeFromTop (10);

        auto options = area.removeFromTop (96);

        auto row = options.reduced (12);
        row.removeFromTop (18);

        auto bitArea = row.removeFromLeft (110);
        bitDepthLabel.setBounds (bitArea.removeFromTop (12));
        bitDepthBox.setBounds (bitArea.removeFromTop (24));

        row.removeFromLeft (16);
        normaliseButton.setBounds (row.removeFromLeft (110).withSizeKeepingCentre (110, 24));

        row.removeFromLeft (12);
        auto tailArea = row.removeFromLeft (72);
        tailKnob.setBounds (tailArea.withSizeKeepingCentre (72, 80));

        row.removeFromLeft (8);
        auto countArea = row.removeFromLeft (72);
        variationsKnob.setBounds (countArea.withSizeKeepingCentre (72, 80));

        row.removeFromLeft (16);
        auto prefixArea = row.removeFromLeft (juce::jmax (160, row.getWidth() - 8));
        prefixLabel.setBounds (prefixArea.removeFromTop (12));
        prefixEditor.setBounds (prefixArea.removeFromTop (24));

        juce::ignoreUnused (tailLabel, variationsLabel);

        area.removeFromTop (10);

        auto buttons = area.removeFromTop (30);
        exportButton.setBounds (buttons.removeFromLeft (186));
        buttons.removeFromLeft (8);
        batchButton.setBounds (buttons.removeFromLeft (196));
        buttons.removeFromLeft (8);
        midiButton.setBounds (buttons.removeFromLeft (120));
        buttons.removeFromLeft (8);
        dragButton.setBounds (buttons.removeFromLeft (130));

        area.removeFromTop (10);
        log.setBounds (area);
    }
}
