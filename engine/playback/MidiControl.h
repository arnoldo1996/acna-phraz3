#pragma once

#include "core/Types.h"

namespace phraz3
{
    /** How incoming MIDI is interpreted. */
    enum class MidiTriggerMode
    {
        slices = 0,     // C1 upward triggers slices chromatically
        phrase          // note-on starts the phrase, note-off stops it, note sets transpose
    };

    inline const char* midiTriggerModeName (MidiTriggerMode mode) noexcept
    {
        return mode == MidiTriggerMode::phrase ? "PHRASE" : "SLICES";
    }

    inline MidiTriggerMode midiTriggerModeFromInt (int value) noexcept
    {
        return value == 1 ? MidiTriggerMode::phrase : MidiTriggerMode::slices;
    }

    struct MidiAction
    {
        enum class Type
        {
            none,
            triggerSlice,
            startPhrase,
            stopPhrase
        };

        Type  type = Type::none;
        int   sliceIndex = -1;
        float velocity = 0.8f;
        int   transpose = 0;
    };

    /**
        Pure MIDI decoding so the mapping can be tested without a host or a device.
    */
    class MidiControl
    {
    public:
        static MidiAction decode (const juce::MidiMessage& message,
                                  MidiTriggerMode mode,
                                  int numSlices,
                                  int sliceBaseNote = 36,
                                  int phraseRootNote = 60);
    };
}
