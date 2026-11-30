#pragma once

#include "playback/PlaybackSlice.h"

namespace phraz3
{
    /**
        A single slice playback voice.

        Reads with linear interpolation, applies a short fade at both edges so cuts
        never click, and never allocates.

        The per-slice FX chain runs here: tanh drive with a tone tilt, a TPT state
        variable filter and a bit/rate crusher. Keeping it per voice means parameter
        changes are audible immediately and are identical in export, without
        re-rendering anything.
    */
    class Voice
    {
    public:
        Voice() = default;

        void prepare (double sampleRateIn) noexcept;

        void start (const PlaybackSlice& slice,
                    int delaySamples,
                    float velocity,
                    float pitchRatio,
                    bool reversed,
                    float gateRatio = 1.0f) noexcept;

        void stopNow() noexcept { active = false; }
        bool isActive() const noexcept { return active; }
        int getBus() const noexcept { return bus; }

        void render (juce::AudioBuffer<float>& output, int startSample, int numSamples) noexcept;

    private:
        void configureFx (const SliceFx& parameters) noexcept;
        float processFx (float input, int channel) noexcept;

        AudioSource::Ptr source;

        int   startOffset = 0;
        int   length = 0;
        int   delayRemaining = 0;
        double pos = 0.0;
        double increment = 1.0;

        float gainLeft = 1.0f;
        float gainRight = 1.0f;

        double fadeIn = 0.0;
        double fadeOut = 0.0;

        double sampleRateOfEngine = 48000.0;

        // FX state
        SliceFx fx;
        bool  fxActive = false;
        float driveGain = 1.0f;
        float drivePost = 1.0f;
        float toneCoeff = 1.0f;
        float toneState[2] { 0.0f, 0.0f };
        float filterA1 = 0.0f, filterA2 = 0.0f, filterA3 = 0.0f, filterK = 2.0f;
        float filterIc1[2] { 0.0f, 0.0f };
        float filterIc2[2] { 0.0f, 0.0f };
        int   filterType = 0;
        float crushLevels = 32768.0f;
        int   crushHold = 1;
        int   crushCounter[2] { 0, 0 };
        float crushHeld[2] { 0.0f, 0.0f };

        bool active = false;
        int  bus = 0;
    };
}
