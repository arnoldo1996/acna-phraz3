#pragma once

#include "AppState.h"
#include "Theme.h"

namespace phraz3
{
    /**
        Superslicer-style sequence strip: each step is a tile showing the waveform
        of the slice it triggers.
    */
    class WaveformSequencer : public juce::Component
    {
    public:
        explicit WaveformSequencer (AppState& state);

        void refresh();
        void setPlayheadStep (int step);

        std::function<void (int step)> onStepSelected;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;

    private:
        juce::Rectangle<int> getGridArea() const;
        juce::Rectangle<float> cellFor (int step) const;
        int stepAt (juce::Point<float>) const;
        void activateStep (int step);
        void drawCellWaveform (juce::Graphics&, juce::Rectangle<float>, int sliceIndex) const;

        AppState& state;
        int playhead = -1;
        int selected = 0;
        int hovered = -1;
        bool dragPainting = false;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WaveformSequencer)
    };
}
