#include "analysis/TempoKeyDetector.h"

#include <juce_dsp/juce_dsp.h>

namespace phraz3
{
    namespace
    {
        constexpr double kMajorProfile[12] =
        {
            6.35, 2.23, 3.48, 2.33, 4.38, 4.09,
            2.52, 5.19, 2.39, 3.66, 2.29, 2.88
        };

        constexpr double kMinorProfile[12] =
        {
            6.33, 2.68, 3.52, 5.38, 2.60, 3.53,
            2.54, 4.75, 3.98, 2.69, 3.34, 3.17
        };

        double correlation (const double* chroma, const double* profile, int rotation)
        {
            double chromaMean = 0.0, profileMean = 0.0;

            for (int i = 0; i < 12; ++i)
            {
                chromaMean += chroma[i];
                profileMean += profile[(i + rotation) % 12];
            }

            chromaMean /= 12.0;
            profileMean /= 12.0;

            double dot = 0.0, chromaEnergy = 0.0, profileEnergy = 0.0;

            for (int i = 0; i < 12; ++i)
            {
                const auto c = chroma[i] - chromaMean;
                const auto p = profile[(i + rotation) % 12] - profileMean;

                dot += c * p;
                chromaEnergy += c * c;
                profileEnergy += p * p;
            }

            if (chromaEnergy <= 1.0e-15 || profileEnergy <= 1.0e-15)
                return 0.0;

            return dot / std::sqrt (chromaEnergy * profileEnergy);
        }
    }

    juce::String TempoKeyDetector::pitchClassName (int pitchClass)
    {
        static const char* names[] { "C", "C#", "D", "D#", "E", "F",
                                     "F#", "G", "G#", "A", "A#", "B" };

        return juce::String (names[((pitchClass % 12) + 12) % 12]);
    }

    juce::String KeyEstimate::toString() const
    {
        if (! valid || root < 0)
            return "NO KEY";

        return TempoKeyDetector::pitchClassName (root) + (minor ? " MINOR" : " MAJOR");
    }

    TempoEstimate TempoKeyDetector::detectTempo (const juce::AudioBuffer<float>& buffer,
                                                 double sampleRate)
    {
        TempoEstimate result;

        const auto numSamples = buffer.getNumSamples();
        const auto numChannels = buffer.getNumChannels();

        if (numSamples < (int) (sampleRate * 1.0) || numChannels <= 0 || sampleRate <= 0.0)
            return result;

        constexpr int hop = 512;
        constexpr int frame = 1024;
        const auto numFrames = numSamples / hop;

        if (numFrames < 24)
            return result;

        std::vector<double> energy ((size_t) numFrames, 0.0);

        for (int f = 0; f < numFrames; ++f)
        {
            const auto start = f * hop;
            const auto count = juce::jmin (frame, numSamples - start);
            double sum = 0.0;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                const auto* data = buffer.getReadPointer (ch, start);

                for (int i = 0; i < count; ++i)
                    sum += (double) data[i] * (double) data[i];
            }

            energy[(size_t) f] = sum / (double) juce::jmax (1, count * numChannels);
        }

        // Positive log-energy change is a cheap, robust onset novelty: it fires on
        // kicks, snares and plucks without needing spectral analysis.
        std::vector<double> rawNovelty ((size_t) numFrames, 0.0);

        for (int f = 1; f < numFrames; ++f)
        {
            const auto previous = std::log (1.0e-9 + energy[(size_t) (f - 1)]);
            const auto current  = std::log (1.0e-9 + energy[(size_t) f]);
            rawNovelty[(size_t) f] = juce::jmax (0.0, current - previous);
        }

        std::vector<double> novelty ((size_t) numFrames, 0.0);

        for (int f = 0; f < numFrames; ++f)
        {
            auto sum = 0.0;
            auto weight = 0.0;

            for (int offset = -1; offset <= 1; ++offset)
            {
                const auto index = f + offset;

                if (! juce::isPositiveAndBelow (index, numFrames))
                    continue;

                const auto w = offset == 0 ? 2.0 : 1.0;
                sum += rawNovelty[(size_t) index] * w;
                weight += w;
            }

            novelty[(size_t) f] = sum / weight;
        }

        double noveltyEnergy = 0.0;

        for (auto value : novelty)
            noveltyEnergy += value * value;

        if (noveltyEnergy <= 1.0e-12)
            return result;

        const auto minLag = (int) std::floor (60.0 * sampleRate / (200.0 * hop));
        const auto maxLag = (int) std::ceil (60.0 * sampleRate / (60.0 * hop));
        const auto limit = juce::jmin (maxLag, numFrames / 2);

        if (limit <= minLag + 2)
            return result;

        std::vector<double> autocorrelation ((size_t) limit + 1, 0.0);
        const auto meanEnergy = noveltyEnergy / (double) numFrames;

        for (int lag = minLag; lag <= limit; ++lag)
        {
            double sum = 0.0;

            for (int i = 0; i + lag < numFrames; ++i)
                sum += novelty[(size_t) i] * novelty[(size_t) (i + lag)];

            autocorrelation[(size_t) lag] = sum / (double) (numFrames - lag) / meanEnergy;
        }

        // Harmonic summation: a beat period repeats at 2x, 3x and 4x its lag, which
        // disambiguates bar-level peaks from the actual pulse.
        std::vector<double> scores ((size_t) limit + 1, 0.0);
        auto bestScore = -1.0e30;
        auto bestLag = minLag;

        for (int lag = minLag; lag <= limit; ++lag)
        {
            auto score = autocorrelation[(size_t) lag];
            auto weight = 1.0;

            for (int harmonic = 2; harmonic <= 4; ++harmonic)
            {
                const auto multiple = lag * harmonic;

                if (multiple > limit)
                    break;

                const auto contribution = 1.0 / (double) harmonic;
                score += autocorrelation[(size_t) multiple] * contribution;
                weight += contribution;
            }

            score /= weight;
            scores[(size_t) lag] = score;

            if (score > bestScore)
            {
                bestScore = score;
                bestLag = lag;
            }
        }

        if (bestScore <= 0.0)
            return result;

        auto refinedLag = (double) bestLag;

        if (bestLag > minLag && bestLag < limit)
        {
            const auto previous = scores[(size_t) (bestLag - 1)];
            const auto current  = scores[(size_t) bestLag];
            const auto next     = scores[(size_t) (bestLag + 1)];
            const auto denominator = previous - 2.0 * current + next;

            if (std::abs (denominator) > 1.0e-12)
                refinedLag += 0.5 * (previous - next) / denominator;
        }

        auto bpm = 60.0 * sampleRate / (juce::jmax (1.0, refinedLag) * hop);

        while (bpm < 70.0)
            bpm *= 2.0;

        while (bpm > 180.0)
            bpm /= 2.0;

        result.bpm = bpm;
        result.confidence = (float) juce::jlimit (0.0, 1.0, (bestScore - 0.02) * 2.5);
        result.valid = bestScore > 0.02 && bpm >= 40.0 && bpm <= 260.0;
        return result;
    }

    KeyEstimate TempoKeyDetector::detectKey (const juce::AudioBuffer<float>& buffer,
                                             double sampleRate)
    {
        KeyEstimate result;

        const auto numSamples = buffer.getNumSamples();
        const auto numChannels = buffer.getNumChannels();

        if (numSamples < 8192 || numChannels <= 0 || sampleRate <= 0.0)
            return result;

        const auto order = numSamples >= 16384 ? 14 : 13;
        const auto fftSize = 1 << order;
        const auto numBins = fftSize / 2;

        juce::dsp::FFT fft (order);
        std::vector<float> fftData ((size_t) fftSize * 2, 0.0f);
        std::vector<float> window ((size_t) fftSize, 0.0f);

        for (int i = 0; i < fftSize; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi
                                                         * (float) i / (float) (fftSize - 1));

        double chroma[12] {};

        const auto hop = fftSize / 2;

        for (int start = 0; start + fftSize <= numSamples; start += hop)
        {
            std::fill (fftData.begin(), fftData.end(), 0.0f);

            for (int i = 0; i < fftSize; ++i)
            {
                float value = 0.0f;

                for (int ch = 0; ch < numChannels; ++ch)
                    value += buffer.getReadPointer (ch)[start + i];

                fftData[(size_t) i] = value / (float) numChannels * window[(size_t) i];
            }

            fft.performFrequencyOnlyForwardTransform (fftData.data());

            // Fold spectral energy into twelve pitch classes using one band per
            // MIDI note, so upper harmonics cannot smear the whole chroma.
            for (int note = 36; note <= 96; ++note)
            {
                const auto frequency = 440.0 * std::pow (2.0, (double) (note - 69) / 12.0);

                if (frequency < 50.0 || frequency > 5000.0)
                    continue;

                const auto lowFrequency = frequency * std::pow (2.0, -0.5 / 12.0);
                const auto highFrequency = frequency * std::pow (2.0, 0.5 / 12.0);

                auto lowBin = juce::jmax (1, (int) std::ceil (lowFrequency * fftSize / sampleRate));
                auto highBin = juce::jmin (numBins - 1, (int) std::floor (highFrequency * fftSize / sampleRate));

                if (highBin < lowBin)
                {
                    lowBin = juce::jlimit (1, numBins - 1, (int) std::lround (frequency * fftSize / sampleRate));
                    highBin = lowBin;
                }

                float magnitude = 0.0f;

                for (int bin = lowBin; bin <= highBin; ++bin)
                    magnitude = juce::jmax (magnitude, fftData[(size_t) bin]);

                // Square-root compression keeps loud low notes from dominating.
                chroma[note % 12] += std::sqrt ((double) magnitude);
            }
        }

        double chromaTotal = 0.0;

        for (auto value : chroma)
            chromaTotal += value;

        if (chromaTotal <= 1.0e-12)
            return result;

        for (auto& value : chroma)
            value /= chromaTotal;

        auto bestScore = -2.0;
        auto secondScore = -2.0;
        int bestRoot = 0;
        bool bestMinor = false;

        for (int root = 0; root < 12; ++root)
        {
            const auto majorScore = correlation (chroma, kMajorProfile, root);
            const auto minorScore = correlation (chroma, kMinorProfile, root);

            for (const auto& candidate : { std::pair<double, bool> { majorScore, false },
                                           std::pair<double, bool> { minorScore, true } })
            {
                if (candidate.first > bestScore)
                {
                    secondScore = bestScore;
                    bestScore = candidate.first;
                    bestRoot = root;
                    bestMinor = candidate.second;
                }
                else if (candidate.first > secondScore)
                {
                    secondScore = candidate.first;
                }
            }
        }

        result.root = bestRoot;
        result.minor = bestMinor;
        result.confidence = (float) juce::jlimit (0.0, 1.0,
                                                  (bestScore - juce::jmax (-1.0, secondScore)) * 2.5
                                                       + 0.15);
        result.valid = bestScore > 0.30 && chromaTotal > 1.0e-9;
        return result;
    }
}
