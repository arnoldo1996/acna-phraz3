#pragma once

#include "AppState.h"
#include "Theme.h"

namespace phraz3
{
    /**
        Superslicer-style slice strip: every slice as a tile with its own waveform.
        Click a tile to select and audition it.
    */
    class SliceStrip : public juce::Component
    {
    public:
        explicit SliceStrip (AppState& state);

        void refresh();

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    private:
        juce::Rectangle<float> tileFor (int index) const;
        int sliceAt (juce::Point<float>) const;
        void drawTileWaveform (juce::Graphics&, juce::Rectangle<float>, int sliceIndex,
                               juce::Colour colour) const;

        AppState& state;
        int hovered = -1;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SliceStrip)
    };
}
