#include "analysis/PitchDetector.h"

namespace phraz3
{
    namespace
    {
        struct FrameResult
        {
            bool  valid = false;
            float frequency = 0.0f;
            float confidence = 0.0f;
            float cents = 0.0f;
        };

        FrameResult analyseFrame (const float* x, int n, double sampleRate, float minHz, float maxHz, float threshold)
        {
            FrameResult out;

            if (x == nullptr || n < 256 || sampleRate <= 0.0)
                return out;

            const auto minTau = juce::jmax (2, (int) std::floor (sampleRate / (double) maxHz));
            auto maxTau = (int) std::floor (sampleRate / (double) minHz);
            maxTau = juce::jmin (maxTau, n / 2);

            if (maxTau <= minTau + 3)
                return out;

            const auto comparisonLength = n - maxTau;
            if (comparisonLength < 64)
                return out;

            std::vector<double> difference ((size_t) maxTau + 1, 0.0);
            std::vector<double> normalised ((size_t) maxTau + 1, 1.0);

            for (int tau = 1; tau <= maxTau; ++tau)
            {
                double sum = 0.0;
                for (int i = 0; i < comparisonLength; ++i)
                {
                    const auto d = (double) x[i] - (double) x[i + tau];
                    sum += d * d;
                }
                difference[(size_t) tau] = sum;
            }

            double running = 0.0;
            for (int tau = 1; tau <= maxTau; ++tau)
            {
                running += difference[(size_t) tau];
                normalised[(size_t) tau] = running > 1.0e-12
                                             ? difference[(size_t) tau] * (double) tau / running
                                             : 1.0;
            }

            int bestTau = -1;

            for (int tau = minTau; tau < maxTau; ++tau)
            {
                if (normalised[(size_t) tau] < threshold)
                {
                    while (tau + 1 < maxTau && normalised[(size_t) tau + 1] < normalised[(size_t) tau])
                        ++tau;

                    bestTau = tau;
                    break;
                }
            }

            if (bestTau < 0)
            {
                auto smallest = 1.0e9;
                for (int tau = minTau; tau < maxTau; ++tau)
                {
                    if (normalised[(size_t) tau] < smallest)
                    {
                        smallest = normalised[(size_t) tau];
                        bestTau = tau;
                    }
                }
            }

            if (bestTau <= 0)
                return out;

            double refinedTau = (double) bestTau;

            if (bestTau > minTau && bestTau + 1 < maxTau)
            {
                const auto y0 = normalised[(size_t) bestTau - 1];
                const auto y1 = normalised[(size_t) bestTau];
                const auto y2 = normalised[(size_t) bestTau + 1];
                const auto denom = y0 - 2.0 * y1 + y2;

                if (std::abs (denom) > 1.0e-12)
                    refinedTau += 0.5 * (y0 - y2) / denom;
            }

            if (refinedTau <= 0.0)
                return out;

            out.frequency  = (float) (sampleRate / refinedTau);
            out.confidence = (float) juce::jlimit (0.0, 1.0, 1.0 - normalised[(size_t) bestTau]);
            out.valid = true;

            const auto midi = 69.0 + 12.0 * std::log2 ((double) out.frequency / 440.0);
            out.cents = (float) ((midi - std::round (midi)) * 100.0);

            return out;
        }

        float zeroCrossingRate (const float* x, int n) noexcept
        {
            if (n < 2)
                return 0.0f;

            int crossings = 0;
            for (int i = 1; i < n; ++i)
                if ((x[i - 1] <= 0.0f && x[i] > 0.0f) || (x[i - 1] >= 0.0f && x[i] < 0.0f))
                    ++crossings;

            return (float) crossings / (float) (n - 1);
        }
    }

    PitchEstimate PitchDetector::estimateFrame (const float* samples, int numSamples,
                                                double sampleRate, const Settings& settings)
    {
        PitchEstimate estimate;

        if (samples == nullptr || numSamples < 128 || sampleRate <= 0.0)
            return estimate;

        float rms = 0.0f;
        for (int i = 0; i < numSamples; ++i)
            rms += samples[i] * samples[i];

        rms = std::sqrt (rms / (float) numSamples);

        if (rms < 1.0e-5f)
            return estimate;

        const auto frame = analyseFrame (samples, numSamples, sampleRate,
                                         settings.minHz, settings.maxHz, settings.threshold);

        if (! frame.valid)
        {
            estimate.type = rms > 1.0e-3f ? PitchClass::noisy : PitchClass::unknown;
            return estimate;
        }

        estimate.frequencyHz = frame.frequency;
        estimate.confidence  = frame.confidence;
        estimate.stability   = frame.confidence;
        estimate.cents       = frame.cents;
        estimate.midiNote    = frequencyToMidi (frame.frequency);
        estimate.voiced      = frame.confidence > 0.30f;

        const auto zcr = zeroCrossingRate (samples, numSamples);

        if (frame.confidence >= 0.50f)
            estimate.type = PitchClass::tonal;
        else if (zcr > 0.22f)
            estimate.type = PitchClass::noisy;
        else
            estimate.type = PitchClass::percussive;

        return estimate;
    }

    PitchEstimate PitchDetector::estimateBuffer (const juce::AudioBuffer<float>& buffer,
                                                 int startSample, int numSamples,
                                                 double sampleRate, const Settings& settings)
    {
        PitchEstimate estimate;

        const auto available = juce::jmin (numSamples, buffer.getNumSamples() - startSample);
        if (available < 256 || buffer.getNumChannels() <= 0)
            return estimate;

        const auto frameSize = juce::jlimit (512, juce::jmin (8192, available), settings.frameSize);
        const auto hop = juce::jmax (frameSize / 2, settings.hopSize);

        std::vector<float> mono ((size_t) frameSize, 0.0f);
        std::vector<float> frequencies;
        std::vector<float> confidences;
        std::vector<float> centsValues;

        const auto maxFrames = juce::jlimit (1, 16, settings.maxFrames);
        const auto limit = juce::jmin (available, frameSize + hop * (maxFrames - 1));

        for (int offset = 0; offset + frameSize <= juce::jmax (frameSize, limit); offset += hop)
        {
            if (startSample + offset + frameSize > buffer.getNumSamples())
                break;

            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            {
                const auto* src = buffer.getReadPointer (ch, startSample + offset);
                for (int i = 0; i < frameSize; ++i)
                    mono[(size_t) i] += src[i] / (float) buffer.getNumChannels();
            }

            const auto frame = analyseFrame (mono.data(), frameSize, sampleRate,
                                             settings.minHz, settings.maxHz, settings.threshold);

            if (frame.valid && frame.confidence > 0.25f)
            {
                frequencies.push_back (frame.frequency);
                confidences.push_back (frame.confidence);
                centsValues.push_back (frame.cents);
            }

            std::fill (mono.begin(), mono.end(), 0.0f);
        }

        if (frequencies.empty())
        {
            estimate.type = PitchClass::percussive;
            return estimate;
        }

        std::sort (frequencies.begin(), frequencies.end());
        const auto medianFrequency = frequencies[frequencies.size() / 2];

        float confidenceSum = 0.0f;
        for (auto c : confidences)
            confidenceSum += c;

        const auto meanConfidence = confidenceSum / (float) confidences.size();

        float deviation = 0.0f;
        for (auto f : frequencies)
            deviation += std::abs (f - medianFrequency) / juce::jmax (1.0f, medianFrequency);
        deviation /= (float) frequencies.size();

        const auto stability = juce::jlimit (0.0f, 1.0f, 1.0f - deviation * 8.0f);

        estimate.frequencyHz = medianFrequency;
        estimate.confidence  = juce::jlimit (0.0f, 1.0f, meanConfidence * (0.6f + 0.4f * stability));
        estimate.stability   = stability;
        estimate.midiNote    = frequencyToMidi (medianFrequency);

        const auto midiExact = 69.0 + 12.0 * std::log2 ((double) medianFrequency / 440.0);
        estimate.cents = (float) ((midiExact - std::round (midiExact)) * 100.0);
        estimate.voiced = estimate.confidence > 0.30f;

        std::sort (centsValues.begin(), centsValues.end());

        if (estimate.confidence >= 0.50f)
            estimate.type = PitchClass::tonal;
        else
            estimate.type = estimate.confidence >= 0.3f ? PitchClass::percussive : PitchClass::noisy;

        return estimate;
    }

    PitchEstimate PitchDetector::estimateSource (const AudioSource& source, int startSample,
                                                 int numSamples, const Settings& settings)
    {
        return estimateBuffer (source.getBuffer(), startSample, numSamples,
                               source.getSampleRate(), settings);
    }

    int PitchDetector::frequencyToMidi (float frequencyHz) noexcept
    {
        if (frequencyHz <= 0.0f)
            return -1;

        return juce::jlimit (0, 127, (int) std::lround (69.0 + 12.0 * std::log2 ((double) frequencyHz / 440.0)));
    }

    float PitchDetector::midiToFrequency (int midiNote) noexcept
    {
        return (float) (440.0 * std::pow (2.0, ((double) midiNote - 69.0) / 12.0));
    }

    juce::String PitchDetector::noteNameForMidi (int midiNote, float cents)
    {
        if (midiNote < 0)
            return "--";

        static const char* names[] { "C", "C#", "D", "D#", "E", "F",
                                     "F#", "G", "G#", "A", "A#", "B" };

        auto text = juce::String (names[midiNote % 12]) + juce::String (midiNote / 12 - 1);

        if (std::abs (cents) >= 4.0f)
            text << " " << (cents > 0.0f ? "+" : "") << juce::String (juce::roundToInt (cents)) << "c";

        return text;
    }
}
