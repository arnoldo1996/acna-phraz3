#include "WaveformSequencer.h"

namespace phraz3
{
    WaveformSequencer::WaveformSequencer (AppState& stateIn)
        : state (stateIn)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void WaveformSequencer::refresh()
    {
        selected = state.selectedStep;
        repaint();
    }

    void WaveformSequencer::setPlayheadStep (int step)
    {
        if (playhead == step)
            return;

        playhead = step;
        repaint();
    }

    juce::Rectangle<int> WaveformSequencer::getGridArea() const
    {
        return getLocalBounds().reduced (6, 4).withTrimmedTop (14);
    }

    juce::Rectangle<float> WaveformSequencer::cellFor (int step) const
    {
        const auto area = getGridArea();
        const auto count = juce::jmax (1, state.pattern.getNumSteps());
        const auto width = (float) area.getWidth() / (float) count;

        return { (float) area.getX() + width * (float) step, (float) area.getY(),
                 width, (float) area.getHeight() };
    }

    int WaveformSequencer::stepAt (juce::Point<float> point) const
    {
        if (state.pattern.steps.empty())
            return -1;

        const auto area = getGridArea();

        if (! area.contains (point.toInt()))
            return -1;

        const auto count = juce::jmax (1, state.pattern.getNumSteps());
        const auto width = (float) area.getWidth() / (float) count;

        return juce::jlimit (0, count - 1, (int) ((point.x - (float) area.getX()) / width));
    }

    void WaveformSequencer::activateStep (int step)
    {
        const auto numSlices = state.sliceManager.getNumSlices();

        if (numSlices <= 0 || ! juce::isPositiveAndBelow (step, state.pattern.getNumSteps()))
            return;

        auto& target = state.pattern.steps[(size_t) step];

        const auto chosen = state.getSelectedSlice() >= 0 ? state.getSelectedSlice()
                                                          : step % numSlices;

        target.clear();
        target.sliceIndex = juce::jlimit (0, numSlices - 1, chosen);
        target.velocity = 0.88f;
        target.probability = 1.0f;
    }

    void WaveformSequencer::drawCellWaveform (juce::Graphics& g, juce::Rectangle<float> area,
                                              int sliceIndex) const
    {
        auto source = state.getSource();
        const auto* slice = state.sliceManager.getSlice (sliceIndex);

        if (source == nullptr || slice == nullptr)
            return;

        const auto& peaks = source->getPeaks();

        if (peaks.empty())
            return;

        const auto perPeak = juce::jmax (1, source->getSamplesPerPeak());
        const auto firstPeak = juce::jlimit (0, (int) peaks.size() - 1, slice->startSample / perPeak);
        const auto lastPeak = juce::jlimit (firstPeak, (int) peaks.size() - 1,
                                            slice->endSample / perPeak);

        const auto inner = area.reduced (2.0f, 1.0f);
        const auto centreY = inner.getCentreY();
        const auto halfHeight = inner.getHeight() * 0.46f;
        const auto width = juce::jmax (1, (int) inner.getWidth());

        for (int x = 0; x < width; ++x)
        {
            const auto peakIndex = firstPeak + (lastPeak - firstPeak) * x / width;
            const auto& peak = peaks[(size_t) juce::jlimit (0, (int) peaks.size() - 1, peakIndex)];

            const auto top = centreY - juce::jlimit (-1.0f, 1.0f, peak.maxValue) * halfHeight;
            const auto bottom = centreY - juce::jlimit (-1.0f, 1.0f, peak.minValue) * halfHeight;

            g.drawVerticalLine ((int) inner.getX() + x, juce::jmin (top, bottom),
                                juce::jmax (top, bottom) + 1.0f);
        }
    }

    void WaveformSequencer::paint (juce::Graphics& g)
    {
        g.fillAll (theme::bg);

        if (state.pattern.steps.empty())
        {
            g.setColour (theme::textFaint);
            g.setFont (theme::monoFont (10.0f));
            g.drawText ("NO PATTERN YET  -  LOAD A SOURCE AND PRESS GENERATE",
                        getLocalBounds(), juce::Justification::centred);
            return;
        }

        const auto area = getGridArea();
        const auto count = (int) state.pattern.steps.size();
        const auto stepsPerBar = juce::jmax (1, state.pattern.stepsPerBar);

        // Ruler
        g.setFont (theme::monoFont (8.5f));

        for (int step = 0; step < count; step += juce::jmax (1, stepsPerBar / 4))
        {
            const auto cell = cellFor (step);

            if (step % stepsPerBar == 0)
            {
                g.setColour (theme::textDim);
                g.drawText ("BAR " + juce::String (step / stepsPerBar + 1),
                            (int) cell.getX() + 2, 0, 60, 12, juce::Justification::centredLeft);
            }

            g.setColour (theme::line.withAlpha (0.6f));
            g.drawVerticalLine ((int) cell.getX(), (float) area.getY() - 2.0f, (float) area.getBottom());
        }

        for (int step = 0; step < count; ++step)
        {
            const auto& target = state.pattern.steps[(size_t) step];
            auto cell = cellFor (step).reduced (1.5f, 2.0f);

            const auto active = target.isActive();
            const auto isPlayhead = step == playhead;
            const auto isSelected = step == selected;
            const auto isHovered = step == hovered;

            auto fill = theme::panelRaised;

            if (active)
                fill = theme::accent.withAlpha (0.10f);
            else if (isHovered)
                fill = theme::panelRaised.brighter (0.10f);

            g.setColour (fill);
            g.fillRoundedRectangle (cell, 3.0f);

            if (active)
            {
                auto waveArea = cell.reduced (2.0f).withTrimmedBottom (26.0f);
                g.setColour (theme::accentCool.withAlpha (0.9f));
                drawCellWaveform (g, waveArea, target.sliceIndex);

                // Slice number and pitch
                auto footer = cell.reduced (3.0f).removeFromBottom (22.0f);
                g.setColour (theme::accent);
                g.setFont (theme::displayFont (10.5f));
                g.drawText (juce::String (target.sliceIndex + 1).paddedLeft ('0', 2),
                            footer.removeFromLeft (22.0f).toNearestInt(),
                            juce::Justification::centredLeft);

                g.setFont (theme::monoFont (8.0f));
                g.setColour (theme::textDim);

                if (target.semitones != 0)
                {
                    g.setColour (theme::accentWarm);
                    g.drawText ((target.semitones > 0 ? "+" : "") + juce::String (target.semitones),
                                (int) footer.getX() + 22, (int) footer.getY(), 26, 12,
                                juce::Justification::centredLeft);
                }

                if (target.reverse)
                {
                    juce::Path arrow;
                    const auto x = cell.getRight() - 9.0f;
                    const auto y = cell.getY() + 6.0f;

                    arrow.startNewSubPath (x + 3.0f, y - 2.0f);
                    arrow.lineTo (x - 1.0f, y + 0.5f);
                    arrow.lineTo (x + 3.0f, y + 3.0f);
                    g.setColour (theme::danger);
                    g.strokePath (arrow, juce::PathStrokeType (1.2f));
                }

                if (target.ratchets > 1)
                {
                    for (int r = 0; r < target.ratchets; ++r)
                    {
                        g.setColour (theme::accentCool.withAlpha (0.9f));
                        g.fillEllipse (cell.getRight() - 10.0f,
                                       cell.getBottom() - 6.0f - (float) r * 4.0f, 2.5f, 2.5f);
                    }
                }
            }
            else
            {
                g.setColour (theme::textFaint.withAlpha (0.8f));
                g.setFont (theme::monoFont (8.0f));
                g.drawText (juce::String (step % stepsPerBar + 1),
                            cell.reduced (2.0f).removeFromTop (11.0f),
                            juce::Justification::centredLeft);
            }

            if (target.locked)
            {
                const auto lock = juce::Rectangle<float> (cell.getRight() - 9.0f, cell.getY() + 3.0f,
                                                          6.0f, 5.0f);
                g.setColour (theme::accentCool);
                g.drawRoundedRectangle (lock, 1.0f, 1.0f);
                g.drawLine (lock.getX() + 1.0f, lock.getY() - 1.0f,
                            lock.getX() + 5.0f, lock.getY() - 1.0f, 1.0f);
            }

            g.setColour (isPlayhead ? theme::accent : (isSelected ? theme::accentCool : theme::line));
            g.drawRoundedRectangle (cell, 3.0f, isPlayhead ? 1.6f : (isSelected ? 1.2f : 1.0f));
        }
    }

    void WaveformSequencer::mouseDown (const juce::MouseEvent& event)
    {
        const auto step = stepAt (event.position);

        if (step < 0)
            return;

        selected = step;
        state.setSelectedStep (step);

        if (onStepSelected)
            onStepSelected (step);

        auto& target = state.pattern.steps[(size_t) step];

        if (event.mods.isCtrlDown())
        {
            target.locked = ! target.locked;
            state.patternEdited();
            return;
        }

        if (event.mods.isPopupMenu())
        {
            if (target.isActive())
            {
                target.reverse = ! target.reverse;
                state.patternEdited();
            }

            return;
        }

        if (event.mods.isShiftDown())
        {
            if (target.isActive())
            {
                target.ratchets = target.ratchets >= 4 ? 1 : target.ratchets + 1;
                state.patternEdited();
            }

            return;
        }

        if (event.mods.isAltDown())
        {
            if (target.isActive())
            {
                static const int offsets[] { -12, -7, -5, -2, 0, 2, 5, 7, 12 };
                int current = 4;

                for (int i = 0; i < 9; ++i)
                    if (offsets[i] == target.semitones)
                        current = i;

                target.semitones = offsets[(current + 1) % 9];
                state.patternEdited();
            }

            return;
        }

        if (target.isActive())
        {
            target.clear();
            dragPainting = false;
        }
        else
        {
            activateStep (step);
            dragPainting = true;
        }

        state.patternEdited();
    }

    void WaveformSequencer::mouseDrag (const juce::MouseEvent& event)
    {
        if (! dragPainting)
            return;

        const auto step = stepAt (event.position);

        if (step < 0 || state.pattern.steps[(size_t) step].isActive())
            return;

        activateStep (step);
        state.patternEdited();
    }

    void WaveformSequencer::mouseWheelMove (const juce::MouseEvent& event,
                                            const juce::MouseWheelDetails& wheel)
    {
        const auto step = stepAt (event.position);
        const auto count = state.sliceManager.getNumSlices();

        if (step < 0 || count <= 0)
            return;

        auto& target = state.pattern.steps[(size_t) step];

        if (! target.isActive())
            return;

        const auto delta = wheel.deltaY > 0.0f ? 1 : -1;
        target.sliceIndex = (target.sliceIndex + delta + count) % count;
        state.patternEdited();
    }

    void WaveformSequencer::mouseMove (const juce::MouseEvent& event)
    {
        const auto step = stepAt (event.position);

        if (step != hovered)
        {
            hovered = step;
            repaint();
        }
    }

    void WaveformSequencer::mouseExit (const juce::MouseEvent&)
    {
        hovered = -1;
        repaint();
    }
}
