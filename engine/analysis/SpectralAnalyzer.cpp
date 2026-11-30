#include "analysis/SpectralAnalyzer.h"

#include <juce_dsp/juce_dsp.h>

namespace phraz3
{
    namespace
    {
        inline float binToHz (int bin, int fftSize, double sampleRate) noexcept
        {
            return (float) ((double) bin * sampleRate / (double) fftSize);
        }
    }

    std::vector<float> SpectralAnalyzer::computeFlux (const juce::AudioBuffer<float>& buffer,
                                                      double sampleRate,
                                                      int fftOrder,
                                                      int hopSize)
    {
        std::vector<float> flux;

        const auto numSamples = buffer.getNumSamples();
        const auto numChannels = buffer.getNumChannels();
        const auto fftSize = 1 << fftOrder;
        const auto hop = juce::jmax (64, hopSize);

        if (numSamples < fftSize || numChannels <= 0 || sampleRate <= 0.0)
            return flux;

        juce::dsp::FFT fft (fftOrder);

        std::vector<float> window ((size_t) fftSize);
        for (int i = 0; i < fftSize; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi
                                                          * (float) i / (float) (fftSize - 1));

        std::vector<float> data ((size_t) fftSize * 2, 0.0f);
        std::vector<float> previous ((size_t) fftSize / 2 + 1, 0.0f);

        const auto numFrames = (numSamples - fftSize) / hop + 1;
        flux.assign ((size_t) juce::jmax (0, numFrames), 0.0f);

        for (int frame = 0; frame < numFrames; ++frame)
        {
            const auto offset = frame * hop;

            for (int i = 0; i < fftSize; ++i)
            {
                float mixed = 0.0f;

                for (int ch = 0; ch < numChannels; ++ch)
                    mixed += buffer.getReadPointer (ch, offset)[i];

                data[(size_t) i] = (mixed / (float) numChannels) * window[(size_t) i];
            }

            std::fill (data.begin() + fftSize, data.end(), 0.0f);

            fft.performFrequencyOnlyForwardTransform (data.data());

            float frameFlux = 0.0f;

            for (int bin = 1; bin <= fftSize / 2; ++bin)
            {
                const auto magnitude = data[(size_t) bin];
                const auto delta = magnitude - previous[(size_t) bin];

                if (delta > 0.0f)
                    frameFlux += delta;

                previous[(size_t) bin] = magnitude;
            }

            flux[(size_t) frame] = frameFlux / (float) (fftSize / 2);
        }

        return flux;
    }

    std::vector<Onset> SpectralAnalyzer::detectOnsets (const juce::AudioBuffer<float>& buffer,
                                                       double sampleRate,
                                                       float sensitivity)
    {
        constexpr int hop = 256;
        const auto flux = computeFlux (buffer, sampleRate, 10, hop);

        return onset_detail::pickPeaks (flux, sampleRate, hop, sensitivity, 0.035);
    }

    SpectralSummary SpectralAnalyzer::summarise (const juce::AudioBuffer<float>& buffer,
                                                 int startSample,
                                                 int numSamples,
                                                 double sampleRate,
                                                 int fftOrder)
    {
        SpectralSummary summary;

        const auto numChannels = buffer.getNumChannels();
        const auto total = buffer.getNumSamples();
        const auto fftSize = 1 << fftOrder;
        const auto hop = fftSize / 2;

        if (numChannels <= 0 || sampleRate <= 0.0 || startSample >= total)
            return summary;

        const auto available = juce::jmin (numSamples, total - startSample);
        if (available < 256)
            return summary;

        juce::dsp::FFT fft (fftOrder);

        std::vector<float> window ((size_t) fftSize);
        for (int i = 0; i < fftSize; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi
                                                          * (float) i / (float) (fftSize - 1));

        std::vector<float> data ((size_t) fftSize * 2, 0.0f);
        std::vector<double> accumulation ((size_t) fftSize / 2 + 1, 0.0);

        int frameCount = 0;

        for (int offset = 0; offset + fftSize <= available; offset += hop)
        {
            for (int i = 0; i < fftSize; ++i)
            {
                float mixed = 0.0f;

                for (int ch = 0; ch < numChannels; ++ch)
                    mixed += buffer.getReadPointer (ch, startSample + offset)[i];

                data[(size_t) i] = (mixed / (float) numChannels) * window[(size_t) i];
            }

            std::fill (data.begin() + fftSize, data.end(), 0.0f);
            fft.performFrequencyOnlyForwardTransform (data.data());

            for (int bin = 1; bin <= fftSize / 2; ++bin)
                accumulation[(size_t) bin] += (double) data[(size_t) bin];

            ++frameCount;
        }

        if (frameCount == 0)
            return summary;

        double totalEnergy = 0.0, weighted = 0.0, logSum = 0.0;
        double low = 0.0, mid = 0.0, high = 0.0;
        const auto halfSize = fftSize / 2;

        for (int bin = 1; bin <= halfSize; ++bin)
        {
            const auto magnitude = accumulation[(size_t) bin] / (double) frameCount;
            const auto frequency = (double) binToHz (bin, fftSize, sampleRate);

            totalEnergy += magnitude;
            weighted += magnitude * frequency;
            logSum += std::log (magnitude + 1.0e-9);

            if (frequency < 200.0)        low  += magnitude;
            else if (frequency < 4000.0)  mid  += magnitude;
            else                          high += magnitude;
        }

        if (totalEnergy <= 1.0e-9)
            return summary;

        summary.centroidHz = (float) (weighted / totalEnergy);
        summary.flatness = (float) juce::jlimit (0.0, 1.0,
                                                 std::exp (logSum / (double) halfSize)
                                                   / (totalEnergy / (double) halfSize));
        summary.lowEnergy  = (float) (low / totalEnergy);
        summary.midEnergy  = (float) (mid / totalEnergy);
        summary.highEnergy = (float) (high / totalEnergy);

        double cumulative = 0.0;

        for (int bin = 1; bin <= halfSize; ++bin)
        {
            cumulative += accumulation[(size_t) bin] / (double) frameCount;

            if (cumulative >= totalEnergy * 0.85)
            {
                summary.rolloffHz = binToHz (bin, fftSize, sampleRate);
                break;
            }
        }

        return summary;
    }
}
