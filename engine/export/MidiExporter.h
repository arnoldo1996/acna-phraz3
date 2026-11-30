#pragma once

#include "generation/Pattern.h"
#include "slicing/Slice.h"

namespace phraz3
{
    /**
        Standard MIDI file export.

        Each active step becomes a note whose pitch is the slice's detected note
        (falling back to a fixed mapping for untuned material), offset by the step's
        semitones and the global transpose. Ratchets become repeated shorter notes.
    */
    class MidiExporter
    {
    public:
        struct Options
        {
            double bpm = 140.0;
            int    transposeSemitones = 0;
            double phraseRate = 1.0;
            int    fallbackRootNote = 36;   // used when a slice has no confident pitch
        };

        static bool exportToFile (const Pattern& pattern,
                                  const std::vector<Slice>& slices,
                                  const juce::File& destination,
                                  const Options& options,
                                  juce::String& error);

        static int countNotes (const Pattern& pattern);
    };
}
