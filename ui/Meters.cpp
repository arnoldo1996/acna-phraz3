#include "Meters.h"

namespace phraz3
{
    void LevelMeter::setLevel (float newLevel)
    {
        level = juce::jlimit (0.0f, 1.0f, newLevel);

        if (level >= peak)
        {
            peak = level;
            peakHoldFrames = 30;
        }
        else if (peakHoldFrames > 0)
        {
            --peakHoldFrames;
        }
        else
        {
            peak *= 0.92f;
        }

        repaint();
    }

    void LevelMeter::paint (juce::Graphics& g)
    {
        auto bounds = getLocalBounds().toFloat().reduced (0.5f);

        g.setColour (theme::panelDeep);
        g.fillRoundedRectangle (bounds, 3.0f);

        juce::ColourGradient gradient (theme::accent, bounds.getX(), 0.0f,
                                       theme::danger, bounds.getRight(), 0.0f, false);
        gradient.addColour (0.72, theme::accent);

        auto filled = bounds.reduced (1.0f);
        filled.setWidth (juce::jmax (0.0f, filled.getWidth() * level));

        if (filled.getWidth() > 1.0f)
        {
            g.setGradientFill (gradient);
            g.fillRoundedRectangle (filled, 2.0f);
        }

        if (peak > 0.005f)
        {
            const auto x = bounds.getX() + 1.0f + (bounds.getWidth() - 2.0f) * peak;
            g.setColour (peak > 0.97f ? theme::danger : theme::text);
            g.drawVerticalLine ((int) x, bounds.getY() + 1.0f, bounds.getBottom() - 1.0f);
        }

        g.setColour (theme::line);
        g.drawRoundedRectangle (bounds, 3.0f, 1.0f);
    }

    //==========================================================================
    ScopeDisplay::ScopeDisplay (PhrasePlayer& playerIn)
        : player (playerIn)
    {
        setInterceptsMouseClicks (false, false);
    }

    void ScopeDisplay::refresh()
    {
        const auto numSamples = juce::jmax (64, getWidth() * 2);

        if ((int) samples.size() != numSamples)
            samples.resize ((size_t) numSamples);

        player.fillScope (samples.data(), numSamples);
        repaint();
    }

    void ScopeDisplay::resized()
    {
        samples.assign ((size_t) juce::jmax (64, getWidth() * 2), 0.0f);
    }

    void ScopeDisplay::paint (juce::Graphics& g)
    {
        auto bounds = getLocalBounds().toFloat();

        g.setColour (theme::panelDeep);
        g.fillRoundedRectangle (bounds, 4.0f);

        g.setColour (theme::line);
        g.drawRoundedRectangle (bounds.reduced (0.5f), 4.0f, 1.0f);

        const auto plot = bounds.reduced (4.0f, 3.0f);
        g.setColour (theme::line.withAlpha (0.7f));
        g.drawHorizontalLine ((int) plot.getCentreY(), plot.getX(), plot.getRight());

        if (samples.size() < 4)
            return;

        juce::Path path;
        const auto centreY = plot.getCentreY();
        const auto halfHeight = plot.getHeight() * 0.46f;

        for (int i = 0; i < (int) samples.size(); ++i)
        {
            const auto x = plot.getX() + plot.getWidth() * (float) i / (float) (samples.size() - 1);
            const auto y = centreY - juce::jlimit (-1.0f, 1.0f, samples[(size_t) i]) * halfHeight;

            if (i == 0)
                path.startNewSubPath (x, y);
            else
                path.lineTo (x, y);
        }

        g.setColour (theme::accentCool.withAlpha (0.28f));
        g.strokePath (path, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved));

        g.setColour (theme::accentCool);
        g.strokePath (path, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved));
    }
}
