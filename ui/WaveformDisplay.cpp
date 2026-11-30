#include "WaveformDisplay.h"

namespace phraz3
{
    WaveformDisplay::WaveformDisplay()
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void WaveformDisplay::setSource (AudioSource::Ptr newSource)
    {
        source = std::move (newSource);
        repaint();
    }

    void WaveformDisplay::setSlices (const std::vector<Slice>& newSlices)
    {
        slices = newSlices;
        repaint();
    }

    void WaveformDisplay::setSelectedSlice (int index)
    {
        if (selectedSlice == index)
            return;

        selectedSlice = index;
        repaint();
    }

    void WaveformDisplay::setPlayheadNormalised (double normalised)
    {
        if (std::abs (normalised - playhead) < 1.0e-4)
            return;

        playhead = normalised;
        repaint();
    }

    void WaveformDisplay::setMarkersVisible (bool shouldShow)
    {
        markersVisible = shouldShow;
        repaint();
    }

    void WaveformDisplay::setRangeSelectionEnabled (bool shouldEnable)
    {
        rangeSelectionEnabled = shouldEnable;
    }

    void WaveformDisplay::setSnapSamples (int samplesPerGridStep)
    {
        snapSamples = juce::jmax (0, samplesPerGridStep);
    }

    int WaveformDisplay::snapSample (int sample) const
    {
        if (snapSamples <= 0)
            return sample;

        return (int) std::lround ((double) sample / (double) snapSamples) * snapSamples;
    }

    int WaveformDisplay::hitTestEdge (float x, bool& isStartEdge) const
    {
        if (source == nullptr || slices.empty())
            return -1;

        const auto area = getWaveArea();
        const auto numSamples = juce::jmax (1, source->getNumSamples());

        auto testSlice = [&] (int index) -> bool
        {
            const auto& slice = slices[(size_t) index];
            const auto startX = area.getX() + (float) slice.startSample / (float) numSamples * area.getWidth();
            const auto endX = area.getX() + (float) slice.endSample / (float) numSamples * area.getWidth();

            if (std::abs (x - startX) <= 6.0f)
            {
                isStartEdge = true;
                return true;
            }

            if (std::abs (x - endX) <= 6.0f)
            {
                isStartEdge = false;
                return true;
            }

            return false;
        };

        if (juce::isPositiveAndBelow (selectedSlice, (int) slices.size()) && testSlice (selectedSlice))
            return selectedSlice;

        for (int i = 0; i < (int) slices.size(); ++i)
            if (i != selectedSlice && testSlice (i))
                return i;

        return -1;
    }

    void WaveformDisplay::setEmptyMessage (juce::String message)
    {
        emptyMessage = std::move (message);
        repaint();
    }

    juce::Rectangle<int> WaveformDisplay::getWaveArea() const
    {
        return getLocalBounds().reduced (8).withTrimmedTop (16).withTrimmedBottom (4);
    }

    double WaveformDisplay::xToNormalised (float x) const
    {
        const auto area = getWaveArea();

        if (area.getWidth() <= 0)
            return 0.0;

        return juce::jlimit (0.0, 1.0, (double) (x - (float) area.getX()) / (double) area.getWidth());
    }

    int WaveformDisplay::normalisedToSample (double normalised) const
    {
        if (source == nullptr)
            return 0;

        return juce::jlimit (0, juce::jmax (0, source->getNumSamples() - 1),
                             (int) (normalised * (double) source->getNumSamples()));
    }

    int WaveformDisplay::sliceAtX (float x) const
    {
        if (source == nullptr)
            return -1;

        const auto sample = normalisedToSample (xToNormalised (x));

        for (int i = 0; i < (int) slices.size(); ++i)
            if (sample >= slices[(size_t) i].startSample && sample < slices[(size_t) i].endSample)
                return i;

        return -1;
    }

    void WaveformDisplay::paint (juce::Graphics& g)
    {
        const auto bounds = getLocalBounds().toFloat();

        g.setColour (theme::panelDeep);
        g.fillRoundedRectangle (bounds, 6.0f);

        g.setColour (theme::line);
        g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);

        if (source == nullptr || source->getNumSamples() <= 0)
        {
            g.setColour (theme::textFaint);
            g.setFont (theme::monoFont (11.0f));
            g.drawText (emptyMessage, getLocalBounds(), juce::Justification::centred);
            return;
        }

        auto area = getLocalBounds().reduced (8);
        auto ruler = area.removeFromTop (14);
        area.removeFromBottom (2);

        const auto seconds = source->getLengthSeconds();
        const auto pixelsPerSecond = seconds > 0.0 ? (double) area.getWidth() / seconds : 0.0;

        // Time ruler.
        double tickStep = 1.0;

        if (pixelsPerSecond > 0.0)
        {
            const double candidates[] { 0.1, 0.25, 0.5, 1.0, 2.0, 5.0, 10.0, 15.0, 30.0, 60.0 };

            for (auto candidate : candidates)
            {
                if (candidate * pixelsPerSecond >= 46.0)
                {
                    tickStep = candidate;
                    break;
                }

                tickStep = candidate;
            }
        }

        g.setFont (theme::monoFont (9.0f));

        for (double time = 0.0; time <= seconds + 1.0e-6; time += tickStep)
        {
            const auto x = area.getX() + (int) (time * pixelsPerSecond);

            if (x > area.getRight())
                break;

            g.setColour (theme::line.withAlpha (0.7f));
            g.drawVerticalLine (x, (float) area.getY(), (float) area.getBottom());

            g.setColour (theme::textFaint);
            g.drawText (juce::String (time, tickStep < 1.0 ? 1 : 0) + "s",
                        x + 3, ruler.getY(), 40, ruler.getHeight(),
                        juce::Justification::centredLeft);
        }

        g.saveState();
        g.reduceClipRegion (area);

        const auto centreY = (float) area.getCentreY();
        const auto halfHeight = (float) area.getHeight() * 0.47f;

        g.setColour (theme::line.withAlpha (0.8f));
        g.drawHorizontalLine (area.getCentreY(), (float) area.getX(), (float) area.getRight());

        // Waveform.
        const auto& peaks = source->getPeaks();
        const auto samplesPerPeak = juce::jmax (1, source->getSamplesPerPeak());
        const auto numSamples = source->getNumSamples();

        g.setColour (theme::accentCool.withAlpha (0.78f));

        for (int px = 0; px < area.getWidth(); ++px)
        {
            const auto fromSample = (int) ((double) px / (double) area.getWidth() * numSamples);
            const auto toSample = (int) ((double) (px + 1) / (double) area.getWidth() * numSamples);

            const auto firstPeak = juce::jlimit (0, juce::jmax (0, (int) peaks.size() - 1),
                                                 fromSample / samplesPerPeak);
            const auto lastPeak = juce::jlimit (firstPeak, juce::jmax (0, (int) peaks.size() - 1),
                                                toSample / samplesPerPeak);

            float low = 0.0f, high = 0.0f;

            for (int p = firstPeak; p <= lastPeak; ++p)
            {
                low = juce::jmin (low, peaks[(size_t) p].minValue);
                high = juce::jmax (high, peaks[(size_t) p].maxValue);
            }

            const auto top = centreY - high * halfHeight;
            const auto bottom = centreY - low * halfHeight;

            g.drawVerticalLine (area.getX() + px, top, juce::jmax (bottom, top + 1.0f));
        }

        // Slice markers.
        if (markersVisible)
        {
            for (int i = 0; i < (int) slices.size(); ++i)
            {
                const auto& slice = slices[(size_t) i];
                const auto x0 = area.getX() + (int) ((double) slice.startSample / numSamples * area.getWidth());
                const auto x1 = area.getX() + (int) ((double) slice.endSample / numSamples * area.getWidth());

                if (i == selectedSlice)
                {
                    g.setColour (theme::accent.withAlpha (0.10f));
                    g.fillRect (juce::Rectangle<int>::leftTopRightBottom (x0, area.getY(),
                                                                          juce::jmax (x0 + 1, x1), area.getBottom()));
                }

                g.setColour (i == selectedSlice ? theme::accent
                                                : theme::lineBright.withAlpha (0.55f));
                g.drawVerticalLine (x0, (float) area.getY(), (float) area.getBottom());

                if (i == selectedSlice)
                {
                    // Grab handles on the selected slice's edges.
                    const auto handleTop = juce::Rectangle<int> (x0 - 3, area.getY(), 6, 12);
                    const auto handleBottom = juce::Rectangle<int> (x0 - 3, area.getBottom() - 12, 6, 12);

                    g.setColour (theme::accent);
                    g.fillRoundedRectangle (handleTop.toFloat(), 2.0f);
                    g.fillRoundedRectangle (handleBottom.toFloat(), 2.0f);

                    const auto endX = area.getX() + (int) ((double) slice.endSample / numSamples * area.getWidth());

                    g.fillRoundedRectangle (juce::Rectangle<int> (endX - 3, area.getY(), 6, 12).toFloat(), 2.0f);
                    g.fillRoundedRectangle (juce::Rectangle<int> (endX - 3, area.getBottom() - 12, 6, 12).toFloat(), 2.0f);
                }

                if (x1 - x0 > 22)
                {
                    g.setColour (i == selectedSlice ? theme::accent : theme::textFaint);
                    g.setFont (theme::monoFont (8.5f));
                    g.drawText (juce::String (i + 1), x0 + 3, area.getY() + 2, 24, 10,
                                juce::Justification::centredLeft);
                }
            }
        }

        // Pending manual range.
        if (dragging)
        {
            const auto x0 = area.getX() + (int) (dragStart * area.getWidth());
            const auto x1 = area.getX() + (int) (dragEnd * area.getWidth());

            g.setColour (theme::accent.withAlpha (0.22f));
            g.fillRect (juce::Rectangle<int>::leftTopRightBottom (juce::jmin (x0, x1), area.getY(),
                                                                  juce::jmax (x0, x1), area.getBottom()));
        }

        if (playhead >= 0.0)
        {
            const auto x = area.getX() + (int) (juce::jlimit (0.0, 1.0, playhead) * area.getWidth());

            g.setColour (theme::accent);
            g.drawVerticalLine (x, (float) area.getY(), (float) area.getBottom());

            g.setColour (theme::accent.withAlpha (0.18f));
            g.drawVerticalLine (x - 1, (float) area.getY(), (float) area.getBottom());
        }

        g.restoreState();
    }

    void WaveformDisplay::mouseDown (const juce::MouseEvent& event)
    {
        if (source == nullptr)
            return;

        dragStart = xToNormalised ((float) event.position.x);
        dragEnd = dragStart;
        dragging = false;
        edgeSlice = -1;

        if (event.mods.isPopupMenu())
            return;

        bool isStartEdge = false;
        const auto edge = hitTestEdge ((float) event.position.x, isStartEdge);

        if (edge >= 0)
        {
            edgeSlice = edge;
            edgeIsStart = isStartEdge;
            return;
        }

        const auto hit = sliceAtX ((float) event.position.x);

        if (hit >= 0 && onSliceClicked)
            onSliceClicked (hit);
    }

    void WaveformDisplay::mouseDrag (const juce::MouseEvent& event)
    {
        if (source == nullptr)
            return;

        if (edgeSlice >= 0 && juce::isPositiveAndBelow (edgeSlice, (int) slices.size()))
        {
            const auto& slice = slices[(size_t) edgeSlice];
            const auto minimum = juce::jmax (32, (int) (kMinSliceSeconds * source->getSampleRate()));
            const auto target = snapSample (normalisedToSample (xToNormalised ((float) event.position.x)));

            auto start = slice.startSample;
            auto end = slice.endSample;

            if (edgeIsStart)
                start = juce::jlimit (0, end - minimum, target);
            else
                end = juce::jlimit (start + minimum, source->getNumSamples(), target);

            if (onSliceEdited)
                onSliceEdited (edgeSlice, start, end);

            return;
        }

        if (! rangeSelectionEnabled)
            return;

        dragEnd = xToNormalised ((float) event.position.x);
        dragging = std::abs (dragEnd - dragStart) > 0.002;

        repaint();
    }

    void WaveformDisplay::mouseUp (const juce::MouseEvent&)
    {
        if (dragging && onRangeSelected)
            onRangeSelected (juce::jmin (dragStart, dragEnd), juce::jmax (dragStart, dragEnd));

        dragging = false;
        edgeSlice = -1;
        repaint();
    }

    void WaveformDisplay::mouseMove (const juce::MouseEvent& event)
    {
        bool isStartEdge = false;

        if (source != nullptr && hitTestEdge ((float) event.position.x, isStartEdge) >= 0)
            setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        else
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void WaveformDisplay::mouseExit (const juce::MouseEvent&)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
}
