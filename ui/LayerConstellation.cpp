#include "LayerConstellation.h"

namespace phraz3
{
    namespace
    {
        juce::Colour layerColour (int slot)
        {
            switch (slot % 4)
            {
                case 0:  return theme::accent;
                case 1:  return theme::accentCool;
                case 2:  return theme::accentWarm;
                default: return theme::accentViolet;
            }
        }
    }

    LayerConstellation::LayerConstellation (AppState& stateIn)
        : state (stateIn)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void LayerConstellation::refresh()
    {
        repaint();
    }

    juce::Rectangle<float> LayerConstellation::orbitFor (int slot) const
    {
        auto content = getLocalBounds().toFloat().reduced (8.0f);
        content.removeFromTop (14.0f);

        const auto radius = juce::jmin (content.getHeight() * 0.34f,
                                        content.getWidth() * 0.105f);
        const auto centreX = content.getX() + content.getWidth() * (0.13f + 0.246f * (float) slot);
        const auto centreY = content.getCentreY()
                               + ((slot % 2) == 0 ? -radius * 0.18f : radius * 0.18f);

        return { centreX - radius, centreY - radius, radius * 2.0f, radius * 2.0f };
    }

    int LayerConstellation::slotAt (juce::Point<float> point) const
    {
        for (int slot = 0; slot < LayerStack::maxLayers; ++slot)
        {
            auto orbit = orbitFor (slot);

            if (orbit.expanded (4.0f).contains (point))
                return slot;
        }

        return -1;
    }

    void LayerConstellation::drawWaveRing (juce::Graphics& g, juce::Rectangle<float> orbit,
                                           const AudioSource& source, juce::Colour colour) const
    {
        const auto& peaks = source.getPeaks();

        if (peaks.empty())
            return;

        const auto centre = orbit.getCentre();
        const auto radius = orbit.getWidth() * 0.5f;
        const auto inner = radius * 0.58f;
        const auto amplitude = radius * 0.30f;
        constexpr int points = 144;

        g.setColour (colour.withAlpha (0.62f));

        for (int i = 0; i < points; ++i)
        {
            const auto t = (float) i / (float) points;
            const auto angle = juce::MathConstants<float>::twoPi * t
                                 - juce::MathConstants<float>::halfPi;
            const auto peakIndex = juce::jlimit (0, (int) peaks.size() - 1,
                                                 (int) (t * (float) peaks.size()));
            const auto& peak = peaks[(size_t) peakIndex];
            const auto level = juce::jlimit (0.03f, 1.0f,
                                             juce::jmax (std::abs (peak.minValue),
                                                         std::abs (peak.maxValue)));
            const auto direction = juce::Point<float> (std::cos (angle), std::sin (angle));

            g.drawLine ({ centre + direction * inner,
                          centre + direction * (inner + amplitude * level) }, 1.0f);
        }
    }

    void LayerConstellation::paint (juce::Graphics& g)
    {
        theme::drawPanel (g, getLocalBounds(), "LAYER CONSTELLATION");

        // Constellation lines between loaded layers.
        g.setColour (theme::lineBright.withAlpha (0.45f));

        for (int slot = 0; slot < LayerStack::maxLayers - 1; ++slot)
        {
            if (state.layerStack.getLayer (slot).isEmpty()
                 || state.layerStack.getLayer (slot + 1).isEmpty())
                continue;

            g.drawLine ({ orbitFor (slot).getCentre(), orbitFor (slot + 1).getCentre() }, 0.8f);
        }

        for (int slot = 0; slot < LayerStack::maxLayers; ++slot)
        {
            const auto& layer = state.layerStack.getLayer (slot);
            const auto orbit = orbitFor (slot);
            const auto colour = layerColour (slot);
            const auto isHovered = slot == hovered;
            const auto hasLayer = ! layer.isEmpty();

            if (! hasLayer)
            {
                g.setColour (dropSlot == slot && draggingOver
                                 ? colour.withAlpha (0.7f)
                                 : theme::line.withAlpha (isHovered ? 0.9f : 0.55f));
                g.drawEllipse (orbit.reduced (0.5f), isHovered ? 1.6f : 1.0f);

                g.setColour (isHovered ? theme::textDim : theme::textFaint);
                g.setFont (theme::displayFont (24.0f));
                g.drawText ("+", orbit.withTrimmedBottom (18.0f).toNearestInt(),
                            juce::Justification::centred);

                g.setFont (theme::monoFont (8.0f));
                g.drawText ("ADD SAMPLE",
                            orbit.withTop (orbit.getBottom() - 18.0f).toNearestInt(),
                            juce::Justification::centred);
                continue;
            }

            g.setColour (colour.withAlpha (isHovered ? 0.10f : 0.05f));
            g.fillEllipse (orbit);

            g.setColour (colour.withAlpha (isHovered ? 0.85f : 0.40f));
            g.drawEllipse (orbit.reduced (0.5f), isHovered ? 2.0f : 1.2f);

            g.setColour (colour.withAlpha (0.15f));
            g.drawEllipse (orbit.reduced (orbit.getWidth() * 0.22f), 0.8f);

            drawWaveRing (g, orbit, *layer.source, colour);

            // Dark band keeps the layer identity readable over the waveform ring.
            g.setColour (theme::bg.withAlpha (0.78f));
            g.fillRoundedRectangle (orbit.withSizeKeepingCentre (orbit.getWidth() * 0.78f,
                                                                 orbit.getHeight() * 0.34f),
                                    6.0f);

            // Layer number and identity.
            auto textArea = orbit.reduced (orbit.getWidth() * 0.20f);
            auto centreArea = textArea.withSizeKeepingCentre (textArea.getWidth(), 44.0f);

            g.setColour (colour);
            g.setFont (theme::displayFont (20.0f));
            g.drawText (juce::String (slot + 1).paddedLeft ('0', 2),
                        centreArea.removeFromTop (24.0f).toNearestInt(),
                        juce::Justification::centred);

            g.setColour (theme::text);
            g.setFont (theme::monoFont (8.5f));
            g.drawFittedText (layer.source->getNameWithoutExtension(),
                              centreArea.removeFromTop (12.0f).toNearestInt(),
                              juce::Justification::centred, 1);

            if (layer.tempo.valid || layer.key.valid)
            {
                auto meta = juce::String();

                if (layer.tempo.valid)
                    meta << juce::String (layer.tempo.bpm, 1) << " BPM";

                if (layer.key.valid)
                    meta << (meta.isNotEmpty() ? "  " : "") << layer.key.toString();

                g.setColour (theme::textDim);
                g.setFont (theme::monoFont (8.0f));
                g.drawFittedText (meta, centreArea.removeFromTop (12.0f).toNearestInt(),
                                  juce::Justification::centred, 1);
            }

            if (layer.mute)
            {
                g.setColour (theme::danger);
                g.setFont (theme::monoFont (8.0f));
                g.drawText ("MUTED", orbit.reduced (8.0f).removeFromTop (14.0f).toNearestInt(),
                            juce::Justification::centredRight);
            }
        }
    }

    void LayerConstellation::mouseDown (const juce::MouseEvent& event)
    {
        const auto slot = slotAt (event.position);

        if (slot < 0)
            return;

        if (state.layerStack.getLayer (slot).isEmpty())
        {
            if (onLoadRequested)
                onLoadRequested (slot);
        }
        else if (onLayerClicked)
        {
            onLayerClicked (slot);
        }
    }

    void LayerConstellation::mouseMove (const juce::MouseEvent& event)
    {
        const auto slot = slotAt (event.position);

        if (slot != hovered)
        {
            hovered = slot;
            repaint();
        }
    }

    void LayerConstellation::mouseExit (const juce::MouseEvent&)
    {
        hovered = -1;
        repaint();
    }

    void LayerConstellation::mouseWheelMove (const juce::MouseEvent& event,
                                             const juce::MouseWheelDetails& wheel)
    {
        const auto slot = slotAt (event.position);

        if (slot < 0)
            return;

        auto& layer = state.layerStack.getLayer (slot);

        if (layer.isEmpty())
            return;

        layer.gainDb = juce::jlimit (-24.0f, 6.0f,
                                     layer.gainDb + (wheel.deltaY > 0.0f ? 1.0f : -1.0f));
        state.setStatus ("Layer " + juce::String (slot + 1) + " gain "
                          + juce::String (layer.gainDb, 1) + " dB");
        state.sendChangeMessage();
    }

    bool LayerConstellation::isInterestedInFileDrag (const juce::StringArray& files)
    {
        for (const auto& path : files)
        {
            const auto extension = juce::File (path).getFileExtension().toLowerCase();

            if (extension == ".wav" || extension == ".aif" || extension == ".aiff"
                 || extension == ".flac")
                return true;
        }

        return false;
    }

    void LayerConstellation::fileDragEnter (const juce::StringArray&, int x, int y)
    {
        draggingOver = true;
        dropSlot = slotAt ({ (float) x, (float) y });
        repaint();
    }

    void LayerConstellation::fileDragExit (const juce::StringArray&)
    {
        draggingOver = false;
        dropSlot = -1;
        repaint();
    }

    void LayerConstellation::filesDropped (const juce::StringArray& files, int x, int y)
    {
        draggingOver = false;

        auto slot = slotAt ({ (float) x, (float) y });
        dropSlot = -1;

        for (const auto& path : files)
        {
            juce::String error;

            if (! state.addLayerFile (juce::File (path), error, slot))
            {
                state.setStatus (error);
                state.sendChangeMessage();
                break;
            }

            slot = -1;  // subsequent files use the next free slot
        }

        repaint();
    }
}
