#include "playback/MidiControl.h"

namespace phraz3
{
    MidiAction MidiControl::decode (const juce::MidiMessage& message,
                                    MidiTriggerMode mode,
                                    int numSlices,
                                    int sliceBaseNote,
                                    int phraseRootNote)
    {
        MidiAction action;

        if (message.isAllNotesOff() || message.isAllSoundOff())
        {
            action.type = MidiAction::Type::stopPhrase;
            return action;
        }

        if (mode == MidiTriggerMode::slices)
        {
            if (! message.isNoteOn() || numSlices <= 0)
                return action;

            const auto index = message.getNoteNumber() - sliceBaseNote;

            if (! juce::isPositiveAndBelow (index, numSlices))
                return action;

            action.type = MidiAction::Type::triggerSlice;
            action.sliceIndex = index;
            action.velocity = juce::jlimit (0.05f, 1.0f, (float) message.getVelocity() / 127.0f);
            return action;
        }

        if (message.isNoteOn())
        {
            action.type = MidiAction::Type::startPhrase;
            action.transpose = juce::jlimit (-24, 24, message.getNoteNumber() - phraseRootNote);
            action.velocity = juce::jlimit (0.05f, 1.0f, (float) message.getVelocity() / 127.0f);
            return action;
        }

        if (message.isNoteOff())
        {
            action.type = MidiAction::Type::stopPhrase;
            return action;
        }

        return action;
    }
}
