#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>

#include <cmath>
#include <cstdint>
#include <vector>

namespace phraz3
{
    inline constexpr int    kEngineSampleRate   = 48000;
    inline constexpr int    kMaxVoices          = 32;
    inline constexpr int    kMaxSteps           = 256;
    inline constexpr int    kMaxSlices          = 512;
    inline constexpr int    kMaxSources         = 32;
    inline constexpr double kMinSliceSeconds    = 0.02;
    inline constexpr double kCrossfadeSeconds   = 0.005;

    /** Slice boundary strategies. */
    enum class SliceMode
    {
        transient = 0,
        grid,
        manual,
        silence,
        spectral,
        hybrid,
        rms,
        fixedCount
    };

    inline const char* sliceModeName (SliceMode mode) noexcept
    {
        switch (mode)
        {
            case SliceMode::transient:  return "TRANSIENT";
            case SliceMode::grid:       return "GRID";
            case SliceMode::manual:     return "MANUAL";
            case SliceMode::silence:    return "SILENCE";
            case SliceMode::spectral:   return "SPECTRAL";
            case SliceMode::hybrid:     return "HYBRID";
            case SliceMode::rms:        return "RMS";
            case SliceMode::fixedCount: return "FIXED COUNT";
        }

        return "TRANSIENT";
    }

    inline SliceMode sliceModeFromString (const juce::String& text) noexcept
    {
        for (auto mode : { SliceMode::transient, SliceMode::grid, SliceMode::manual,
                           SliceMode::silence, SliceMode::spectral, SliceMode::hybrid,
                           SliceMode::rms, SliceMode::fixedCount })
            if (text.equalsIgnoreCase (sliceModeName (mode)))
                return mode;

        return SliceMode::transient;
    }

    /** Broad classification of analysed material. */
    enum class PitchClass
    {
        unknown = 0,
        tonal,
        percussive,
        noisy
    };

    inline const char* pitchClassName (PitchClass type) noexcept
    {
        switch (type)
        {
            case PitchClass::tonal:     return "TONAL";
            case PitchClass::percussive:return "PERCUSSIVE";
            case PitchClass::noisy:     return "NOISY";
            case PitchClass::unknown:   break;
        }

        return "UNKNOWN";
    }

    /** Result of a pitch analysis pass. */
    struct PitchEstimate
    {
        float      frequencyHz = 0.0f;
        int        midiNote    = -1;
        float      cents       = 0.0f;
        float      confidence  = 0.0f;
        float      stability   = 0.0f;
        PitchClass type        = PitchClass::unknown;
        bool       voiced      = false;

        bool isTonal() const noexcept { return voiced && confidence >= 0.55f; }

        juce::String noteName() const
        {
            if (! voiced || midiNote < 0)
                return "--";

            static const char* names[] { "C", "C#", "D", "D#", "E", "F",
                                         "F#", "G", "G#", "A", "A#", "B" };

            return juce::String (names[midiNote % 12]) + juce::String (midiNote / 12 - 1);
        }
    };

    struct TimeSignature
    {
        int numerator = 4, denominator = 4;

        juce::String toString() const { return juce::String (numerator) + "/" + juce::String (denominator); }
    };

    /**
        How pitch changes are applied.

        varispeed          resampling: pitch and duration move together (classic sampler)
        preserveDuration   render a pitched copy offline so pitch changes leave timing alone
    */
    enum class PitchMode
    {
        varispeed = 0,
        preserveDuration
    };

    inline const char* pitchModeName (PitchMode mode) noexcept
    {
        return mode == PitchMode::preserveDuration ? "PRESERVE DURATION" : "VARISPEED";
    }

    inline PitchMode pitchModeFromInt (int value) noexcept
    {
        return value == 1 ? PitchMode::preserveDuration : PitchMode::varispeed;
    }

    inline double samplesPerStep (double sampleRate, double bpm, int stepsPerBar) noexcept
    {
        if (bpm <= 0.0 || stepsPerBar <= 0)
            return 0.0;

        // stepsPerBar describes a 4/4 bar, so a bar is four beats long.
        return sampleRate * 60.0 / bpm * 4.0 / (double) stepsPerBar;
    }

    /** Shared send bus A: resonant filter + drive. */
    struct BusASettings
    {
        bool  enabled = false;
        int   filterType = 0;       // 0 LP, 1 HP, 2 BP
        float cutoffHz = 6000.0f;
        float resonance = 0.25f;
        float drive = 0.25f;
        float level = 1.0f;
    };

    /** Shared send bus B: tempo-synced delay into a reverb. */
    struct BusBSettings
    {
        bool  enabled = false;
        float delayBeats = 0.75f;   // 0.25 = 1/16, 0.5 = 1/8, 0.75 = dotted 1/8, 1 = 1/4
        float feedback = 0.35f;
        float reverbMix = 0.35f;
        float reverbSize = 0.65f;
        float level = 1.0f;
    };
}
