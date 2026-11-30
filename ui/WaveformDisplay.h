#pragma once

#include "Theme.h"
#include "audio/AudioSource.h"
#include "slicing/Slice.h"

namespace phraz3
{
    /**
        Waveform view with slice markers, selection and an optional drag range for
        creating manual slices.
    */
    class WaveformDisplay : public juce::Component
    {
    public:
        WaveformDisplay();

        void setSource (AudioSource::Ptr newSource);
        void setSlices (const std::vector<Slice>& newSlices);
        void setSelectedSlice (int index);
        void setPlayheadNormalised (double normalised);
        void setMarkersVisible (bool shouldShow);
        void setRangeSelectionEnabled (bool shouldEnable);
        void setEmptyMessage (juce::String message);
        void setSnapSamples (int samplesPerGridStep);

        std::function<void (int sliceIndex)> onSliceClicked;
        std::function<void (double startNormalised, double endNormalised)> onRangeSelected;
        std::function<void (int sliceIndex, int startSample, int endSample)> onSliceEdited;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;

    private:
        juce::Rectangle<int> getWaveArea() const;
        double xToNormalised (float x) const;
        int normalisedToSample (double normalised) const;
        int sliceAtX (float x) const;
        int hitTestEdge (float x, bool& isStartEdge) const;
        int snapSample (int sample) const;

        AudioSource::Ptr source;
        std::vector<Slice> slices;

        int selectedSlice = -1;
        double playhead = -1.0;
        bool markersVisible = true;
        bool rangeSelectionEnabled = false;

        bool dragging = false;
        double dragStart = 0.0, dragEnd = 0.0;

        int edgeSlice = -1;
        bool edgeIsStart = false;
        int snapSamples = 0;

        juce::String emptyMessage { "NO SOURCE LOADED" };
    };
}
