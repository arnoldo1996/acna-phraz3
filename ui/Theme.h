#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace phraz3::theme
{
    inline const juce::Colour bg          { 0xff0a0b0e };
    inline const juce::Colour panel       { 0xff11141a };
    inline const juce::Colour panelRaised { 0xff191d25 };
    inline const juce::Colour panelDeep   { 0xff0d1015 };
    inline const juce::Colour line        { 0xff242a33 };
    inline const juce::Colour lineBright  { 0xff3a434f };

    inline const juce::Colour text        { 0xffe9edf3 };
    inline const juce::Colour textDim     { 0xff7e8798 };
    inline const juce::Colour textFaint   { 0xff525a67 };

    inline const juce::Colour accent      { 0xffc9f75a };
    inline const juce::Colour accentCool  { 0xff45dfd1 };
    inline const juce::Colour accentWarm  { 0xffff8a3d };
    inline const juce::Colour accentViolet{ 0xffb38cff };
    inline const juce::Colour danger      { 0xffff5f5f };

    inline juce::Font displayFont (float height)
    {
        return juce::Font (juce::FontOptions (height).withStyle ("Bold"));
    }

    inline juce::Font bodyFont (float height)
    {
        return juce::Font (juce::FontOptions (height));
    }

    inline juce::Font monoFont (float height)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(),
                                              height, juce::Font::plain));
    }

    inline void drawPanel (juce::Graphics& g, juce::Rectangle<int> bounds,
                           const juce::String& title = {})
    {
        const auto area = bounds.toFloat();

        g.setColour (panel);
        g.fillRoundedRectangle (area, 6.0f);

        g.setColour (line);
        g.drawRoundedRectangle (area.reduced (0.5f), 6.0f, 1.0f);

        if (title.isNotEmpty())
        {
            g.setColour (textDim);
            g.setFont (monoFont (10.0f));
            g.drawText (title.toUpperCase(), bounds.reduced (10, 6).removeFromTop (14),
                        juce::Justification::centredLeft);
        }
    }

    inline void drawTag (juce::Graphics& g, juce::Rectangle<int> bounds, const juce::String& label,
                         juce::Colour colour)
    {
        g.setColour (colour.withAlpha (0.14f));
        g.fillRoundedRectangle (bounds.toFloat(), 3.0f);

        g.setColour (colour);
        g.setFont (monoFont (9.5f));
        g.drawText (label, bounds, juce::Justification::centred);
    }
}
