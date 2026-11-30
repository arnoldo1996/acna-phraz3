#pragma once

#include "AppState.h"
#include "PhrazLookAndFeel.h"

namespace phraz3
{
    class DesignView : public juce::Component
    {
    public:
        explicit DesignView (AppState& state);

        void refresh();
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        Step* getSelectedStep();
        Slice* getSelectedSlice();
        void updateStepControls();
        void updateSliceControls();

        AppState& state;

        Knob gainKnob        { "MASTER dB", -48.0, 6.0, -1.0, 0.1 };
        Knob transposeKnob   { "TRANSPOSE", -24.0, 24.0, 0.0, 1.0 };

        juce::TextButton varispeedButton { "VARISPEED" };
        juce::TextButton preserveButton  { "PRESERVE" };

        juce::Label sliceTitle;
        juce::TextButton routingButtons[3];
        Knob sliceGainKnob    { "GAIN", 0.0, 2.0, 1.0 };
        Knob slicePanKnob     { "PAN", -1.0, 1.0, 0.0 };
        Knob sliceStretchKnob { "STRETCH", 0.25, 4.0, 1.0, 0.05 };
        Knob sliceFadeKnob    { "FADE", 0.0, 1.0, 0.0 };
        juce::TextButton resetSliceButton { "RESET SLICE" };

        juce::TextButton filterButton { "FILTER" };
        juce::TextButton filterTypeButton { "LP" };
        juce::TextButton chainButtons[3];
        void cycleChainSlot (int slot);
        Knob cutoffKnob    { "CUTOFF", 40.0, 18000.0, 9000.0, 1.0 };
        Knob resonanceKnob { "RESO", 0.0, 1.0, 0.15 };
        Knob driveKnob     { "DRIVE", 0.0, 1.0, 0.0 };
        Knob toneKnob      { "TONE", 0.0, 1.0, 0.6 };
        Knob crushKnob     { "CRUSH", 0.0, 1.0, 0.0 };
        Knob mixKnob       { "MIX", 0.0, 1.0, 1.0 };

        Knob velocityKnob    { "VELOCITY", 0.0, 1.0, 0.8 };
        Knob semitoneKnob    { "SEMITONES", -24.0, 24.0, 0.0, 1.0 };
        Knob ratchetKnob     { "RATCHETS", 1.0, 4.0, 1.0, 1.0 };
        Knob probabilityKnob { "PROBABILITY", 0.0, 1.0, 1.0 };

        juce::TextButton reverseButton { "REVERSE" };
        juce::TextButton clearStepButton { "CLEAR STEP" };
        juce::Label stepTitle;

        bool updating = false;
    };
}
