#include "slicing/Slicer.h"

#include "analysis/SpectralAnalyzer.h"
#include "analysis/TransientDetector.h"

#include <algorithm>

namespace phraz3
{
    namespace
    {
        struct Region
        {
            int start = 0;
            int end = 0;
        };

        std::vector<Region> findActiveRegions (const juce::AudioBuffer<float>& buffer,
                                               double sampleRate,
                                               double thresholdDb,
                                               double minSilenceSeconds)        {
            std::vector<Region> regions;

            const auto numSamples = buffer.getNumSamples();
            const auto numChannels = buffer.getNumChannels();

            if (numSamples <= 0 || numChannels <= 0)
                return regions;

            const auto window = juce::jmax (32, (int) (sampleRate * 0.01));
            const auto threshold = juce::Decibels::decibelsToGain ((float) thresholdDb);
            const auto minSilentWindows = juce::jmax (1, (int) std::round (minSilenceSeconds * sampleRate
                                                                          / (double) window));

            std::vector<bool> active ((size_t) ((numSamples + window - 1) / window), false);

            for (size_t w = 0; w < active.size(); ++w)
            {
                const auto first = (int) w * window;
                const auto count = juce::jmin (window, numSamples - first);

                float peak = 0.0f;

                for (int ch = 0; ch < numChannels; ++ch)
                    peak = juce::jmax (peak, juce::FloatVectorOperations::findMaximum (buffer.getReadPointer (ch, first), count),
                                              -juce::FloatVectorOperations::findMinimum (buffer.getReadPointer (ch, first), count));

                active[w] = peak > threshold;
            }

            int runStart = -1;
            int silentRun = 0;

            for (int w = 0; w < (int) active.size(); ++w)
            {
                if (active[(size_t) w])
                {
                    if (runStart < 0)
                        runStart = w;

                    silentRun = 0;
                }
                else if (runStart >= 0)
                {
                    if (++silentRun >= minSilentWindows)
                    {
                        regions.push_back ({ runStart * window,
                                             juce::jmin (numSamples, (w - silentRun + 1) * window) });
                        runStart = -1;
                        silentRun = 0;
                    }
                }
            }

            if (runStart >= 0)
                regions.push_back ({ runStart * window, numSamples });

            return regions;
        }

        void cleanBoundaries (std::vector<int>& boundaries, int numSamples, int minSamples)
        {
            std::sort (boundaries.begin(), boundaries.end());
            boundaries.erase (std::unique (boundaries.begin(), boundaries.end()), boundaries.end());

            std::vector<int> cleaned;

            for (auto value : boundaries)
            {
                if (value <= 0 || value >= numSamples)
                    continue;

                if (cleaned.empty() || value - cleaned.back() >= minSamples)
                    cleaned.push_back (value);
            }

            if (cleaned.empty() || numSamples - cleaned.back() >= minSamples)
                cleaned.push_back (numSamples);
            else
                cleaned.back() = numSamples;

            boundaries.clear();
            boundaries.push_back (0);
            boundaries.insert (boundaries.end(), cleaned.begin(), cleaned.end());

            // Fold a tiny leading fragment into the first real slice.
            if (boundaries.size() > 2 && boundaries[1] < minSamples)
                boundaries.erase (boundaries.begin() + 1);

            if (boundaries.size() < 2)
                boundaries.push_back (numSamples);
        }

        void analysePitchForSlice (const AudioSource& source, Slice& slice)
        {
            PitchDetector::Settings settings;
            settings.frameSize = 2048;
            settings.hopSize = 1024;
            settings.maxFrames = 3;

            slice.pitch = PitchDetector::estimateSource (source, slice.startSample,
                                                         slice.getLengthSamples(), settings);
        }

        /** Cuts where the short-term RMS falls into a quiet region. */
        std::vector<int> findRmsValleys (const juce::AudioBuffer<float>& buffer,
                                         double sampleRate,
                                         float sensitivity,
                                         double minSliceSeconds)
        {
            std::vector<int> boundaries;

            const auto numSamples = buffer.getNumSamples();
            const auto channels = buffer.getNumChannels();

            if (numSamples <= 0 || channels <= 0)
                return boundaries;

            const auto hop = juce::jmax (64, (int) std::lround (sampleRate * 0.01));
            const auto numHops = numSamples / hop;

            if (numHops < 8)
                return boundaries;

            std::vector<float> rms ((size_t) numHops, 0.0f);

            for (int h = 0; h < numHops; ++h)
            {
                float sum = 0.0f;

                for (int ch = 0; ch < channels; ++ch)
                {
                    const auto* data = buffer.getReadPointer (ch, h * hop);

                    for (int i = 0; i < hop; ++i)
                        sum += data[i] * data[i];
                }

                rms[(size_t) h] = std::sqrt (sum / (float) (hop * channels));
            }

            std::vector<float> smoothed = rms;

            for (int h = 1; h + 1 < numHops; ++h)
                smoothed[(size_t) h] = 0.25f * rms[(size_t) h - 1]
                                        + 0.5f * rms[(size_t) h]
                                        + 0.25f * rms[(size_t) h + 1];

            double total = 0.0;

            for (auto value : smoothed)
                total += (double) value;

            const auto mean = total / (double) numHops;

            if (mean <= 1.0e-6)
                return boundaries;

            // Sensitivity 0 cuts only at very deep quiet points, 1 cuts earlier.
            const auto threshold = (float) (mean * (0.55 - 0.4 * (double) juce::jlimit (0.0f, 1.0f, sensitivity)));
            const auto minHops = juce::jmax (1, (int) std::lround (minSliceSeconds * sampleRate / hop));

            bool wasLoud = smoothed[0] >= threshold;
            int lastBoundaryHop = 0;

            for (int h = 1; h < numHops; ++h)
            {
                const auto isLoud = smoothed[(size_t) h] >= threshold;

                if (wasLoud && ! isLoud && h - lastBoundaryHop >= minHops)
                {
                    boundaries.push_back (h * hop);
                    lastBoundaryHop = h;
                }

                wasLoud = isLoud;
            }

            return boundaries;
        }
    }

    std::vector<int> Slicer::findBoundaries (const AudioSource& source, const SliceSettings& settings)
    {
        std::vector<int> boundaries { 0 };

        const auto& buffer = source.getBuffer();
        const auto sampleRate = source.getSampleRate();
        const auto numSamples = buffer.getNumSamples();

        if (numSamples <= 0)
            return {};

        const auto minSamples = juce::jmax (32, (int) (settings.minSliceSeconds * sampleRate));

        switch (settings.mode)
        {
            case SliceMode::grid:
            {
                const auto step = sampleRate * 60.0 / juce::jmax (20.0, settings.bpm)
                                   / juce::jmax (1, settings.stepsPerBeat);

                for (double pos = step; pos < (double) numSamples; pos += step)
                    boundaries.push_back ((int) std::llround (pos));

                break;
            }

            case SliceMode::manual:
            {
                for (auto marker : settings.manualMarkers)
                    boundaries.push_back (marker);

                break;
            }

            case SliceMode::spectral:
            {
                for (const auto& onset : SpectralAnalyzer::detectOnsets (buffer, sampleRate, settings.sensitivity))
                    boundaries.push_back (onset.sample);

                break;
            }

            case SliceMode::rms:
            {
                for (auto boundary : findRmsValleys (buffer, sampleRate, settings.sensitivity,
                                                     settings.minSliceSeconds))
                    boundaries.push_back (boundary);

                break;
            }

            case SliceMode::fixedCount:
            {
                const auto count = juce::jlimit (2, 64, settings.fixedSliceCount);

                for (int i = 1; i < count; ++i)
                    boundaries.push_back ((int) std::llround ((double) i * (double) numSamples
                                                              / (double) count));

                break;
            }

            case SliceMode::silence:
            {
                for (const auto& region : findActiveRegions (buffer, sampleRate, settings.minSilenceDb,
                                                             juce::jmax (0.02, settings.minSliceSeconds)))
                    boundaries.push_back (region.start);

                break;
            }

            case SliceMode::hybrid:
            {
                TransientDetector::Settings ts;
                ts.sensitivity = settings.sensitivity;

                for (const auto& onset : TransientDetector::detect (buffer, sampleRate, ts))
                    boundaries.push_back (onset.sample);

                const auto step = sampleRate * 60.0 / juce::jmax (20.0, settings.bpm)
                                   / juce::jmax (1, settings.stepsPerBeat) * 2.0;

                for (double pos = step; pos < (double) numSamples; pos += step)
                    boundaries.push_back ((int) std::llround (pos));

                break;
            }

            case SliceMode::transient:
            default:
            {
                TransientDetector::Settings ts;
                ts.sensitivity = settings.sensitivity;

                for (const auto& onset : TransientDetector::detect (buffer, sampleRate, ts))
                    boundaries.push_back (onset.sample);

                break;
            }
        }

        cleanBoundaries (boundaries, numSamples, minSamples);
        return boundaries;
    }

    std::vector<Slice> Slicer::slice (const AudioSource& source, const SliceSettings& settings)
    {
        const auto& buffer = source.getBuffer();
        const auto sampleRate = source.getSampleRate();
        const auto numSamples = buffer.getNumSamples();

        std::vector<Slice> slices;

        if (numSamples <= 0)
            return slices;

        const auto minSamples = juce::jmax (32, (int) (settings.minSliceSeconds * sampleRate));

        if (settings.mode == SliceMode::silence)
        {
            const auto regions = findActiveRegions (buffer, sampleRate, settings.minSilenceDb,
                                                    juce::jmax (0.02, settings.minSliceSeconds));
            const auto pad = (int) (0.002 * sampleRate);

            for (const auto& region : regions)
            {
                Slice slice;
                slice.startSample = juce::jmax (0, region.start - pad);
                slice.endSample = juce::jmin (numSamples, region.end + pad);

                if (slice.getLengthSamples() >= minSamples)
                    slices.push_back (slice);
            }
        }
        else
        {
            const auto boundaries = findBoundaries (source, settings);

            for (size_t i = 0; i + 1 < boundaries.size(); ++i)
            {
                Slice slice;
                slice.startSample = boundaries[i];
                slice.endSample = boundaries[i + 1];

                if (slice.getLengthSamples() >= minSamples)
                    slices.push_back (slice);
            }
        }

        int id = 0;
        int analysed = 0;

        for (auto& slice : slices)
        {
            slice.id = id++;
            slice.sourceIndex = 0;

            if (settings.analysePitch && analysed < 400)
            {
                analysePitchForSlice (source, slice);
                ++analysed;
            }

            if (slice.pitch.isTonal())
                slice.tag = slice.pitch.noteName();
        }

        return slices;
    }
}
