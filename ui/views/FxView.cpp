#include "views/FxView.h"

namespace phraz3
{
    namespace
    {
        constexpr float delayChoices[] { 0.25f, 0.5f, 0.75f, 1.0f };
        const char* delayLabels[] { "1/16", "1/8", "1/8.", "1/4" };
    }

    FxView::FxView (AppState& stateIn)
        : state (stateIn)
    {
        auto setupToggle = [this] (juce::TextButton& button, juce::Colour onColour)
        {
            button.setClickingTogglesState (true);
            button.setColour (juce::TextButton::buttonOnColourId, onColour);
            button.setColour (juce::TextButton::textColourOnId, theme::bg);
            addAndMakeVisible (button);
        };

        setupToggle (enableA, theme::accent);
        setupToggle (enableB, theme::accentCool);

        typeA.setColour (juce::TextButton::buttonColourId, theme::panelRaised);
        typeA.onClick = [this]
        {
            auto settings = state.getBusA();
            settings.filterType = (settings.filterType + 1) % 3;
            state.setBusA (settings);
        };
        addAndMakeVisible (typeA);

        delayButton.setColour (juce::TextButton::buttonColourId, theme::panelRaised);
        delayButton.onClick = [this]
        {
            auto settings = state.getBusB();
            int index = 0;

            for (int i = 0; i < 4; ++i)
                if (std::abs (settings.delayBeats - delayChoices[i]) < 1.0e-3f)
                    index = i;

            settings.delayBeats = delayChoices[(index + 1) % 4];
            state.setBusB (settings);
        };
        addAndMakeVisible (delayButton);

        enableA.onClick = [this]
        {
            auto settings = state.getBusA();
            settings.enabled = enableA.getToggleState();
            state.setBusA (settings);
        };

        enableB.onClick = [this]
        {
            auto settings = state.getBusB();
            settings.enabled = enableB.getToggleState();
            state.setBusB (settings);
        };

        auto bindA = [this] (Knob& knob, float BusASettings::*member)
        {
            knob.onChange = [this, member] (double value)
            {
                if (updating)
                    return;

                auto settings = state.getBusA();
                settings.*member = (float) value;
                state.setBusA (settings);
            };

            addAndMakeVisible (knob);
        };

        bindA (cutoffA, &BusASettings::cutoffHz);
        bindA (resA, &BusASettings::resonance);
        bindA (driveA, &BusASettings::drive);
        bindA (levelA, &BusASettings::level);

        cutoffA.setSkewFactorFromMidPoint (1000.0);
        cutoffA.setDecimals (0);
        cutoffA.setSuffix ("Hz");

        auto bindB = [this] (Knob& knob, float BusBSettings::*member)
        {
            knob.onChange = [this, member] (double value)
            {
                if (updating)
                    return;

                auto settings = state.getBusB();
                settings.*member = (float) value;
                state.setBusB (settings);
            };

            addAndMakeVisible (knob);
        };

        bindB (feedbackB, &BusBSettings::feedback);
        bindB (reverbB, &BusBSettings::reverbMix);
        bindB (sizeB, &BusBSettings::reverbSize);
        bindB (levelB, &BusBSettings::level);

        for (auto* knob : { &resA, &driveA, &levelA, &feedbackB, &reverbB, &sizeB, &levelB })
            knob->setDecimals (2);
    }

    void FxView::refresh()
    {
        updating = true;

        const auto a = state.getBusA();
        enableA.setToggleState (a.enabled, juce::dontSendNotification);
        typeA.setButtonText (a.filterType == 1 ? "HP" : (a.filterType == 2 ? "BP" : "LP"));
        cutoffA.setValue (a.cutoffHz, juce::dontSendNotification);
        resA.setValue (a.resonance, juce::dontSendNotification);
        driveA.setValue (a.drive, juce::dontSendNotification);
        levelA.setValue (a.level, juce::dontSendNotification);

        const auto b = state.getBusB();
        enableB.setToggleState (b.enabled, juce::dontSendNotification);

        int index = 0;

        for (int i = 0; i < 4; ++i)
            if (std::abs (b.delayBeats - delayChoices[i]) < 1.0e-3f)
                index = i;

        delayButton.setButtonText (delayLabels[index]);
        feedbackB.setValue (b.feedback, juce::dontSendNotification);
        reverbB.setValue (b.reverbMix, juce::dontSendNotification);
        sizeB.setValue (b.reverbSize, juce::dontSendNotification);
        levelB.setValue (b.level, juce::dontSendNotification);

        updating = false;
        repaint();
    }

    void FxView::paint (juce::Graphics& g)
    {
        g.fillAll (theme::bg);

        auto area = getLocalBounds().reduced (12);
        auto caption = area.removeFromTop (22);

        g.setColour (theme::textDim);
        g.setFont (theme::monoFont (10.0f));
        g.drawText ("SEND BUSES", caption, juce::Justification::centredLeft);

        g.setColour (theme::textFaint);
        g.drawText ("ROUTE SLICES IN DESIGN", caption, juce::Justification::centredRight);

        auto panels = area.removeFromTop (juce::jmin (330, area.getHeight()));
        const auto gap = 12;
        auto left = panels.removeFromLeft (panels.getWidth() / 2 - gap / 2);
        panels.removeFromLeft (gap);
        auto right = panels;

        theme::drawPanel (g, left, "BUS A  -  FILTER / DRIVE");
        theme::drawPanel (g, right, "BUS B  -  DELAY / REVERB");

        area.removeFromTop (12);

        g.setColour (theme::textDim);
        g.setFont (theme::monoFont (9.5f));
        g.drawFittedText ("BUSES ARE SHARED SENDS. SET EACH SLICE'S ROUTING TO DRY, A OR B IN THE "
                          "DESIGN TAB. BUS B FEEDS A TEMPO-SYNCED DELAY INTO A REVERB, "
                          "SO ITS TAIL KEEPS RINGING AFTER THE PHRASE STOPS.",
                          area, juce::Justification::topLeft, 3);
    }

    void FxView::resized()
    {
        auto area = getLocalBounds().reduced (12);
        area.removeFromTop (22);

        auto panels = area.removeFromTop (juce::jmin (330, area.getHeight()));
        const auto gap = 12;
        auto left = panels.removeFromLeft (panels.getWidth() / 2 - gap / 2);
        panels.removeFromLeft (gap);
        auto right = panels;

        auto layoutPanel = [this] (juce::Rectangle<int> bounds, juce::TextButton& enable,
                                   juce::TextButton& mode, Knob& k1, Knob& k2,
                                   Knob& k3, Knob& k4)
        {
            auto inner = bounds.reduced (12);
            inner.removeFromTop (20);

            auto row = inner.removeFromTop (26);
            enable.setBounds (row.removeFromLeft (86));
            row.removeFromLeft (8);
            mode.setBounds (row.removeFromLeft (58));

            inner.removeFromTop (10);

            auto knobRow = inner.removeFromTop (100);
            const auto knobWidth = knobRow.getWidth() / 2;
            k1.setBounds (knobRow.removeFromLeft (knobWidth));
            k2.setBounds (knobRow.removeFromLeft (knobWidth));

            knobRow = inner.removeFromTop (100);
            k3.setBounds (knobRow.removeFromLeft (knobWidth));
            k4.setBounds (knobRow.removeFromLeft (knobWidth));
        };

        layoutPanel (left, enableA, typeA, cutoffA, resA, driveA, levelA);
        layoutPanel (right, enableB, delayButton, feedbackB, reverbB, sizeB, levelB);
    }
}
