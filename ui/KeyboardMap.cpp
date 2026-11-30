#include "KeyboardMap.h"

namespace phraz3
{
    namespace
    {
        constexpr int kSliceBaseNote = 36;    // C1
        constexpr int kNumNotes = 25;         // two octaves plus the top C
    }

    KeyboardMap::KeyboardMap (AppState& stateIn)
        : state (stateIn)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void KeyboardMap::refresh()
    {
        repaint();
    }

    bool KeyboardMap::isBlackNote (int note) noexcept
    {
        const auto pitchClass = ((note % 12) + 12) % 12;

        return pitchClass == 1 || pitchClass == 3 || pitchClass == 6
                 || pitchClass == 8 || pitchClass == 10;
    }

    int KeyboardMap::getStartNote() const
    {
        return kSliceBaseNote + octave * 12;
    }

    int KeyboardMap::getWhiteKeyCount() const
    {
        auto count = 0;

        for (int note = getStartNote(); note < getStartNote() + kNumNotes; ++note)
            if (! isBlackNote (note))
                ++count;

        return juce::jmax (1, count);
    }

    int KeyboardMap::whiteIndexBefore (int note) const
    {
        auto count = 0;

        for (int candidate = getStartNote(); candidate < note; ++candidate)
            if (! isBlackNote (candidate))
                ++count;

        return count;
    }

    juce::Rectangle<int> KeyboardMap::getKeyboardArea() const
    {
        auto area = getLocalBounds().reduced (10);
        area.removeFromTop (20);
        area.removeFromBottom (26);

        if (area.getHeight() > 210)
            area = area.withSizeKeepingCentre (area.getWidth(), 210);

        return area;
    }

    juce::Rectangle<float> KeyboardMap::whiteKeyFor (int whiteIndex) const
    {
        const auto area = getKeyboardArea().toFloat();
        const auto width = area.getWidth() / (float) getWhiteKeyCount();

        return { area.getX() + width * (float) whiteIndex, area.getY(), width, area.getHeight() };
    }

    juce::Rectangle<float> KeyboardMap::blackKeyFor (int note) const
    {
        const auto area = getKeyboardArea().toFloat();
        const auto width = area.getWidth() / (float) getWhiteKeyCount();
        const auto whiteBefore = whiteIndexBefore (note);

        return { area.getX() + width * (float) whiteBefore - width * 0.34f,
                 area.getY(), width * 0.68f, area.getHeight() * 0.62f };
    }

    int KeyboardMap::noteAt (juce::Point<float> point) const
    {
        for (int note = getStartNote(); note < getStartNote() + kNumNotes; ++note)
            if (isBlackNote (note) && blackKeyFor (note).contains (point))
                return note;

        for (int note = getStartNote(); note < getStartNote() + kNumNotes; ++note)
        {
            if (isBlackNote (note))
                continue;

            if (whiteKeyFor (whiteIndexBefore (note)).contains (point))
                return note;
        }

        return -1;
    }

    void KeyboardMap::paint (juce::Graphics& g)
    {
        theme::drawPanel (g, getLocalBounds(), "KEYBOARD");

        auto caption = getLocalBounds().reduced (10).removeFromTop (14);
        g.setColour (theme::textFaint);
        g.setFont (theme::monoFont (8.5f));
        g.drawText ("SLICE MAP  -  C1 UPWARD  -  WHEEL CHANGES OCTAVE",
                    caption, juce::Justification::centredRight);

        const auto numSlices = state.sliceManager.getNumSlices();
        const auto startNote = getStartNote();

        const auto whiteIdle = juce::Colour (0xffc7ced9);
        const auto whiteLive = whiteIdle.interpolatedWith (theme::accentCool, 0.42f);
        const auto blackIdle = juce::Colour (0xff141820);
        const auto blackLive = blackIdle.interpolatedWith (theme::accent, 0.62f);

        // White keys.
        for (int note = startNote; note < startNote + kNumNotes; ++note)
        {
            if (isBlackNote (note))
                continue;

            const auto slice = note - kSliceBaseNote;
            const auto hasSlice = juce::isPositiveAndBelow (slice, numSlices);
            const auto rect = whiteKeyFor (whiteIndexBefore (note)).reduced (0.6f, 0.0f);
            const auto isHovered = note == hoveredNote;

            auto fill = hasSlice ? whiteLive : whiteIdle;

            if (isHovered)
                fill = fill.brighter (0.12f);

            g.setColour (fill);
            g.fillRect (rect);

            g.setColour (theme::bg.withAlpha (0.55f));
            g.drawRect (rect, 1.0f);

            g.setColour (hasSlice ? theme::bg : theme::bg.withAlpha (0.55f));
            g.setFont (theme::monoFont (7.5f));
            g.drawText (juce::MidiMessage::getMidiNoteName (note, true, true, 3),
                        rect.withTop (rect.getBottom() - 13.0f).toNearestInt(),
                        juce::Justification::centred);

            if (hasSlice)
            {
                g.setColour (theme::bg);
                g.setFont (theme::displayFont (10.0f));
                g.drawText (juce::String (slice + 1),
                            rect.withTrimmedBottom (14.0f).withTrimmedTop (6.0f).toNearestInt(),
                            juce::Justification::centredTop);
            }

            if (isHovered)
            {
                g.setColour (theme::accent);
                g.drawRect (rect, 1.6f);
            }
        }

        // Black keys.
        for (int note = startNote; note < startNote + kNumNotes; ++note)
        {
            if (! isBlackNote (note))
                continue;

            const auto slice = note - kSliceBaseNote;
            const auto hasSlice = juce::isPositiveAndBelow (slice, numSlices);
            const auto rect = blackKeyFor (note).reduced (0.4f, 0.0f);
            const auto isHovered = note == hoveredNote;

            auto fill = hasSlice ? blackLive : blackIdle;

            if (isHovered)
                fill = fill.brighter (0.22f);

            g.setColour (fill);
            g.fillRect (rect);

            g.setColour (hasSlice ? theme::accent : theme::lineBright);
            g.drawRect (rect, 1.0f);

            if (hasSlice)
            {
                g.setColour (theme::bg);
                g.setFont (theme::monoFont (7.0f));
                g.drawText (juce::String (slice + 1),
                            rect.withTop (rect.getBottom() - 12.0f).toNearestInt(),
                            juce::Justification::centred);
            }

            if (isHovered)
            {
                g.setColour (theme::accent);
                g.drawRect (rect, 1.6f);
            }
        }

        auto footer = getLocalBounds().reduced (10).removeFromBottom (18);
        g.setColour (theme::textFaint);
        g.setFont (theme::monoFont (8.0f));
        g.drawText (juce::String (numSlices) + " SLICES  |  MIDI NOTES "
                     + juce::MidiMessage::getMidiNoteName (startNote, true, true, 3)
                     + " - "
                     + juce::MidiMessage::getMidiNoteName (startNote + 24, true, true, 3),
                    footer, juce::Justification::centredLeft);

        g.drawText ("OCTAVE " + juce::String (octave + 1) + " / 5",
                    footer, juce::Justification::centredRight);
    }

    void KeyboardMap::mouseDown (const juce::MouseEvent& event)
    {
        auditionNote (noteAt (event.position));
    }

    void KeyboardMap::auditionNote (int note)
    {
        if (note < 0)
            return;

        const auto slice = note - kSliceBaseNote;

        if (! juce::isPositiveAndBelow (slice, state.sliceManager.getNumSlices()))
        {
            state.setStatus ("No slice at " + juce::MidiMessage::getMidiNoteName (note, true, true, 3)
                              + ".");
            state.sendChangeMessage();
            return;
        }

        state.auditionSlice (slice);
    }

    void KeyboardMap::mouseMove (const juce::MouseEvent& event)
    {
        const auto note = noteAt (event.position);

        if (note != hoveredNote)
        {
            hoveredNote = note;
            repaint();
        }
    }

    void KeyboardMap::mouseExit (const juce::MouseEvent&)
    {
        hoveredNote = -1;
        repaint();
    }

    void KeyboardMap::mouseWheelMove (const juce::MouseEvent&,
                                      const juce::MouseWheelDetails& wheel)
    {
        const auto next = juce::jlimit (0, 4, octave + (wheel.deltaY > 0.0f ? 1 : -1));

        if (next == octave)
            return;

        octave = next;
        state.setStatus ("Keyboard octave " + juce::String (octave + 1) + ".");
        state.sendChangeMessage();

        if (onOctaveChanged)
            onOctaveChanged (octave);
    }
}
