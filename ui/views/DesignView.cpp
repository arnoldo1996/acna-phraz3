#include "views/DesignView.h"

namespace phraz3
{
    namespace
    {
        float filterMagnitude (float frequency, float cutoff, float resonance, int type)
        {
            const auto ratio = frequency / juce::jmax (20.0f, cutoff);
            const auto k = 2.0f - 1.95f * juce::jlimit (0.0f, 1.0f, resonance);
            const auto denominator = std::sqrt (std::pow (1.0f - ratio * ratio, 2.0f)
                                                 + std::pow (k * ratio, 2.0f));
            const auto lowPass = 1.0f / juce::jmax (1.0e-4f, denominator);
            const auto highPass = ratio * ratio * lowPass;
            const auto bandPass = k * ratio * lowPass;

            return type == 1 ? highPass : (type == 2 ? bandPass : lowPass);
        }

        void drawFilterCurve (juce::Graphics& g, juce::Rectangle<int> bounds, const SliceFx& fx)
        {
            g.setColour (theme::panelDeep);
            g.fillRoundedRectangle (bounds.toFloat(), 4.0f);

            g.setColour (theme::line);
            g.drawRoundedRectangle (bounds.toFloat().reduced (0.5f), 4.0f, 1.0f);

            auto plot = bounds.reduced (8, 6);

            const auto frequencyToX = [&plot] (double frequency)
            {
                const auto normalised = std::log (juce::jlimit (20.0, 20000.0, frequency) / 20.0)
                                         / std::log (1000.0);
                return plot.getX() + (float) normalised * (float) plot.getWidth();
            };

            for (auto frequency : { 100.0, 1000.0, 10000.0 })
            {
                const auto x = frequencyToX (frequency);

                g.setColour (theme::line.withAlpha (0.8f));
                g.drawVerticalLine ((int) x, (float) plot.getY(), (float) plot.getBottom());

                g.setColour (theme::textFaint);
                g.setFont (theme::monoFont (8.5f));
                g.drawText (frequency >= 1000.0 ? juce::String (frequency / 1000.0, 0) + "k"
                                                : juce::String (frequency, 0),
                            (int) x + 2, plot.getY(), 30, 10, juce::Justification::centredLeft);
            }

            for (auto db : { 12.0f, 0.0f, -12.0f, -24.0f, -36.0f })
            {
                const auto y = plot.getY() + (12.0f - db) / 48.0f * (float) plot.getHeight();
                g.setColour (theme::line.withAlpha (db == 0.0f ? 0.55f : 0.3f));
                g.drawHorizontalLine ((int) y, (float) plot.getX(), (float) plot.getRight());
            }

            juce::Path response;
            const auto width = juce::jmax (8, plot.getWidth());

            for (int i = 0; i < width; ++i)
            {
                const auto frequency = 20.0 * std::pow (1000.0, (double) i / (double) (width - 1));
                const auto magnitude = filterMagnitude ((float) frequency, fx.cutoffHz,
                                                        fx.resonance, fx.filterType);
                const auto db = juce::jlimit (-48.0f, 12.0f,
                                              juce::Decibels::gainToDecibels (magnitude, -60.0f));
                const auto x = (float) plot.getX() + (float) i;
                const auto y = (float) plot.getY() + (12.0f - db) / 48.0f * (float) plot.getHeight();

                if (i == 0)
                    response.startNewSubPath (x, y);
                else
                    response.lineTo (x, y);
            }

            g.setColour (fx.filterEnabled ? theme::accent : theme::textFaint.withAlpha (0.7f));
            g.strokePath (response, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved));

            const auto cutoffX = frequencyToX (fx.cutoffHz);

            g.setColour (theme::accentWarm.withAlpha (fx.filterEnabled ? 0.9f : 0.5f));
            g.drawVerticalLine ((int) cutoffX, (float) plot.getY(), (float) plot.getBottom());

            g.setFont (theme::monoFont (9.0f));
            g.drawText (fx.filterEnabled ? fx.filterTypeName() : "BYPASS",
                        bounds.reduced (10, 6).removeFromBottom (12),
                        juce::Justification::centredRight);
        }
    }

    DesignView::DesignView (AppState& stateIn)
        : state (stateIn)
    {
        gainKnob.setValue (state.getMasterGainDb(), juce::dontSendNotification);
        gainKnob.setDecimals (1);
        gainKnob.onChange = [this] (double value)
        {
            if (! updating)
                state.setMasterGainDb ((float) value);
        };
        addAndMakeVisible (gainKnob);

        transposeKnob.setValue (state.transposeSemitones, juce::dontSendNotification);
        transposeKnob.setDecimals (0);
        transposeKnob.onChange = [this] (double value)
        {
            if (! updating)
                state.setTransposeSemitones ((int) value);
        };
        addAndMakeVisible (transposeKnob);

        varispeedButton.setClickingTogglesState (true);
        varispeedButton.setRadioGroupId (0x9a01);
        varispeedButton.setColour (juce::TextButton::buttonOnColourId, theme::accentWarm);
        varispeedButton.onClick = [this] { state.setPitchMode (PitchMode::varispeed); };
        addAndMakeVisible (varispeedButton);

        preserveButton.setClickingTogglesState (true);
        preserveButton.setRadioGroupId (0x9a01);
        preserveButton.setColour (juce::TextButton::buttonOnColourId, theme::accentCool);
        preserveButton.onClick = [this] { state.setPitchMode (PitchMode::preserveDuration); };
        addAndMakeVisible (preserveButton);

        sliceTitle.setColour (juce::Label::textColourId, theme::text);
        sliceTitle.setFont (theme::displayFont (13.0f));
        sliceTitle.setText ("SLICE --", juce::dontSendNotification);
        addAndMakeVisible (sliceTitle);

        for (int i = 0; i < 3; ++i)
        {
            static const char* names[] { "DRY", "A", "B" };
            routingButtons[i].setButtonText (names[i]);
            routingButtons[i].setClickingTogglesState (true);
            routingButtons[i].setRadioGroupId (0x9b02);
            routingButtons[i].setColour (juce::TextButton::buttonOnColourId,
                                         i == 0 ? theme::textDim : (i == 1 ? theme::accent : theme::accentCool));
            routingButtons[i].setColour (juce::TextButton::textColourOnId, theme::bg);
            routingButtons[i].onClick = [this, i]
            {
                state.setSliceBus (state.getSelectedSlice(), i);
            };
            addAndMakeVisible (routingButtons[i]);
        }

        sliceGainKnob.onChange = [this] (double value)
        {
            if (! updating)
                state.setSliceGain (state.getSelectedSlice(), (float) value);
        };
        addAndMakeVisible (sliceGainKnob);

        slicePanKnob.onChange = [this] (double value)
        {
            if (! updating)
                state.setSlicePan (state.getSelectedSlice(), (float) value);
        };
        addAndMakeVisible (slicePanKnob);

        sliceStretchKnob.onChange = [this] (double value)
        {
            if (! updating)
                state.setSliceStretch (state.getSelectedSlice(), (float) value);
        };
        addAndMakeVisible (sliceStretchKnob);

        sliceFadeKnob.onChange = [this] (double value)
        {
            if (! updating)
                state.setSliceFade (state.getSelectedSlice(), (float) value);
        };
        addAndMakeVisible (sliceFadeKnob);

        resetSliceButton.onClick = [this]
        {
            const auto index = state.getSelectedSlice();
            state.setSliceGain (index, 1.0f);
            state.setSlicePan (index, 0.0f);
            state.setSliceStretch (index, 1.0f);
            state.setSliceFade (index, 0.0f);
            state.setSliceFx (index, SliceFx {});
        };
        addAndMakeVisible (resetSliceButton);

        // ---- per-slice FX ----
        filterButton.setClickingTogglesState (true);
        filterButton.setColour (juce::TextButton::buttonOnColourId, theme::accent);
        filterButton.onClick = [this]
        {
            auto fx = state.getSliceFx (state.getSelectedSlice());
            fx.filterEnabled = filterButton.getToggleState();
            state.setSliceFx (state.getSelectedSlice(), fx);
        };
        addAndMakeVisible (filterButton);

        filterTypeButton.onClick = [this]
        {
            auto fx = state.getSliceFx (state.getSelectedSlice());
            fx.filterType = (fx.filterType + 1) % 3;
            state.setSliceFx (state.getSelectedSlice(), fx);
        };
        addAndMakeVisible (filterTypeButton);

        for (int slot = 0; slot < 3; ++slot)
        {
            chainButtons[slot].setColour (juce::TextButton::buttonColourId, theme::panelRaised);
            chainButtons[slot].onClick = [this, slot] { cycleChainSlot (slot); };
            addAndMakeVisible (chainButtons[slot]);
        }

        auto bindFx = [this] (Knob& knob, float SliceFx::*member)
        {
            knob.onChange = [this, member] (double value)
            {
                if (updating)
                    return;

                auto fx = state.getSliceFx (state.getSelectedSlice());
                fx.*member = (float) value;
                state.setSliceFx (state.getSelectedSlice(), fx);
            };

            addAndMakeVisible (knob);
        };

        bindFx (cutoffKnob, &SliceFx::cutoffHz);
        bindFx (resonanceKnob, &SliceFx::resonance);
        bindFx (driveKnob, &SliceFx::drive);
        bindFx (toneKnob, &SliceFx::tone);
        bindFx (crushKnob, &SliceFx::crush);
        bindFx (mixKnob, &SliceFx::mix);

        cutoffKnob.setSkewFactorFromMidPoint (1200.0);
        cutoffKnob.setDecimals (0);
        cutoffKnob.setSuffix ("Hz");
        resonanceKnob.setDecimals (2);
        driveKnob.setDecimals (2);
        toneKnob.setDecimals (2);
        crushKnob.setDecimals (2);
        mixKnob.setDecimals (2);

        // ---- step inspector ----
        auto bindStepKnob = [this] (Knob& knob, float Step::*member)
        {
            knob.onChange = [this, member] (double value)
            {
                if (updating)
                    return;

                if (auto* step = getSelectedStep())
                {
                    step->*member = (float) value;
                    state.patternEdited();
                }
            };

            addAndMakeVisible (knob);
        };

        bindStepKnob (velocityKnob, &Step::velocity);
        bindStepKnob (probabilityKnob, &Step::probability);

        semitoneKnob.setDecimals (0);
        semitoneKnob.onChange = [this] (double value)
        {
            if (updating)
                return;

            if (auto* step = getSelectedStep())
            {
                step->semitones = (int) value;
                state.patternEdited();
            }
        };
        addAndMakeVisible (semitoneKnob);

        ratchetKnob.setDecimals (0);
        ratchetKnob.onChange = [this] (double value)
        {
            if (updating)
                return;

            if (auto* step = getSelectedStep())
            {
                step->ratchets = juce::jlimit (1, 4, (int) value);
                state.patternEdited();
            }
        };
        addAndMakeVisible (ratchetKnob);

        reverseButton.setClickingTogglesState (true);
        reverseButton.onClick = [this]
        {
            if (auto* step = getSelectedStep())
            {
                step->reverse = reverseButton.getToggleState();
                state.patternEdited();
            }
        };
        addAndMakeVisible (reverseButton);

        clearStepButton.onClick = [this]
        {
            if (auto* step = getSelectedStep())
            {
                step->clear();
                state.patternEdited();
            }
        };
        addAndMakeVisible (clearStepButton);

        stepTitle.setColour (juce::Label::textColourId, theme::text);
        stepTitle.setFont (theme::displayFont (15.0f));
        stepTitle.setText ("STEP 01", juce::dontSendNotification);
        addAndMakeVisible (stepTitle);
    }

    Step* DesignView::getSelectedStep()
    {
        if (! juce::isPositiveAndBelow (state.selectedStep, state.pattern.getNumSteps()))
            return nullptr;

        auto& step = state.pattern.steps[(size_t) state.selectedStep];
        return step.isActive() ? &step : nullptr;
    }

    Slice* DesignView::getSelectedSlice()
    {
        return state.sliceManager.getSlice (state.getSelectedSlice());
    }

    void DesignView::paint (juce::Graphics& g)
    {
        g.fillAll (theme::bg);

        auto area = getLocalBounds().reduced (12);
        auto caption = area.removeFromTop (22);

        g.setColour (theme::textDim);
        g.setFont (theme::monoFont (10.0f));
        g.drawText ("SOUND DESIGN", caption, juce::Justification::centredLeft);

        g.setColour (theme::textFaint);
        const auto modeText = juce::String ("PITCH: ") + pitchModeName (state.getPitchMode());
        g.drawText (modeText, caption, juce::Justification::centredRight);

        auto left = area.removeFromLeft (240);
        area.removeFromLeft (12);

        theme::drawPanel (g, left.removeFromTop (150), "GLOBAL");
        left.removeFromTop (10);
        theme::drawPanel (g, left.removeFromTop (78), "PITCH MODE");
        left.removeFromTop (10);
        theme::drawPanel (g, left.removeFromTop (190), "SLICE");

        auto inspector = area.removeFromTop (juce::jmin (220, area.getHeight()));
        theme::drawPanel (g, inspector, "STEP INSPECTOR");

        area.removeFromTop (10);

        auto fxPanel = area.removeFromTop (juce::jmin (236, area.getHeight()));
        theme::drawPanel (g, fxPanel, "SLICE FX CHAIN");

        const auto curveBounds = juce::Rectangle<int> (fxPanel.getX() + 12, fxPanel.getY() + 84,
                                                       juce::jmin (330, fxPanel.getWidth() / 3),
                                                       fxPanel.getHeight() - 96);

        drawFilterCurve (g, curveBounds, state.getSliceFx (state.getSelectedSlice()));

        area.removeFromTop (10);

        if (area.getHeight() > 60)
        {
            auto info = area.removeFromTop (juce::jmin (86, area.getHeight()));
            theme::drawPanel (g, info, "SIGNAL PATH");

            g.setColour (theme::textDim);
            g.setFont (theme::monoFont (9.5f));
            g.drawFittedText ("PER-SLICE CHAIN: DRIVE -> FILTER -> CRUSH -> GAIN/PAN. "
                              "CLICK A CHAIN SLOT TO MOVE IT EARLIER. VARISPEED LINKS PITCH AND DURATION; "
                              "PRESERVE RENDERS PITCHED COPIES IN THE BACKGROUND.",
                              info.reduced (10, 0).withTrimmedTop (22),
                              juce::Justification::topLeft, 4);
        }
    }

    void DesignView::resized()
    {
        auto area = getLocalBounds().reduced (12);
        area.removeFromTop (22);

        auto left = area.removeFromLeft (240);
        area.removeFromLeft (12);

        auto globalInner = left.removeFromTop (150).reduced (12);
        globalInner.removeFromTop (18);

        auto knobRow = globalInner.removeFromTop (100);
        gainKnob.setBounds (knobRow.removeFromLeft (knobRow.getWidth() / 2));
        transposeKnob.setBounds (knobRow);

        left.removeFromTop (10);

        auto pitchInner = left.removeFromTop (78).reduced (10);
        pitchInner.removeFromTop (20);

        auto modeRow = pitchInner.removeFromTop (30);
        const auto modeWidth = (modeRow.getWidth() - 8) / 2;
        varispeedButton.setBounds (modeRow.removeFromLeft (modeWidth));
        modeRow.removeFromLeft (8);
        preserveButton.setBounds (modeRow.removeFromLeft (modeWidth));

        left.removeFromTop (10);

        auto sliceInner = left.removeFromTop (190).reduced (12);
        sliceInner.removeFromTop (18);
        sliceTitle.setBounds (sliceInner.removeFromTop (20));
        sliceInner.removeFromTop (2);

        auto routingRow = sliceInner.removeFromTop (22);
        const auto routingWidth = (routingRow.getWidth() - 8) / 3;

        for (auto& button : routingButtons)
        {
            button.setBounds (routingRow.removeFromLeft (routingWidth));
            routingRow.removeFromLeft (4);
        }

        sliceInner.removeFromTop (2);

        auto sliceRow = sliceInner.removeFromTop (74);
        const auto sliceKnobWidth = sliceRow.getWidth() / 4;
        sliceGainKnob.setBounds (sliceRow.removeFromLeft (sliceKnobWidth));
        slicePanKnob.setBounds (sliceRow.removeFromLeft (sliceKnobWidth));
        sliceStretchKnob.setBounds (sliceRow.removeFromLeft (sliceKnobWidth));
        sliceFadeKnob.setBounds (sliceRow.removeFromLeft (sliceKnobWidth));

        sliceInner.removeFromTop (4);
        resetSliceButton.setBounds (sliceInner.removeFromTop (26).removeFromLeft (118));

        auto inspector = area.removeFromTop (juce::jmin (220, area.getHeight())).reduced (12);
        inspector.removeFromTop (18);

        stepTitle.setBounds (inspector.removeFromTop (24));
        inspector.removeFromTop (6);

        knobRow = inspector.removeFromTop (76);
        const auto knobWidth = knobRow.getWidth() / 4;
        velocityKnob.setBounds (knobRow.removeFromLeft (knobWidth));
        semitoneKnob.setBounds (knobRow.removeFromLeft (knobWidth));
        ratchetKnob.setBounds (knobRow.removeFromLeft (knobWidth));
        probabilityKnob.setBounds (knobRow.removeFromLeft (knobWidth));

        inspector.removeFromTop (8);

        auto buttonRow = inspector.removeFromTop (26);
        reverseButton.setBounds (buttonRow.removeFromLeft (110));
        buttonRow.removeFromLeft (8);
        clearStepButton.setBounds (buttonRow.removeFromLeft (110));

        area.removeFromTop (10);

        auto fxPanel = area.removeFromTop (juce::jmin (236, area.getHeight()));
        const auto curveWidth = juce::jmin (330, fxPanel.getWidth() / 3);

        auto fxRow = juce::Rectangle<int> (fxPanel.getX() + 12, fxPanel.getY() + 26, curveWidth, 24);
        filterButton.setBounds (fxRow.removeFromLeft (86));
        fxRow.removeFromLeft (8);
        filterTypeButton.setBounds (fxRow.removeFromLeft (52));

        auto chainRow = juce::Rectangle<int> (fxPanel.getX() + 12, fxPanel.getY() + 54, curveWidth, 22);
        const auto chainWidth = (curveWidth - 8) / 3;

        for (int slot = 0; slot < 3; ++slot)
        {
            chainButtons[slot].setBounds (chainRow.removeFromLeft (chainWidth));
            chainRow.removeFromLeft (4);
        }

        auto knobArea = juce::Rectangle<int> (fxPanel.getX() + curveWidth + 24,
                                              fxPanel.getY() + 26,
                                              fxPanel.getRight() - (fxPanel.getX() + curveWidth + 24) - 12,
                                              fxPanel.getHeight() - 38);

        const auto fxKnobWidth = juce::jmax (60, juce::jmin (150, knobArea.getWidth() / 3));
        const auto fxKnobHeight = juce::jmax (60, knobArea.getHeight() / 2);

        auto topRow = knobArea.removeFromTop (fxKnobHeight);
        cutoffKnob.setBounds (topRow.removeFromLeft (fxKnobWidth));
        resonanceKnob.setBounds (topRow.removeFromLeft (fxKnobWidth));
        driveKnob.setBounds (topRow.removeFromLeft (fxKnobWidth));

        auto bottomRow = knobArea.removeFromTop (fxKnobHeight);
        toneKnob.setBounds (bottomRow.removeFromLeft (fxKnobWidth));
        crushKnob.setBounds (bottomRow.removeFromLeft (fxKnobWidth));
        mixKnob.setBounds (bottomRow.removeFromLeft (fxKnobWidth));
    }

    void DesignView::updateSliceControls()
    {
        auto* slice = getSelectedSlice();
        const auto hasSlice = slice != nullptr;
        const auto fx = hasSlice ? slice->fx : SliceFx {};

        sliceGainKnob.setEnabled (hasSlice);
        slicePanKnob.setEnabled (hasSlice);
        sliceStretchKnob.setEnabled (hasSlice);
        sliceFadeKnob.setEnabled (hasSlice);
        resetSliceButton.setEnabled (hasSlice);

        filterButton.setEnabled (hasSlice);
        filterTypeButton.setEnabled (hasSlice);
        cutoffKnob.setEnabled (hasSlice);
        resonanceKnob.setEnabled (hasSlice);
        driveKnob.setEnabled (hasSlice);
        toneKnob.setEnabled (hasSlice);
        crushKnob.setEnabled (hasSlice);
        mixKnob.setEnabled (hasSlice);

        for (auto& button : chainButtons)
            button.setEnabled (hasSlice);

        filterButton.setToggleState (fx.filterEnabled, juce::dontSendNotification);
        filterTypeButton.setButtonText (fx.filterTypeName());

        static const char* effectNames[] { "DRIVE", "FILTER", "CRUSH" };

        for (int slot = 0; slot < 3; ++slot)
            chainButtons[slot].setButtonText (juce::String (slot + 1) + "  "
                                               + effectNames[juce::jlimit (0, 2, fx.order[slot])]);

        cutoffKnob.setValue (fx.cutoffHz, juce::dontSendNotification);
        resonanceKnob.setValue (fx.resonance, juce::dontSendNotification);
        driveKnob.setValue (fx.drive, juce::dontSendNotification);
        toneKnob.setValue (fx.tone, juce::dontSendNotification);
        crushKnob.setValue (fx.crush, juce::dontSendNotification);
        mixKnob.setValue (fx.mix, juce::dontSendNotification);

        if (slice != nullptr)
        {
            sliceGainKnob.setValue (slice->gain, juce::dontSendNotification);
            slicePanKnob.setValue (slice->pan, juce::dontSendNotification);
            sliceStretchKnob.setValue (slice->stretch, juce::dontSendNotification);
            sliceFadeKnob.setValue (slice->fade, juce::dontSendNotification);

            for (int i = 0; i < 3; ++i)
                routingButtons[i].setToggleState (slice->bus == i, juce::dontSendNotification);

            sliceTitle.setText ("SLICE " + juce::String (state.getSelectedSlice() + 1).paddedLeft ('0', 2)
                                 + "  /  " + (slice->pitch.voiced ? slice->pitch.noteName()
                                                                  : juce::String ("--")),
                               juce::dontSendNotification);
        }
        else
        {
            for (auto& button : routingButtons)
                button.setToggleState (false, juce::dontSendNotification);

            sliceTitle.setText ("SLICE --", juce::dontSendNotification);
        }
    }

    void DesignView::updateStepControls()
    {
        gainKnob.setValue (state.getMasterGainDb(), juce::dontSendNotification);
        transposeKnob.setValue (state.transposeSemitones, juce::dontSendNotification);

        varispeedButton.setToggleState (state.getPitchMode() == PitchMode::varispeed,
                                        juce::dontSendNotification);
        preserveButton.setToggleState (state.getPitchMode() == PitchMode::preserveDuration,
                                       juce::dontSendNotification);

        auto* step = getSelectedStep();
        const auto hasStep = step != nullptr;

        velocityKnob.setEnabled (hasStep);
        semitoneKnob.setEnabled (hasStep);
        ratchetKnob.setEnabled (hasStep);
        probabilityKnob.setEnabled (hasStep);
        reverseButton.setEnabled (hasStep);
        clearStepButton.setEnabled (hasStep);

        if (step != nullptr)
        {
            velocityKnob.setValue (step->velocity, juce::dontSendNotification);
            semitoneKnob.setValue (step->semitones, juce::dontSendNotification);
            ratchetKnob.setValue (step->ratchets, juce::dontSendNotification);
            probabilityKnob.setValue (step->probability, juce::dontSendNotification);
            reverseButton.setToggleState (step->reverse, juce::dontSendNotification);

            stepTitle.setText ("STEP " + juce::String (state.selectedStep + 1).paddedLeft ('0', 2)
                                 + "  /  SLICE " + juce::String (step->sliceIndex + 1).paddedLeft ('0', 2),
                               juce::dontSendNotification);
        }
        else
        {
            stepTitle.setText ("STEP " + juce::String (state.selectedStep + 1).paddedLeft ('0', 2)
                                 + "  /  EMPTY", juce::dontSendNotification);
        }
    }

    void DesignView::refresh()
    {
        updating = true;
        updateStepControls();
        updateSliceControls();
        updating = false;

        repaint();
    }

    void DesignView::cycleChainSlot (int slot)
    {
        if (slot <= 0 || slot >= 3)
            return;

        auto fx = state.getSliceFx (state.getSelectedSlice());
        std::swap (fx.order[slot], fx.order[slot - 1]);
        state.setSliceFx (state.getSelectedSlice(), fx);
    }
}
