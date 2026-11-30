#include "audio/Transport.h"

namespace phraz3
{
    void Transport::prepare (double sampleRateIn) noexcept
    {
        sampleRate.store (sampleRateIn > 0.0 ? sampleRateIn : 48000.0, std::memory_order_relaxed);
    }

    void Transport::setSampleRate (double newRate) noexcept
    {
        sampleRate.store (newRate > 0.0 ? newRate : 48000.0, std::memory_order_relaxed);
    }

    void Transport::setTempo (double bpm) noexcept
    {
        tempo.store (juce::jlimit (20.0, 300.0, bpm), std::memory_order_relaxed);
    }

    void Transport::setTimeSignature (TimeSignature ts) noexcept
    {
        ts.numerator = juce::jlimit (1, 32, ts.numerator);
        ts.denominator = juce::jlimit (1, 32, ts.denominator);
        timeSignature.store (ts, std::memory_order_relaxed);
    }

    void Transport::advance (int numSamples) noexcept
    {
        if (! isPlaying())
            return;

        position.fetch_add (numSamples, std::memory_order_relaxed);
    }

    void Transport::reset() noexcept
    {
        position.store (0, std::memory_order_relaxed);
    }

    void Transport::setPositionSamples (juce::int64 newPosition) noexcept
    {
        position.store (juce::jmax (juce::int64 (0), newPosition), std::memory_order_relaxed);
    }

    double Transport::getPositionSeconds() const noexcept
    {
        return (double) position.load (std::memory_order_relaxed) / sampleRate.load (std::memory_order_relaxed);
    }

    double Transport::getPpqPosition() const noexcept
    {
        const auto sr = sampleRate.load (std::memory_order_relaxed);
        const auto bpm = tempo.load (std::memory_order_relaxed);
        const auto ts = timeSignature.load (std::memory_order_relaxed);

        if (sr <= 0.0 || bpm <= 0.0 || ts.numerator <= 0)
            return 0.0;

        const auto beatsPerSecond = bpm / 60.0;
        const auto quarterNotesPerBar = 4.0 * (double) ts.numerator / (double) ts.denominator;

        juce::ignoreUnused (quarterNotesPerBar);
        return getPositionSeconds() * beatsPerSecond;
    }

    double Transport::getSecondsPerBar() const noexcept
    {
        const auto bpm = tempo.load (std::memory_order_relaxed);
        const auto ts = timeSignature.load (std::memory_order_relaxed);

        if (bpm <= 0.0 || ts.numerator <= 0)
            return 0.0;

        return 60.0 / bpm * 4.0 * (double) ts.numerator / (double) ts.denominator;
    }

    int Transport::getBarIndex() const noexcept
    {
        const auto barLength = getSecondsPerBar();
        if (barLength <= 0.0)
            return 0;

        return (int) std::floor (getPositionSeconds() / barLength);
    }

    double Transport::getBarPhase() const noexcept
    {
        const auto barLength = getSecondsPerBar();
        if (barLength <= 0.0)
            return 0.0;

        const auto phase = std::fmod (getPositionSeconds(), barLength) / barLength;
        return phase < 0.0 ? phase + 1.0 : phase;
    }

    double Transport::getSamplesPerStep (int stepsPerBar) const noexcept
    {
        return samplesPerStep (sampleRate.load (std::memory_order_relaxed),
                               tempo.load (std::memory_order_relaxed), stepsPerBar);
    }
}
