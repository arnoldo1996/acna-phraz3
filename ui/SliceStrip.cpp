#include "SliceStrip.h"

namespace phraz3
{
    SliceStrip::SliceStrip (AppState& stateIn)
        : state (stateIn)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void SliceStrip::refresh()
    {
        repaint();
    }

    juce::Rectangle<float> SliceStrip::tileFor (int index) const
    {
        const auto count = juce::jmax (1, state.sliceManager.getNumSlices());
        const auto area = getLocalBounds().toFloat().reduced (6.0f, 4.0f);
        const auto width = area.getWidth() / (float) count;

        return { area.getX() + width * (float) index, area.getY(), width, area.getHeight() };
    }

    int SliceStrip::sliceAt (juce::Point<float> point) const
    {
        const auto area = getLocalBounds().toFloat().reduced (6.0f, 4.0f);

        if (! area.contains (point))
            return -1;

        const auto count = juce::jmax (1, state.sliceManager.getNumSlices());
        const auto index = (int) ((point.x - area.getX()) / (area.getWidth() / (float) count));

        return juce::jlimit (0, count - 1, index);
    }

    void SliceStrip::drawTileWaveform (juce::Graphics& g, juce::Rectangle<float> tile,
                                       int sliceIndex, juce::Colour colour) const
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

        const auto inner = tile.reduced (3.0f, 2.0f);
        const auto centreY = inner.getCentreY();
        const auto halfHeight = inner.getHeight() * 0.45f;
        const auto width = juce::jmax (1, (int) inner.getWidth());

        g.setColour (colour);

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

    void SliceStrip::paint (juce::Graphics& g)
    {
        g.fillAll (theme::bg);

        const auto count = state.sliceManager.getNumSlices();

        if (count <= 0)
        {
            g.setColour (theme::textFaint);
            g.setFont (theme::monoFont (10.0f));
            g.drawText ("SLICE A SOURCE TO FILL THE STRIP", getLocalBounds(),
                        juce::Justification::centred);
            return;
        }

        for (int i = 0; i < count; ++i)
        {
            auto tile = tileFor (i);
            const auto selected = i == state.getSelectedSlice();
            const auto isHovered = i == hovered;

            auto fill = theme::panelRaised;

            if (selected)
                fill = theme::accent.withAlpha (0.14f);
            else if (isHovered)
                fill = theme::panelRaised.brighter (0.1f);

            g.setColour (fill);
            g.fillRoundedRectangle (tile, 3.0f);

            drawTileWaveform (g, tile, i, selected ? theme::accent : theme::accentCool.withAlpha (0.75f));

            const auto* slice = state.sliceManager.getSlice (i);

            if (slice != nullptr)
            {
                g.setColour (selected ? theme::accent : theme::text);
                g.setFont (theme::monoFont (9.0f));
                g.drawText (juce::String (i + 1).paddedLeft ('0', 2),
                            tile.reduced (4.0f, 1.0f).removeFromTop (11.0f),
                            juce::Justification::centredLeft);

                if (slice->pitch.isTonal())
                {
                    g.setColour (theme::accentCool);
                    g.setFont (theme::monoFont (8.5f));
                    g.drawText (slice->pitch.noteName(),
                                tile.reduced (4.0f, 1.0f).removeFromTop (11.0f),
                                juce::Justification::centredRight);
                }
            }

            g.setColour (selected ? theme::accent : theme::line);
            g.drawRoundedRectangle (tile.reduced (0.5f), 3.0f, selected ? 1.4f : 1.0f);
        }
    }

    void SliceStrip::mouseDown (const juce::MouseEvent& event)
    {
        const auto index = sliceAt (event.position);

        if (index >= 0)
            state.auditionSlice (index);
    }

    void SliceStrip::mouseMove (const juce::MouseEvent& event)
    {
        const auto index = sliceAt (event.position);

        if (index != hovered)
        {
            hovered = index;
            repaint();
        }
    }

    void SliceStrip::mouseExit (const juce::MouseEvent&)
    {
        hovered = -1;
        repaint();
    }

    void SliceStrip::mouseWheelMove (const juce::MouseEvent& event,
                                     const juce::MouseWheelDetails& wheel)
    {
        const auto index = sliceAt (event.position);

        if (index < 0)
            return;

        const auto count = state.sliceManager.getNumSlices();
        const auto next = (index + (wheel.deltaY > 0.0f ? 1 : -1) + count) % count;
        state.selectSlice (next);
        repaint();
    }
}
