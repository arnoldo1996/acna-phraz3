#include "manipulation/TimeStretcher.h"

namespace phraz3
{
    juce::AudioBuffer<float> TimeStretcher::stretch (const juce::AudioBuffer<float>& input,
                                                     double ratio,
                                                     double sampleRate,
                                                     const Settings& settings)
    {
        const auto numChannels = input.getNumChannels();
        const auto numSamples = input.getNumSamples();

        if (numSamples < 64 || numChannels <= 0 || sampleRate <= 0.0 || ratio <= 0.0)
            return input;

        if (std::abs (ratio - 1.0) < 1.0e-4)
            return juce::AudioBuffer<float> (input);

        const auto outputLength = juce::jmax (64, (int) std::llround ((double) numSamples * ratio));

        auto frameLength = (int) std::llround (settings.frameSeconds * sampleRate);
        frameLength = juce::jlimit (128, 4096, frameLength);
        frameLength = juce::jmin (frameLength, juce::jmax (64, numSamples));
        frameLength = juce::jmax (64, frameLength);

        // Keep the frame even so the 50% overlap sums exactly to unity.
        if ((frameLength & 1) != 0)
            --frameLength;

        const auto overlap = frameLength / 2;
        const auto synthesisHop = frameLength - overlap;
        const auto analysisHop = (double) synthesisHop / ratio;
        const auto searchRadius = juce::jlimit (0, overlap,
                                               (int) std::llround (settings.searchSeconds * sampleRate));

        juce::AudioBuffer<float> output (numChannels, outputLength);
        output.clear();

        std::vector<float> window (static_cast<size_t> (frameLength));

        for (int i = 0; i < frameLength; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi
                                                          * (float) i / (float) (frameLength - 1));

        // Mono guide track for the similarity search.
        std::vector<float> mono (static_cast<size_t> (numSamples), 0.0f);

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const auto* data = input.getReadPointer (ch);

            for (int i = 0; i < numSamples; ++i)
                mono[(size_t) i] += data[i] / (float) numChannels;
        }

        std::vector<float> previousTail (static_cast<size_t> (overlap), 0.0f);

        const auto maxStart = juce::jmax (0, numSamples - frameLength);

        for (int frame = 0; ; ++frame)
        {
            const auto outputPosition = frame * synthesisHop;

            if (outputPosition >= outputLength)
                break;

            auto nominalPosition = (int) std::llround ((double) frame * analysisHop);

            if (frame > 0 && searchRadius > 0)
            {
                const auto lowest = juce::jmax (-searchRadius, -nominalPosition);
                const auto highest = juce::jmin (searchRadius, maxStart - nominalPosition);

                int bestOffset = 0;
                double bestScore = -1.0e30;

                for (int offset = lowest; offset <= highest; ++offset)
                {
                    // Compare the candidate frame's head with the previous frame's
                    // tail: that is the region the overlap-add will actually mix.
                    const auto candidate = nominalPosition + offset;

                    if (candidate < 0 || candidate + overlap > numSamples)
                        continue;

                    double dot = 0.0, energy = 0.0;

                    for (int i = 0; i < overlap; ++i)
                    {
                        const auto value = (double) mono[(size_t) (candidate + i)];
                        dot += value * (double) previousTail[(size_t) i];
                        energy += value * value;
                    }

                    const auto score = energy > 1.0e-12 ? dot / std::sqrt (energy) : 0.0;

                    if (score > bestScore)
                    {
                        bestScore = score;
                        bestOffset = offset;
                    }
                }

                nominalPosition += bestOffset;
            }

            const auto position = juce::jlimit (0, maxStart, nominalPosition);
            const auto samplesToWrite = juce::jmin (frameLength, outputLength - outputPosition);

            for (int ch = 0; ch < numChannels; ++ch)
            {
                const auto* src = input.getReadPointer (ch, position);
                auto* dst = output.getWritePointer (ch, outputPosition);

                if (frame == 0)
                {
                    // The first frame has nothing to cross-fade with, so its head is
                    // played flat. This keeps slice attacks intact.
                    for (int i = 0; i < samplesToWrite; ++i)
                        dst[i] += src[i] * (i < overlap ? 1.0f : window[(size_t) i]);
                }
                else
                {
                    for (int i = 0; i < samplesToWrite; ++i)
                        dst[i] += src[i] * window[(size_t) i];
                }
            }

            // Remember this frame's tail as the template for the next similarity search.
            for (int i = 0; i < overlap; ++i)
            {
                const auto index = position + synthesisHop + i;
                previousTail[(size_t) i] = index < numSamples ? mono[(size_t) index] : 0.0f;
            }

            if (outputPosition + synthesisHop >= outputLength)
                break;
        }

        // Declick the very edges; the voice adds its own fades as well.
        const auto edgeFade = juce::jmin (overlap / 2, (int) (0.003 * sampleRate), outputLength / 4);

        if (edgeFade > 1)
        {
            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto* data = output.getWritePointer (ch);
                juce::FloatVectorOperations::multiply (data, 1.0f / (float) edgeFade, edgeFade);

                auto* tail = data + outputLength - edgeFade;

                for (int i = 0; i < edgeFade; ++i)
                    tail[i] *= 1.0f - (float) i / (float) edgeFade;
            }
        }

        return output;
    }
}
