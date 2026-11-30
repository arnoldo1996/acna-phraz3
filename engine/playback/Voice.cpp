#include "playback/Voice.h"

namespace phraz3
{
    void Voice::prepare (double sampleRateIn) noexcept
    {
        sampleRateOfEngine = sampleRateIn > 0.0 ? sampleRateIn : 48000.0;
        active = false;
        source = nullptr;
    }

    void Voice::configureFx (const SliceFx& parameters) noexcept
    {
        fx = parameters;
        fxActive = fx.isActive();

        fx.cutoffHz = juce::jlimit (30.0f, (float) (sampleRateOfEngine * 0.45), fx.cutoffHz);
        fx.resonance = juce::jlimit (0.0f, 1.0f, fx.resonance);

        const auto g = (float) std::tan (juce::MathConstants<double>::pi * (double) fx.cutoffHz
                                          / sampleRateOfEngine);
        const auto k = 2.0f - 1.95f * fx.resonance;

        filterA1 = 1.0f / (1.0f + g * (g + k));
        filterA2 = g * filterA1;
        filterA3 = g * filterA2;
        filterK = k;
        filterType = juce::jlimit (0, 2, fx.filterType);

        driveGain = 1.0f + 9.0f * juce::jlimit (0.0f, 1.0f, fx.drive);
        drivePost = 1.0f / (1.0f + 2.0f * juce::jlimit (0.0f, 1.0f, fx.drive));

        const auto tone = juce::jlimit (0.0f, 1.0f, fx.tone);
        const auto toneHz = 500.0f + tone * tone * 15000.0f;
        toneCoeff = (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi
                                              * (double) toneHz / sampleRateOfEngine));

        const auto crush = juce::jlimit (0.0f, 1.0f, fx.crush);
        crushLevels = (float) std::pow (2.0, (double) (16.0f - 12.0f * crush));
        crushHold = juce::jmax (1, (int) std::lround (1.0 + 15.0 * (double) crush));

        // Sanitise the chain order: exactly one of each effect.
        bool seen[3] { false, false, false };
        bool validOrder = true;

        for (int i = 0; i < 3; ++i)
        {
            const auto value = fx.order[i];

            if (! juce::isPositiveAndBelow (value, 3) || seen[value])
                validOrder = false;
            else
                seen[value] = true;
        }

        if (! validOrder)
        {
            fx.order[0] = 0;
            fx.order[1] = 1;
            fx.order[2] = 2;
        }

        for (int ch = 0; ch < 2; ++ch)
        {
            filterIc1[ch] = 0.0f;
            filterIc2[ch] = 0.0f;
            toneState[ch] = 0.0f;
            crushCounter[ch] = 0;
            crushHeld[ch] = 0.0f;
        }
    }

    float Voice::processFx (float input, int channel) noexcept
    {
        if (! fxActive)
            return input;

        auto wet = input;

        for (int slot = 0; slot < 3; ++slot)
        {
            switch (fx.order[slot])
            {
                case 0:
                    if (fx.drive > 0.001f)
                    {
                        wet = std::tanh (wet * driveGain) * drivePost;

                        // Simple one-pole tilt so drive does not turn into fizz.
                        toneState[channel] += toneCoeff * (wet - toneState[channel]);
                        wet = 0.5f * (wet + toneState[channel]);
                    }
                    break;

                case 1:
                    if (fx.filterEnabled)
                    {
                        // TPT state variable filter (Zavalishin).
                        const auto v3 = wet - filterIc2[channel];
                        const auto v1 = filterA1 * filterIc1[channel] + filterA2 * v3;
                        const auto v2 = filterIc2[channel] + filterA2 * filterIc1[channel] + filterA3 * v3;

                        filterIc1[channel] = 2.0f * v1 - filterIc1[channel];
                        filterIc2[channel] = 2.0f * v2 - filterIc2[channel];

                        const auto low = v2;
                        const auto band = v1;
                        const auto high = wet - filterK * v1 - v2;

                        wet = filterType == 1 ? high : (filterType == 2 ? band : low);
                    }
                    break;

                case 2:
                    if (fx.crush > 0.001f)
                    {
                        if (crushCounter[channel] <= 0)
                        {
                            crushHeld[channel] = std::round (wet * crushLevels) / crushLevels;
                            crushCounter[channel] = crushHold;
                        }

                        --crushCounter[channel];
                        wet = crushHeld[channel];
                    }
                    break;

                default:
                    break;
            }
        }

        return input + (wet - input) * juce::jlimit (0.0f, 1.0f, fx.mix);
    }

    void Voice::start (const PlaybackSlice& slice, int delaySamples, float velocity,
                       float pitchRatio, bool reversed, float gateRatio) noexcept
    {
        active = false;
        source = nullptr;

        if (! slice.isValid())
            return;

        const auto available = slice.source->getNumSamples();
        const auto start = juce::jlimit (0, available - 1, slice.startSample);
        const auto end   = juce::jlimit (start + 1, available, slice.endSample);
        const auto sliceLength = end - start;

        if (sliceLength < 8)
            return;

        source = slice.source;
        startOffset = start;
        bus = juce::jlimit (0, 2, slice.bus);

        // Tighten gates the slice early without touching its pitch.
        length = juce::jmax (8, (int) ((double) sliceLength
                                        * (double) juce::jlimit (0.05f, 1.0f, gateRatio)));

        pos = reversed ? (double) (length - 1) : 0.0;

        const auto rate = juce::jlimit (0.05f, 8.0f, slice.rate * pitchRatio);
        increment = (double) rate * (source->getSampleRate() / juce::jmax (1.0, sampleRateOfEngine))
                     * (reversed ? -1.0 : 1.0);

        delayRemaining = juce::jmax (0, delaySamples);

        const auto pan = juce::jlimit (-1.0f, 1.0f, slice.pan);
        const auto theta = (pan + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
        const auto amp = juce::jlimit (0.0f, 4.0f, velocity * slice.gain);

        gainLeft  = std::cos (theta) * amp;
        gainRight = std::sin (theta) * amp;

        const auto fadeSamples = juce::jlimit (16.0, 2048.0,
                                               juce::jmin (0.004 * sampleRateOfEngine,
                                                           (double) length * 0.25));
        fadeIn = juce::jmax (fadeSamples,
                             (double) length * 0.5 * (double) juce::jlimit (0.0f, 1.0f, slice.fade));
        fadeOut = fadeSamples;

        configureFx (slice.fx);

        active = true;
    }

    void Voice::render (juce::AudioBuffer<float>& output, int startSample, int numSamples) noexcept
    {
        if (! active || source == nullptr || length <= 0 || numSamples <= 0)
            return;

        const auto outputChannels = output.getNumChannels();
        if (outputChannels <= 0)
            return;

        const auto& buffer = source->getBuffer();
        const auto* channelL = buffer.getReadPointer (0);
        const auto* channelR = buffer.getNumChannels() > 1 ? buffer.getReadPointer (1) : channelL;

        auto* outL = output.getWritePointer (0, startSample);
        auto* outR = outputChannels > 1 ? output.getWritePointer (1, startSample) : nullptr;

        const auto lastIndex = length - 1;

        for (int i = 0; i < numSamples; ++i)
        {
            if (delayRemaining > 0)
            {
                --delayRemaining;
                continue;
            }

            if (pos < 0.0 || pos > (double) lastIndex)
            {
                active = false;
                break;
            }

            const auto index = (int) pos;
            const auto next = juce::jmin (index + 1, lastIndex);
            const auto fraction = (float) (pos - (double) index);

            const auto a = startOffset + index;
            const auto b = startOffset + next;

            auto left = channelL[a] + (channelL[b] - channelL[a]) * fraction;
            auto right = channelR[a] + (channelR[b] - channelR[a]) * fraction;

            if (fxActive)
            {
                left = processFx (left, 0);
                right = processFx (right, 1);
            }

            auto envelope = 1.0f;

            if (fadeIn > 0.0 && pos < fadeIn)
                envelope = (float) (pos / fadeIn);

            const auto remaining = (double) lastIndex - pos;

            if (fadeOut > 0.0 && remaining < fadeOut)
                envelope = juce::jmin (envelope, (float) (remaining / fadeOut));

            envelope = juce::jmax (0.0f, envelope);

            if (outR != nullptr)
            {
                outL[i] += left * envelope * gainLeft;
                outR[i] += right * envelope * gainRight;
            }
            else
            {
                outL[i] += (left + right) * 0.5f * envelope * (gainLeft + gainRight);
            }

            pos += increment;
        }
    }
}
