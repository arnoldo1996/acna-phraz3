#include "audio/LayerStack.h"

#include "audio/SourceManager.h"
#include "manipulation/TimeStretcher.h"

namespace phraz3
{
    namespace
    {
        juce::AudioBuffer<float> processLayer (const LayerSettings& layer, double sampleRate)
        {
            if (layer.source == nullptr)
                return {};

            juce::AudioBuffer<float> buffer (layer.source->getBuffer());

            if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0)
                return {};

            if (std::abs (layer.source->getSampleRate() - sampleRate) > 0.5)
                buffer = SourceManager::resample (buffer, layer.source->getSampleRate(), sampleRate);

            const auto transpose = juce::jlimit (-24, 24, layer.transpose);

            if (transpose != 0)
            {
                // WSOLA stretch followed by an equal resample: pitch moves, duration
                // returns to its original length.
                const auto pitchRatio = std::pow (2.0, (double) transpose / 12.0);
                buffer = TimeStretcher::stretch (buffer, pitchRatio, sampleRate);
                buffer = SourceManager::resample (buffer, sampleRate * pitchRatio, sampleRate);
            }

            const auto stretch = juce::jlimit (0.25, 4.0, layer.stretch);

            if (std::abs (stretch - 1.0) > 1.0e-4)
                buffer = TimeStretcher::stretch (buffer, stretch, sampleRate);

            return buffer;
        }
    }

    bool LayerStack::addSource (const AudioSource::Ptr& source, juce::String& error)
    {
        if (source == nullptr)
        {
            error = "The loop could not be read.";
            return false;
        }

        for (int i = 0; i < maxLayers; ++i)
        {
            if (layers[(size_t) i].isEmpty())
                return addSource (source, i, error);
        }

        error = "All four layer slots are full. Remove a loop first.";
        return false;
    }

    bool LayerStack::addSource (const AudioSource::Ptr& source, int slot, juce::String& error)
    {
        if (source == nullptr || ! juce::isPositiveAndBelow (slot, maxLayers))
        {
            error = "Invalid layer slot.";
            return false;
        }

        auto& layer = layers[(size_t) slot];

        layer = LayerSettings {};
        layer.source = source;
        layer.gainDb = 0.0f;
        layer.transpose = 0;
        layer.stretch = 1.0;
        layer.autoMatch = true;

        analyseLayer (slot);
        return true;
    }

    void LayerStack::removeLayer (int index)
    {
        if (juce::isPositiveAndBelow (index, maxLayers))
            layers[(size_t) index] = LayerSettings {};
    }

    void LayerStack::clear()
    {
        for (auto& layer : layers)
            layer = LayerSettings {};
    }

    int LayerStack::getNumLayers() const noexcept
    {
        auto count = 0;

        for (const auto& layer : layers)
            if (! layer.isEmpty())
                ++count;

        return count;
    }

    int LayerStack::getNumActive() const noexcept
    {
        const auto anySolo = std::any_of (layers.begin(), layers.end(),
                                          [] (const LayerSettings& layer)
                                          {
                                              return layer.solo && ! layer.isEmpty();
                                          });

        auto count = 0;

        for (const auto& layer : layers)
        {
            if (layer.isEmpty() || layer.mute)
                continue;

            if (anySolo && ! layer.solo)
                continue;

            ++count;
        }

        return count;
    }

    bool LayerStack::isEmpty() const noexcept
    {
        return getNumLayers() == 0;
    }

    LayerSettings& LayerStack::getLayer (int index)
    {
        return layers[(size_t) juce::jlimit (0, maxLayers - 1, index)];
    }

    const LayerSettings& LayerStack::getLayer (int index) const
    {
        return layers[(size_t) juce::jlimit (0, maxLayers - 1, index)];
    }

    void LayerStack::analyseLayer (int index)
    {
        if (! juce::isPositiveAndBelow (index, maxLayers))
            return;

        auto& layer = layers[(size_t) index];

        if (layer.source == nullptr)
        {
            layer.tempo = {};
            layer.key = {};
            return;
        }

        layer.tempo = TempoKeyDetector::detectTempo (*layer.source);
        layer.key = TempoKeyDetector::detectKey (*layer.source);
    }

    void LayerStack::analyseAll()
    {
        for (int i = 0; i < maxLayers; ++i)
            analyseLayer (i);
    }

    int LayerStack::nearestTranspose (int sourceRoot, int targetRoot)
    {
        auto delta = (targetRoot - sourceRoot) % 12;

        if (delta > 6)
            delta -= 12;

        if (delta < -6)
            delta += 12;

        return delta;
    }

    double LayerStack::tempoStretch (double sourceBpm, double targetBpm)
    {
        if (sourceBpm <= 0.0 || targetBpm <= 0.0)
            return 1.0;

        return juce::jlimit (0.25, 4.0, sourceBpm / targetBpm);
    }

    void LayerStack::autoMatch (int index, double targetTempo, int targetRoot)
    {
        if (! juce::isPositiveAndBelow (index, maxLayers))
            return;

        auto& layer = layers[(size_t) index];

        if (layer.source == nullptr)
            return;

        if (layer.tempo.valid)
            layer.stretch = tempoStretch (layer.tempo.bpm, targetTempo);

        if (layer.key.valid && targetRoot >= 0)
            layer.transpose = nearestTranspose (layer.key.root, targetRoot);
    }

    void LayerStack::autoMatchAll (double targetTempo, int targetRoot)
    {
        for (int i = 0; i < maxLayers; ++i)
        {
            auto& layer = layers[(size_t) i];

            if (layer.source != nullptr && layer.autoMatch)
                autoMatch (i, targetTempo, targetRoot);
        }
    }

    juce::AudioBuffer<float> LayerStack::renderMix (double sampleRate) const
    {
        if (sampleRate <= 0.0)
            return {};

        const auto anySolo = std::any_of (layers.begin(), layers.end(),
                                          [] (const LayerSettings& layer)
                                          {
                                              return layer.solo && ! layer.isEmpty();
                                          });

        struct Rendered
        {
            juce::AudioBuffer<float> buffer;
            float gain = 1.0f;
            float pan = 0.0f;
        };

        std::vector<Rendered> rendered;
        auto length = 0;

        for (const auto& layer : layers)
        {
            if (layer.isEmpty() || layer.mute)
                continue;

            if (anySolo && ! layer.solo)
                continue;

            auto buffer = processLayer (layer, sampleRate);

            if (buffer.getNumSamples() <= 0)
                continue;

            length = juce::jmax (length, buffer.getNumSamples());
            rendered.push_back ({ std::move (buffer),
                                  juce::Decibels::decibelsToGain (layer.gainDb),
                                  juce::jlimit (-1.0f, 1.0f, layer.pan) });
        }

        if (rendered.empty() || length <= 0)
            return {};

        juce::AudioBuffer<float> mix (2, length);
        mix.clear();

        constexpr auto sqrtTwo = juce::MathConstants<float>::sqrt2;

        for (const auto& entry : rendered)
        {
            const auto angle = (entry.pan + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
            const auto leftGain = std::cos (angle) * sqrtTwo * entry.gain;
            const auto rightGain = std::sin (angle) * sqrtTwo * entry.gain;
            const auto channels = entry.buffer.getNumChannels();

            for (int ch = 0; ch < channels; ++ch)
            {
                const auto* source = entry.buffer.getReadPointer (ch);
                const auto channel = channels == 1 ? 0 : (ch == 0 ? 0 : 1);

                for (int i = 0; i < entry.buffer.getNumSamples(); ++i)
                {
                    const auto value = source[i];

                    if (channels == 1)
                    {
                        mix.addSample (0, i, value * leftGain);
                        mix.addSample (1, i, value * rightGain);
                    }
                    else
                    {
                        const auto balance = channel == 0
                                                 ? (entry.pan > 0.0f ? 1.0f - entry.pan : 1.0f)
                                                 : (entry.pan < 0.0f ? 1.0f + entry.pan : 1.0f);

                        mix.addSample (channel, i, value * entry.gain * balance);
                    }
                }
            }
        }

        const auto peak = mix.getMagnitude (0, mix.getNumSamples());

        if (peak > 0.95f)
            mix.applyGain (0.95f / peak);

        return mix;
    }

    AudioSource::Ptr LayerStack::renderSource (const juce::String& name, double sampleRate) const
    {
        auto buffer = renderMix (sampleRate);

        if (buffer.getNumSamples() <= 0)
            return nullptr;

        return new AudioSource (name, std::move (buffer), sampleRate);
    }
}
