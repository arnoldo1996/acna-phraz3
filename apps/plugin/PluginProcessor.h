#pragma once

#include "AppState.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace phraz3
{
    /**
        VST3 wrapper around the shared engine.

        The plugin follows the host transport, processes its own generated phrase and
        stores the whole session (source path, slices, pattern, seed) in the host
        state so a project reopens exactly as it was left.
    */
    class Phraz3AudioProcessor : public juce::AudioProcessor
    {
    public:
        Phraz3AudioProcessor();
        ~Phraz3AudioProcessor() override = default;

        void prepareToPlay (double sampleRate, int samplesPerBlock) override;
        void releaseResources() override;

        bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

        void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

        juce::AudioProcessorEditor* createEditor() override;
        bool hasEditor() const override                     { return true; }

        const juce::String getName() const override         { return JucePlugin_Name; }

        bool acceptsMidi() const override                   { return true; }
        bool producesMidi() const override                  { return false; }
        bool isMidiEffect() const override                  { return false; }
        double getTailLengthSeconds() const override        { return 2.0; }

        int getNumPrograms() override                       { return 1; }
        int getCurrentProgram() override                    { return 0; }
        void setCurrentProgram (int) override               {}
        const juce::String getProgramName (int) override    { return "Default"; }
        void changeProgramName (int, const juce::String&) override {}

        void getStateInformation (juce::MemoryBlock& destination) override;
        void setStateInformation (const void* data, int sizeInBytes) override;

        AppState& getAppState() noexcept                    { return state; }

    private:
        AppState state;
        bool hostWasPlaying = false;
        juce::AudioBuffer<float> inputSnapshot;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Phraz3AudioProcessor)
    };
}
