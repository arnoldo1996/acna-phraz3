#pragma once

#include "AppState.h"
#include "PhrazLookAndFeel.h"
#include "WaveformDisplay.h"

namespace phraz3
{
    class SliceView : public juce::Component
    {
    public:
        explicit SliceView (AppState& state);
        ~SliceView() override;

        void refresh();
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        class SliceListModel;

        void applySliceMode();
        void sliceNow();
        int gridSamples() const;

        AppState& state;

        juce::ComboBox modeBox, gridBox;
        juce::Label modeLabel, gridLabel;
        juce::TextButton snapButton { "SNAP TO GRID" };

        Knob sensitivityKnob { "SENSITIVITY", 0.0, 1.0, 0.5, 0.01 };
        Knob minLengthKnob { "MIN LENGTH", 0.02, 0.5, 0.06, 0.005 };
        Knob fixedCountKnob { "SLICES", 2.0, 64.0, 16.0, 1.0 };

        juce::TextButton sliceButton { "SLICE" };
        juce::TextButton clearButton { "CLEAR" };
        juce::TextButton analyseButton { "ANALYSE PITCH" };
        juce::TextButton auditionButton { "AUDITION" };
        juce::TextButton splitButton { "SPLIT" };

        WaveformDisplay waveform;
        juce::ListBox sliceList;
        std::unique_ptr<SliceListModel> sliceModel;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SliceView)
    };
}
