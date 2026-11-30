#include "PluginEditor.h"

namespace phraz3
{
    Phraz3AudioProcessorEditor::Phraz3AudioProcessorEditor (Phraz3AudioProcessor& processorIn)
        : AudioProcessorEditor (&processorIn),
          processor (processorIn),
          main (processorIn.getAppState())
    {
        juce::ignoreUnused (processor);

        setLookAndFeel (&lookAndFeel);
        addAndMakeVisible (main);

        setResizable (true, true);
        setResizeLimits (900, 620, 3200, 1900);
        setSize (1240, 780);
    }

    Phraz3AudioProcessorEditor::~Phraz3AudioProcessorEditor()
    {
        setLookAndFeel (nullptr);
    }

    void Phraz3AudioProcessorEditor::paint (juce::Graphics& g)
    {
        g.fillAll (theme::bg);
    }

    void Phraz3AudioProcessorEditor::resized()
    {
        main.setBounds (getLocalBounds());
    }
}
