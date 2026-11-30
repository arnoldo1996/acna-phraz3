#include "PhrazLookAndFeel.h"

namespace phraz3
{
    PhrazLookAndFeel::PhrazLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, theme::bg);
        setColour (juce::Label::textColourId, theme::text);
        setColour (juce::TextButton::buttonColourId, theme::panelRaised);
        setColour (juce::TextButton::buttonOnColourId, theme::accent);
        setColour (juce::TextButton::textColourOffId, theme::text);
        setColour (juce::TextButton::textColourOnId, theme::bg);
        setColour (juce::ComboBox::backgroundColourId, theme::panelRaised);
        setColour (juce::ComboBox::outlineColourId, theme::line);
        setColour (juce::ComboBox::textColourId, theme::text);
        setColour (juce::ComboBox::arrowColourId, theme::textDim);
        setColour (juce::PopupMenu::backgroundColourId, theme::panelRaised);
        setColour (juce::PopupMenu::textColourId, theme::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, theme::accent.withAlpha (0.25f));
        setColour (juce::PopupMenu::highlightedTextColourId, theme::text);
        setColour (juce::TextEditor::backgroundColourId, theme::panelDeep);
        setColour (juce::TextEditor::textColourId, theme::text);
        setColour (juce::TextEditor::outlineColourId, theme::line);
        setColour (juce::TextEditor::focusedOutlineColourId, theme::accent.withAlpha (0.6f));
        setColour (juce::ListBox::backgroundColourId, theme::panelDeep);
        setColour (juce::ListBox::outlineColourId, theme::line);
        setColour (juce::ScrollBar::thumbColourId, theme::lineBright);
        setColour (juce::TooltipWindow::backgroundColourId, theme::panelRaised);
        setColour (juce::TooltipWindow::textColourId, theme::text);
    }

    void PhrazLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                             float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                             juce::Slider& slider)
    {
        const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (3.0f);
        const auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const auto angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
        const auto thickness = juce::jmax (2.0f, radius * 0.16f);
        const auto arcRadius = radius - thickness * 0.9f;

        juce::Path track;
        track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                             rotaryStartAngle, rotaryEndAngle, true);

        g.setColour (theme::line);
        g.strokePath (track, juce::PathStrokeType (thickness, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));

        if (sliderPos > 0.001f)
        {
            juce::Path value;
            value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                                 rotaryStartAngle, angle, true);

            g.setColour (slider.isEnabled() ? theme::accent : theme::textFaint);
            g.strokePath (value, juce::PathStrokeType (thickness, juce::PathStrokeType::curved,
                                                       juce::PathStrokeType::rounded));
        }

        const auto inner = arcRadius * 0.34f;
        const auto outer = arcRadius * 0.86f;

        g.setColour (slider.isEnabled() ? theme::text : theme::textFaint);
        g.drawLine (centre.x + std::sin (angle) * inner, centre.y - std::cos (angle) * inner,
                    centre.x + std::sin (angle) * outer, centre.y - std::cos (angle) * outer,
                    juce::jmax (1.5f, thickness * 0.65f));
    }

    void PhrazLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                                 const juce::Colour& backgroundColour,
                                                 bool shouldDrawButtonAsHighlighted,
                                                 bool shouldDrawButtonAsDown)
    {
        auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);

        auto fill = backgroundColour;

        if (button.getToggleState())
            fill = theme::accent;
        else if (shouldDrawButtonAsDown)
            fill = theme::panelRaised.brighter (0.18f);
        else if (shouldDrawButtonAsHighlighted)
            fill = fill.brighter (0.09f);

        g.setColour (fill);
        g.fillRoundedRectangle (bounds, 4.0f);

        g.setColour (button.getToggleState() ? theme::accent.brighter (0.15f) : theme::line);
        g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
    }

    juce::Font PhrazLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
    {
        return theme::monoFont (juce::jlimit (10.0f, 13.0f, (float) buttonHeight * 0.42f));
    }

    juce::Font PhrazLookAndFeel::getLabelFont (juce::Label&)
    {
        return theme::bodyFont (12.0f);
    }

    juce::Font PhrazLookAndFeel::getComboBoxFont (juce::ComboBox&)
    {
        return theme::monoFont (11.0f);
    }

    void PhrazLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                         int, int, int, int, juce::ComboBox& box)
    {
        auto bounds = juce::Rectangle<int> (0, 0, width, height).toFloat().reduced (0.5f);

        g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle (bounds, 4.0f);

        g.setColour (box.findColour (juce::ComboBox::outlineColourId));
        g.drawRoundedRectangle (bounds, 4.0f, 1.0f);

        juce::Path arrow;
        const auto cx = (float) width - 14.0f;
        const auto cy = (float) height * 0.5f;
        arrow.startNewSubPath (cx - 4.0f, cy - 2.0f);
        arrow.lineTo (cx, cy + 2.5f);
        arrow.lineTo (cx + 4.0f, cy - 2.0f);

        g.setColour (box.findColour (juce::ComboBox::arrowColourId));
        g.strokePath (arrow, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
    }

    //==============================================================================
    Knob::Knob (const juce::String& nameIn, double minimum, double maximum, double value,
                double interval)
        : name (nameIn)
    {
        slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRange (minimum, maximum, interval);
        slider.setValue (value, juce::dontSendNotification);
        slider.setDoubleClickReturnValue (true, value);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.22f,
                                    juce::MathConstants<float>::pi * 2.78f, true);
        slider.onValueChange = [this]
        {
            repaint();

            if (onChange)
                onChange (slider.getValue());
        };

        addAndMakeVisible (slider);
    }

    void Knob::setValue (double value, juce::NotificationType notification)
    {
        slider.setValue (value, notification);
        repaint();
    }

    juce::String Knob::formatValue() const
    {
        if (customText.isNotEmpty())
            return customText;

        return juce::String (slider.getValue(), decimals) + suffix;
    }

    void Knob::paint (juce::Graphics& g)
    {
        auto bounds = getLocalBounds();

        g.setColour (theme::textDim);
        g.setFont (theme::monoFont (9.0f));
        g.drawText (name, bounds.removeFromTop (12), juce::Justification::centred);

        g.setColour (theme::text);
        g.setFont (theme::monoFont (10.0f));
        g.drawText (formatValue(), bounds.removeFromBottom (12), juce::Justification::centred);
    }

    void Knob::resized()
    {
        auto bounds = getLocalBounds().withTrimmedTop (12).withTrimmedBottom (12);
        const auto size = juce::jmin (bounds.getWidth(), bounds.getHeight());
        slider.setBounds (bounds.withSizeKeepingCentre (size, size));
    }
}
