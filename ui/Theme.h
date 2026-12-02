#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "AcnaBrandTheme.h"

namespace phraz3::theme
{
    inline  juce::Colour bg          { 0xff0a0b0e };
    inline  juce::Colour panel       { 0xff11141a };
    inline  juce::Colour panelRaised { 0xff191d25 };
    inline  juce::Colour panelDeep   { 0xff0d1015 };
    inline  juce::Colour line        { 0xff242a33 };
    inline  juce::Colour lineBright  { 0xff3a434f };

    inline  juce::Colour text        { 0xffe9edf3 };
    inline  juce::Colour textDim     { 0xff7e8798 };
    inline  juce::Colour textFaint   { 0xff525a67 };

    inline juce::Colour accent      { 0xffc9f75a };
    inline juce::Colour accentCool  { 0xff45dfd1 };
    inline juce::Colour accentWarm  { 0xffff8a3d };
    inline juce::Colour accentViolet{ 0xffb38cff };
    inline juce::Colour danger      { 0xffff5f5f };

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

inline void refreshBrandPalette()
{
    const auto& p = acna::brandtheme::palette();
    bg = p.background;
    panel = p.surface;
    panelRaised = p.surfaceAlt;
    panelDeep = p.backgroundAlt;
    line = p.border;
    lineBright = p.borderStrong;
    text = p.text;
    textDim = p.textMuted;
    textFaint = p.textFaint;
    accent = p.accent;
    accentCool = p.secondary;
    accentWarm = p.accentSoft;
    accentViolet = p.secondaryDim;
    danger = p.danger;
}

inline struct BrandThemeInit
{
    BrandThemeInit()
    {
        acna::brandtheme::initProduct (acna::brandtheme::Product::Phraz3);
        refreshBrandPalette();
        acna::brandtheme::addListener ([] { refreshBrandPalette(); });
    }
} brandThemeInit;
}


