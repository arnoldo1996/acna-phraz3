#pragma once

#include "Theme.h"

namespace phraz3
{
    class PhrazLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        PhrazLookAndFeel();

        void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                               float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                               juce::Slider&) override;

        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                                   bool shouldDrawButtonAsHighlighted,
                                   bool shouldDrawButtonAsDown) override;

        juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
        juce::Font getLabelFont (juce::Label&) override;
        juce::Font getComboBoxFont (juce::ComboBox&) override;

        void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                           int buttonX, int buttonY, int buttonW, int buttonH,
                           juce::ComboBox&) override;
    };

    /**
        Compact labelled rotary control used across the instrument.
    */
    class Knob : public juce::Component
    {
    public:
        Knob (const juce::String& name, double minimum, double maximum, double value,
              double interval = 0.01);

        void setValue (double value, juce::NotificationType notification = juce::dontSendNotification);
        double getValue() const                        { return slider.getValue(); }

        void setSuffix (juce::String text)             { suffix = std::move (text); repaint(); }
        void setDecimals (int digits)                  { decimals = digits; repaint(); }
        void setValueDisplay (juce::String text)       { customText = std::move (text); repaint(); }
        void clearValueDisplay()                       { customText.clear(); repaint(); }
        void setSkewFactorFromMidPoint (double midpoint) { slider.setSkewFactorFromMidPoint (midpoint); }

        std::function<void (double)> onChange;

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        juce::String formatValue() const;

        juce::Slider slider;
        juce::String name, suffix, customText;
        int decimals = 2;
    };
}
