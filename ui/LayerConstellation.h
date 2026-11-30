#pragma once

#include "AppState.h"
#include "Theme.h"

namespace phraz3
{
    /**
        Superslicer-style layer constellation: four orbital nodes, one per layer slot.
        Each node draws a radial waveform for its loop plus the detected tempo and key.
        Empty nodes load a loop on click; audio files can also be dropped on a node.
    */
    class LayerConstellation : public juce::Component,
                               public juce::FileDragAndDropTarget
    {
    public:
        explicit LayerConstellation (AppState& state);

        void refresh();

        std::function<void (int slot)> onLoadRequested;
        std::function<void (int slot)> onLayerClicked;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

        bool isInterestedInFileDrag (const juce::StringArray& files) override;
        void fileDragEnter (const juce::StringArray& files, int x, int y) override;
        void fileDragExit (const juce::StringArray& files) override;
        void filesDropped (const juce::StringArray& files, int x, int y) override;

    private:
        juce::Rectangle<float> orbitFor (int slot) const;
        int slotAt (juce::Point<float> point) const;
        void drawWaveRing (juce::Graphics&, juce::Rectangle<float> orbit,
                           const AudioSource& source, juce::Colour colour) const;

        AppState& state;
        int hovered = -1;
        int dropSlot = -1;
        bool draggingOver = false;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LayerConstellation)
    };
}
