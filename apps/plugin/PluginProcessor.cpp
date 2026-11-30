#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace phraz3
{
    Phraz3AudioProcessor::Phraz3AudioProcessor()
        : AudioProcessor (BusesProperties()
                            .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                            .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
    {
    }

    void Phraz3AudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
    {
        state.prepareToPlay (sampleRate, samplesPerBlock);
        hostWasPlaying = false;

        inputSnapshot.setSize (2, juce::jmax (32, samplesPerBlock), false, true, false);
    }

    void Phraz3AudioProcessor::releaseResources()
    {
        state.player.stop();
    }

    bool Phraz3AudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
    {
        const auto output = layouts.getMainOutputChannelSet();

        if (output != juce::AudioChannelSet::mono() && output != juce::AudioChannelSet::stereo())
            return false;

        const auto input = layouts.getMainInputChannelSet();
        return input.isDisabled() || input == output;
    }

    void Phraz3AudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                             juce::MidiBuffer& midi)
    {
        juce::ScopedNoDenormals noDenormals;

        for (const auto metadata : midi)
            state.handleMidiMessage (metadata.getMessage());

        const auto numSamples = buffer.getNumSamples();
        const auto maxChannels = juce::jmin (2, buffer.getNumChannels());

        // Snapshot the DAW input before the phrase replaces the buffer, so it can
        // be recorded and/or monitored without an intermediate output buffer.
        if (maxChannels > 0 && numSamples <= inputSnapshot.getNumSamples())
        {
            for (int ch = 0; ch < maxChannels; ++ch)
                inputSnapshot.copyFrom (ch, 0, buffer, ch, 0, numSamples);

            if (state.isRecording())
                state.recorder.processBlock (inputSnapshot);
        }

        bool hostPlaying = false;

        if (auto* hostPlayHead = getPlayHead())
        {
            if (auto position = hostPlayHead->getPosition())
            {
                hostPlaying = position->getIsPlaying();

                if (hostPlaying && ! hostWasPlaying)
                    state.player.start();
                else if (! hostPlaying && hostWasPlaying)
                    state.player.stop();
            }
        }

        hostWasPlaying = hostPlaying;

        state.player.process (buffer, numSamples);

        if (state.isMonitoringInput() && getTotalNumInputChannels() > 0 && maxChannels > 0
             && numSamples <= inputSnapshot.getNumSamples())
        {
            const auto gain = state.getMonitorInputGain();

            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.addFrom (ch, 0, inputSnapshot, juce::jmin (ch, 1), 0, numSamples, gain);
        }
    }

    juce::AudioProcessorEditor* Phraz3AudioProcessor::createEditor()
    {
        return new Phraz3AudioProcessorEditor (*this);
    }

    void Phraz3AudioProcessor::getStateInformation (juce::MemoryBlock& destination)
    {
        auto project = state.buildProjectState();
        destination = project.toMemoryBlock();
    }

    void Phraz3AudioProcessor::setStateInformation (const void* data, int sizeInBytes)
    {
        ProjectState project;
        juce::String error;

        if (project.fromMemoryBlock (data, (size_t) sizeInBytes, error))
            state.applyProjectState (project);
    }

    //==========================================================================
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new phraz3::Phraz3AudioProcessor();
}
