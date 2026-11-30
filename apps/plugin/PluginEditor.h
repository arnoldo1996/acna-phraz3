#pragma once

#include "PluginProcessor.h"
#include "PhrazLookAndFeel.h"
#include "MainComponent.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace phraz3
{
    class Phraz3AudioProcessorEditor : public juce::AudioProcessorEditor
    {
    public:
        explicit Phraz3AudioProcessorEditor (Phraz3AudioProcessor& processor);
        ~Phraz3AudioProcessorEditor() override;

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        Phraz3AudioProcessor& processor;
        PhrazLookAndFeel lookAndFeel;
        MainComponent main;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Phraz3AudioProcessorEditor)
    };
}
