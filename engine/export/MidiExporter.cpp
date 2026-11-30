#include "export/MidiExporter.h"

#include <juce_audio_basics/juce_audio_basics.h>

namespace phraz3
{
    int MidiExporter::countNotes (const Pattern& pattern)
    {
        int notes = 0;

        for (const auto& step : pattern.steps)
            if (step.isActive())
                notes += juce::jlimit (1, 4, step.ratchets);

        return notes;
    }

    bool MidiExporter::exportToFile (const Pattern& pattern,
                                     const std::vector<Slice>& slices,
                                     const juce::File& destination,
                                     const Options& options,
                                     juce::String& error)
    {
        error.clear();

        if (pattern.getNumActive() == 0)
        {
            error = "Pattern is empty.";
            return false;
        }

        if (slices.empty())
        {
            error = "No slices to export.";
            return false;
        }

        constexpr int ticksPerQuarter = 960;
        const auto stepsPerBar = juce::jmax (1, pattern.stepsPerBar);
        const auto rate = juce::jlimit (0.25, 4.0, options.phraseRate);
        const auto ticksPerStep = (double) ticksPerQuarter * 4.0 / (double) stepsPerBar / rate;

        juce::MidiMessageSequence sequence;

        auto tempo = juce::MidiMessage::tempoMetaEvent (
            (int) std::llround (60000000.0 / juce::jmax (20.0, options.bpm)));
        tempo.setTimeStamp (0.0);
        sequence.addEvent (tempo);

        auto timeSignature = juce::MidiMessage::timeSignatureMetaEvent (4, 4);
        timeSignature.setTimeStamp (0.0);
        sequence.addEvent (timeSignature);

        auto trackName = juce::MidiMessage::textMetaEvent (3, "ACNA PHRAZ3");
        trackName.setTimeStamp (0.0);
        sequence.addEvent (trackName);

        for (int i = 0; i < pattern.getNumSteps(); ++i)
        {
            const auto& step = pattern.steps[(size_t) i];

            if (! step.isActive() || ! juce::isPositiveAndBelow (step.sliceIndex, (int) slices.size()))
                continue;

            const auto& slice = slices[(size_t) step.sliceIndex];

            const auto baseNote = slice.pitch.voiced
                                    ? slice.pitch.midiNote
                                    : options.fallbackRootNote + (step.sliceIndex % 24);

            const auto note = juce::jlimit (0, 127, baseNote + step.semitones
                                                          + options.transposeSemitones);

            const auto velocity = juce::jlimit (1, 127, (int) std::lround (step.velocity * 127.0f));
            const auto ratchets = juce::jlimit (1, 4, step.ratchets);
            const auto stepTicks = ticksPerStep;
            const auto hitTicks = stepTicks / (double) ratchets;

            for (int r = 0; r < ratchets; ++r)
            {
                const auto start = (double) i * stepTicks + (double) r * hitTicks;
                const auto length = juce::jmax (1.0, hitTicks * 0.85);

                auto on = juce::MidiMessage::noteOn (1, note, (juce::uint8) velocity);
                on.setTimeStamp (start);

                auto off = juce::MidiMessage::noteOff (1, note);
                off.setTimeStamp (start + length);

                sequence.addEvent (on);
                sequence.addEvent (off);
            }
        }

        sequence.updateMatchedPairs();

        auto endOfTrack = juce::MidiMessage::endOfTrack();
        endOfTrack.setTimeStamp (sequence.getEndTime() + 1.0);
        sequence.addEvent (endOfTrack);

        juce::MidiFile midiFile;
        midiFile.setTicksPerQuarterNote (ticksPerQuarter);
        midiFile.addTrack (sequence);

        destination.getParentDirectory().createDirectory();

        auto stream = std::unique_ptr<juce::FileOutputStream> (destination.createOutputStream());

        if (stream == nullptr)
        {
            error = "Could not create: " + destination.getFullPathName();
            return false;
        }

        if (! midiFile.writeTo (*stream))
        {
            error = "Could not write MIDI data.";
            return false;
        }

        stream->flush();
        return true;
    }
}
