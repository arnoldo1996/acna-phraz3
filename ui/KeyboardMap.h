#pragma once

#include "AppState.h"
#include "Theme.h"

namespace phraz3
{
    /**
        Playable slice keyboard: two octaves starting at C1, with every existing slice
        mapped to a key. Click a key to audition that slice; the wheel shifts octaves.
    */
    class KeyboardMap : public juce::Component
    {
    public:
        explicit KeyboardMap (AppState& state);

        void refresh();

        std::function<void (int octave)> onOctaveChanged;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    private:
        juce::Rectangle<int> getKeyboardArea() const;
        int getStartNote() const;
        int getWhiteKeyCount() const;
        int whiteIndexBefore (int note) const;
        juce::Rectangle<float> whiteKeyFor (int whiteIndex) const;
        juce::Rectangle<float> blackKeyFor (int note) const;
        int noteAt (juce::Point<float> point) const;
        void auditionNote (int note);
        static bool isBlackNote (int note) noexcept;

        AppState& state;
        int octave = 0;
        int hoveredNote = -1;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KeyboardMap)
    };
}
