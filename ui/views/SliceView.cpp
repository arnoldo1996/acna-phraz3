#include "views/SliceView.h"

namespace phraz3
{
    class SliceView::SliceListModel : public juce::ListBoxModel
    {
    public:
        explicit SliceListModel (AppState& stateIn) : state (stateIn) {}

        int getNumRows() override
        {
            return state.sliceManager.getNumSlices();
        }

        void paintListBoxItem (int row, juce::Graphics& g, int width, int height,
                               bool rowIsSelected) override
        {
            const auto* slice = state.sliceManager.getSlice (row);

            if (slice == nullptr)
                return;

            const auto selected = row == state.getSelectedSlice();

            if (selected)
            {
                g.setColour (theme::accent.withAlpha (0.10f));
                g.fillRect (0, 0, width, height);
            }
            else if (rowIsSelected)
            {
                g.setColour (theme::panelRaised);
                g.fillRect (0, 0, width, height);
            }

            const auto sampleRate = state.getSampleRate();

            g.setColour (selected ? theme::accent : theme::text);
            g.setFont (theme::monoFont (10.5f));
            g.drawText (juce::String (row + 1).paddedLeft ('0', 2), 8, 0, 34, height,
                        juce::Justification::centredLeft);

            g.setColour (theme::textDim);
            g.drawText (juce::String ((double) slice->startSample / sampleRate, 3) + "s",
                        42, 0, 80, height, juce::Justification::centredLeft);

            g.drawText (juce::String (slice->getLengthSeconds (sampleRate) * 1000.0, 0) + "ms",
                        124, 0, 62, height, juce::Justification::centredLeft);

            const auto note = slice->pitch.voiced ? slice->pitch.noteName() : juce::String ("--");

            g.setColour (slice->pitch.isTonal() ? theme::accentCool : theme::textFaint);
            g.drawText (note, 190, 0, 44, height, juce::Justification::centredLeft);

            // Confidence bar.
            auto bar = juce::Rectangle<int> (238, height / 2 - 2,
                                             juce::jmax (10, width - 268), 4);

            g.setColour (theme::line);
            g.fillRect (bar);

            auto filled = bar;
            filled.setWidth ((int) (bar.getWidth() * juce::jlimit (0.0f, 1.0f, slice->pitch.confidence)));

            g.setColour (slice->pitch.isTonal() ? theme::accent : theme::textFaint);
            g.fillRect (filled);

            g.setColour (theme::textDim);
            g.setFont (theme::monoFont (9.0f));
            g.drawText (juce::String (juce::roundToInt (slice->pitch.confidence * 100.0f)) + "%",
                        width - 26, 0, 20, height, juce::Justification::centredRight);
        }

        void listBoxItemClicked (int row, const juce::MouseEvent&) override
        {
            state.auditionSlice (row);
        }

    private:
        AppState& state;
    };

    SliceView::SliceView (AppState& stateIn)
        : state (stateIn)
    {
        modeLabel.setText ("MODE", juce::dontSendNotification);
        modeLabel.setColour (juce::Label::textColourId, theme::textDim);
        modeLabel.setFont (theme::monoFont (9.5f));
        addAndMakeVisible (modeLabel);

        for (int i = 0; i < 8; ++i)
            modeBox.addItem (sliceModeName ((SliceMode) i), i + 1);

        modeBox.setSelectedId ((int) state.sliceMode + 1, juce::dontSendNotification);
        modeBox.onChange = [this] { applySliceMode(); };
        addAndMakeVisible (modeBox);

        gridLabel.setText ("GRID", juce::dontSendNotification);
        gridLabel.setColour (juce::Label::textColourId, theme::textDim);
        gridLabel.setFont (theme::monoFont (9.5f));
        addAndMakeVisible (gridLabel);

        gridBox.addItem ("1/4", 1);
        gridBox.addItem ("1/8", 2);
        gridBox.addItem ("1/8T", 3);
        gridBox.addItem ("1/16", 4);
        gridBox.addItem ("1/16T", 6);
        gridBox.addItem ("1/32", 8);
        gridBox.setSelectedId (4, juce::dontSendNotification);
        addAndMakeVisible (gridBox);

        snapButton.setClickingTogglesState (true);
        snapButton.setToggleState (true, juce::dontSendNotification);
        snapButton.setColour (juce::TextButton::buttonOnColourId, theme::accentCool);
        snapButton.onClick = [this] { applySliceMode(); };
        addAndMakeVisible (snapButton);

        sensitivityKnob.setValue (state.sliceSettings.sensitivity);
        sensitivityKnob.setDecimals (0);
        sensitivityKnob.onChange = [this] (double value)
        {
            state.sliceSettings.sensitivity = (float) value;
        };
        addAndMakeVisible (sensitivityKnob);

        minLengthKnob.setValue (state.sliceSettings.minSliceSeconds);
        minLengthKnob.setSuffix ("s");
        minLengthKnob.setDecimals (2);
        minLengthKnob.onChange = [this] (double value)
        {
            state.sliceSettings.minSliceSeconds = juce::jmax (0.01, value);
        };
        addAndMakeVisible (minLengthKnob);

        fixedCountKnob.setValue (state.sliceSettings.fixedSliceCount, juce::dontSendNotification);
        fixedCountKnob.setDecimals (0);
        fixedCountKnob.onChange = [this] (double value)
        {
            state.sliceSettings.fixedSliceCount = juce::jlimit (2, 64, (int) value);
        };
        addAndMakeVisible (fixedCountKnob);

        sliceButton.onClick = [this] { sliceNow(); };
        sliceButton.setColour (juce::TextButton::buttonColourId, theme::accent.withAlpha (0.85f));
        sliceButton.setColour (juce::TextButton::textColourOffId, theme::bg);

        clearButton.onClick = [this] { state.clearSlices(); };
        analyseButton.onClick = [this] { state.analyseSlices(); };
        auditionButton.onClick = [this] { state.auditionSelectedSlice(); };
        splitButton.onClick = [this] { state.splitSelectedSlice(); };

        for (auto* button : { &clearButton, &analyseButton, &auditionButton })
            button->setColour (juce::TextButton::buttonColourId, theme::panelRaised);

        addAndMakeVisible (sliceButton);
        addAndMakeVisible (clearButton);
        addAndMakeVisible (analyseButton);
        addAndMakeVisible (auditionButton);
        addAndMakeVisible (splitButton);

        waveform.setEmptyMessage ("NO SOURCE - LOAD AUDIO IN THE SOURCE TAB");
        waveform.onSliceClicked = [this] (int index) { state.auditionSlice (index); };
        waveform.onRangeSelected = [this] (double start, double end)
        {
            if (state.sliceMode != SliceMode::manual || state.getSource() == nullptr)
                return;

            const auto numSamples = state.getSource()->getNumSamples();
            auto startSample = (int) (start * numSamples);
            auto endSample = (int) (end * numSamples);

            const auto grid = gridSamples();

            if (snapButton.getToggleState() && grid > 0)
            {
                startSample = (int) std::lround ((double) startSample / (double) grid) * grid;
                endSample = (int) std::lround ((double) endSample / (double) grid) * grid;
            }

            state.addManualSlice (startSample, endSample);
        };

        waveform.onSliceEdited = [this] (int index, int startSample, int endSample)
        {
            state.setSliceBounds (index, startSample, endSample);
        };
        addAndMakeVisible (waveform);

        sliceModel = std::make_unique<SliceListModel> (state);
        sliceList.setModel (sliceModel.get());
        sliceList.setRowHeight (22);
        sliceList.setOutlineThickness (1);
        sliceList.setColour (juce::ListBox::backgroundColourId, theme::panelDeep);
        addAndMakeVisible (sliceList);

        applySliceMode();
    }

    SliceView::~SliceView() = default;

    void SliceView::applySliceMode()
    {
        state.sliceMode = (SliceMode) juce::jlimit (0, 5, modeBox.getSelectedId() - 1);
        state.sliceSettings.mode = state.sliceMode;
        waveform.setRangeSelectionEnabled (state.sliceMode == SliceMode::manual);

        const auto grid = juce::jlimit (1, 8, gridBox.getSelectedId());
        state.sliceSettings.stepsPerBeat = grid;

        waveform.setSnapSamples (snapButton.getToggleState() ? gridSamples() : 0);
    }

    int SliceView::gridSamples() const
    {
        const auto steps = juce::jmax (1, state.sliceSettings.stepsPerBeat);
        return (int) std::lround (state.getSampleRate() * 60.0 / juce::jmax (20.0, state.tempo)
                                   / (double) steps);
    }

    void SliceView::sliceNow()
    {
        applySliceMode();

        state.sliceSettings.sensitivity = (float) sensitivityKnob.getValue();
        state.sliceSettings.minSliceSeconds = minLengthKnob.getValue();
        state.sliceSettings.fixedSliceCount = juce::jlimit (2, 64, (int) fixedCountKnob.getValue());
        state.sliceSettings.bpm = state.tempo;

        state.sliceCurrent (state.sliceSettings);
    }

    void SliceView::refresh()
    {
        waveform.setSnapSamples (snapButton.getToggleState() ? gridSamples() : 0);
        waveform.setSource (state.getSource());
        waveform.setSlices (state.sliceManager.getSlices());
        waveform.setSelectedSlice (state.getSelectedSlice());

        const auto fixedMode = state.sliceMode == SliceMode::fixedCount;
        fixedCountKnob.setEnabled (fixedMode);
        splitButton.setEnabled (state.getSelectedSlice() >= 0);

        const auto selected = state.getSelectedSlice();

        sliceList.updateContent();

        if (selected >= 0)
            sliceList.selectRow (selected, false, true);

        repaint();
    }

    void SliceView::paint (juce::Graphics& g)
    {
        g.fillAll (theme::bg);

        auto area = getLocalBounds().reduced (12);
        auto caption = area.removeFromTop (22);

        g.setColour (theme::textDim);
        g.setFont (theme::monoFont (10.0f));
        g.drawText ("SLICE PREPARATION", caption, juce::Justification::centredLeft);

        g.setColour (theme::textFaint);
        g.drawText (juce::String (state.sliceManager.getNumSlices()) + " SLICES   |   "
                     + juce::String (state.getSourceName()), caption, juce::Justification::centredRight);

        auto left = getLocalBounds().reduced (12);
        left.removeFromTop (22);
        left = left.removeFromLeft (240);

        g.setColour (theme::line);
        g.drawVerticalLine (left.getRight() + 6, (float) left.getY(), (float) left.getBottom());

        auto hint = left.removeFromBottom (60);

        g.setColour (theme::textDim);
        g.setFont (theme::monoFont (9.0f));
        g.drawFittedText ("MANUAL MODE: DRAG ON THE WAVEFORM TO ADD A SLICE.\n"
                          "CLICK A SLICE TO AUDITION IT.",
                          hint, juce::Justification::topLeft, 3);
    }

    void SliceView::resized()
    {
        auto area = getLocalBounds().reduced (12);
        area.removeFromTop (22);

        auto left = area.removeFromLeft (240);
        area.removeFromLeft (12);

        auto rows = left;

        modeLabel.setBounds (rows.removeFromTop (14));
        modeBox.setBounds (rows.removeFromTop (24));
        rows.removeFromTop (8);

        gridLabel.setBounds (rows.removeFromTop (14));
        gridBox.setBounds (rows.removeFromTop (24));
        rows.removeFromTop (6);
        snapButton.setBounds (rows.removeFromTop (22));
        rows.removeFromTop (8);

        auto knobRow = rows.removeFromTop (66);
        sensitivityKnob.setBounds (knobRow.removeFromLeft (knobRow.getWidth() / 2));
        minLengthKnob.setBounds (knobRow);

        rows.removeFromTop (6);

        knobRow = rows.removeFromTop (62);
        fixedCountKnob.setBounds (knobRow.removeFromLeft (knobRow.getWidth() / 2));

        rows.removeFromTop (8);

        auto buttonRow = rows.removeFromTop (28);
        sliceButton.setBounds (buttonRow.removeFromLeft (buttonRow.getWidth() / 2));
        buttonRow.removeFromLeft (8);
        clearButton.setBounds (buttonRow);
        rows.removeFromTop (8);

        buttonRow = rows.removeFromTop (26);
        auditionButton.setBounds (buttonRow.removeFromLeft (buttonRow.getWidth() / 2));
        buttonRow.removeFromLeft (8);
        splitButton.setBounds (buttonRow);
        rows.removeFromTop (8);

        analyseButton.setBounds (rows.removeFromTop (26));

        auto right = area;

        auto listArea = right.removeFromBottom (juce::jmax (120, right.getHeight() / 3));
        right.removeFromBottom (8);

        waveform.setBounds (right);
        sliceList.setBounds (listArea);
    }
}
