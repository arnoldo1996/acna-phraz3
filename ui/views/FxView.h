#pragma once

#include "AppState.h"
#include "PhrazLookAndFeel.h"

namespace phraz3
{
    /** Shared send-bus rack: filter/drive on A, delay/reverb on B. */
    class FxView : public juce::Component
    {
    public:
        explicit FxView (AppState& state);

        void refresh();
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        void pushBusA();
        void pushBusB();

        AppState& state;

        juce::TextButton enableA { "ENABLE" };
        juce::TextButton typeA { "LP" };
        Knob cutoffA { "CUTOFF", 40.0, 18000.0, 6000.0, 1.0 };
        Knob resA { "RESO", 0.0, 1.0, 0.25 };
        Knob driveA { "DRIVE", 0.0, 1.0, 0.25 };
        Knob levelA { "LEVEL", 0.0, 2.0, 1.0 };

        juce::TextButton enableB { "ENABLE" };
        juce::TextButton delayButton { "1/8." };
        Knob feedbackB { "FEEDBACK", 0.0, 0.95, 0.35 };
        Knob reverbB { "REVERB", 0.0, 1.0, 0.35 };
        Knob sizeB { "SIZE", 0.0, 1.0, 0.65 };
        Knob levelB { "LEVEL", 0.0, 2.0, 1.0 };

        bool updating = false;
    };
}
