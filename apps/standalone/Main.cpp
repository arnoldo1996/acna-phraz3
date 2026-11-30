#include "AppState.h"
#include "MainComponent.h"
#include "PhrazLookAndFeel.h"
#include "manipulation/TimeStretcher.h"

#include <juce_audio_devices/juce_audio_devices.h>

namespace
{
    class MidiBridge : public juce::MidiInputCallback
    {
    public:
        explicit MidiBridge (phraz3::AppState& stateIn) : state (stateIn) {}

        void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& message) override
        {
            state.handleMidiMessage (message);
        }

    private:
        phraz3::AppState& state;
    };

    class AudioEngine : public juce::AudioIODeviceCallback
    {
    public:
        explicit AudioEngine (phraz3::AppState& stateIn) : state (stateIn) {}

        void audioDeviceAboutToStart (juce::AudioIODevice* device) override
        {
            if (device != nullptr)
                state.prepareToPlay (device->getCurrentSampleRate(),
                                     device->getCurrentBufferSizeSamples());
        }

        void audioDeviceStopped() override {}

        void audioDeviceIOCallbackWithContext (const float* const* inputChannelData,
                                               int numInputChannels,
                                               float* const* outputChannelData,
                                               int numOutputChannels,
                                               int numSamples,
                                               const juce::AudioIODeviceCallbackContext&) override
        {
            for (int ch = 0; ch < numOutputChannels; ++ch)
                if (outputChannelData[ch] != nullptr)
                    juce::FloatVectorOperations::clear (outputChannelData[ch], numSamples);

            if (numInputChannels > 0 && state.isRecording())
                state.recorder.processChannels (inputChannelData, numInputChannels, numSamples);

            if (numOutputChannels <= 0)
                return;

            juce::AudioBuffer<float> output (outputChannelData, numOutputChannels, numSamples);
            state.player.process (output, numSamples);

            if (state.isMonitoringInput() && numInputChannels > 0)
            {
                const auto gain = state.getMonitorInputGain();

                for (int ch = 0; ch < numOutputChannels; ++ch)
                {
                    const auto* input = inputChannelData[juce::jmin (ch, numInputChannels - 1)];

                    if (input != nullptr && outputChannelData[ch] != nullptr)
                        juce::FloatVectorOperations::addWithMultiply (outputChannelData[ch], input,
                                                                      gain, numSamples);
                }
            }
        }

    private:
        phraz3::AppState& state;
    };

    class MainWindow : public juce::DocumentWindow
    {
    public:
        explicit MainWindow (const juce::String& name)
            : DocumentWindow (name, phraz3::theme::bg, DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            setResizable (true, false);
            setResizeLimits (900, 620, 3200, 1900);

            auto error = deviceManager.initialiseWithDefaultDevices (2, 2);

            if (error.isNotEmpty())
                deviceManager.initialiseWithDefaultDevices (0, 2);

            audioEngine = std::make_unique<AudioEngine> (state);
            deviceManager.addAudioCallback (audioEngine.get());

            for (const auto& device : juce::MidiInput::getAvailableDevices())
                deviceManager.setMidiInputDeviceEnabled (device.identifier, true);

            deviceManager.addMidiInputDeviceCallback ({}, &midiBridge);

            auto* content = new phraz3::MainComponent (state);
            setContentOwned (content, true);

            auto area = juce::Rectangle<int> (0, 0, 1280, 780);

            if (auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
                area = display->userArea;

            const auto width = juce::jmax (900, juce::jmin (1320, area.getWidth() - 40));
            const auto height = juce::jmax (620, juce::jmin (840, area.getHeight() - 60));

            centreWithSize (width, height);
            setVisible (true);

            const auto arguments = juce::JUCEApplication::getInstance() != nullptr
                                     ? juce::JUCEApplication::getInstance()->getCommandLineParameters()
                                     : juce::String();

            if (arguments.contains ("--demo"))
            {
                state.loadDemo();

                // Optional layer-stack demo used for screenshots and manual checks:
                // the demo loop plus a stretched copy, both analysed and matched.
                if (arguments.contains ("--layers"))
                {
                    juce::String layerError;
                    auto first = state.getSource();

                    if (first != nullptr)
                        state.layerStack.addSource (first, 0, layerError);

                    if (first != nullptr)
                    {
                        auto second = phraz3::AudioSource::Ptr (new phraz3::AudioSource (
                            "Demo Loop B",
                            phraz3::TimeStretcher::stretch (first->getBuffer(), 1.16,
                                                            state.getSampleRate()),
                            state.getSampleRate()));

                        state.sources.addSource (second);
                        state.layerStack.addSource (second, 1, layerError);
                    }

                    state.layerStack.autoMatchAll (state.getTempo(), state.getProjectRootPitchClass());
                }
            }
            else
            {
                juce::StringArray tokens;
                tokens.addTokens (arguments, " ", "\"");

                for (const auto& token : tokens)
                {
                    const auto candidate = juce::File::getCurrentWorkingDirectory().getChildFile (token);

                    if (candidate.existsAsFile()
                         && (candidate.hasFileExtension ("wav") || candidate.hasFileExtension ("aif")
                              || candidate.hasFileExtension ("aiff") || candidate.hasFileExtension ("flac")
                              || candidate.hasFileExtension ("phraz3")))
                    {
                        juce::String loadError;

                        if (! state.loadProject (candidate, loadError))
                            state.loadFile (candidate, loadError);

                        break;
                    }
                }
            }

            juce::StringArray args;
            args.addTokens (arguments, " ", "\"");

            for (const auto& arg : args)
                if (arg.startsWith ("--tab="))
                    content->showTab (arg.fromFirstOccurrenceOf ("=", false, false));

            for (const auto& arg : args)
                if (arg.startsWith ("--page="))
                    content->showPageByName (arg.fromFirstOccurrenceOf ("=", false, false));
        }

        ~MainWindow() override
        {
            deviceManager.removeMidiInputDeviceCallback ({}, &midiBridge);
            deviceManager.removeAudioCallback (audioEngine.get());
        }

        void closeButtonPressed() override
        {
            juce::JUCEApplication::getInstance()->systemRequestedQuit();
        }

    private:
        phraz3::AppState state;
        MidiBridge midiBridge { state };
        std::unique_ptr<AudioEngine> audioEngine;
        juce::AudioDeviceManager deviceManager;
    };

    class PhrazApplication : public juce::JUCEApplication
    {
    public:
        const juce::String getApplicationName() override    { return "ACNA PHRAZ3"; }
        const juce::String getApplicationVersion() override { return "0.1.0"; }
        bool moreThanOneInstanceAllowed() override          { return true; }

        void initialise (const juce::String&) override
        {
            lookAndFeel = std::make_unique<phraz3::PhrazLookAndFeel>();
            juce::LookAndFeel::setDefaultLookAndFeel (lookAndFeel.get());

            mainWindow = std::make_unique<MainWindow> (getApplicationName());
        }

        void shutdown() override
        {
            mainWindow.reset();
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
            lookAndFeel.reset();
        }

        void systemRequestedQuit() override { quit(); }
        void anotherInstanceStarted (const juce::String&) override {}

    private:
        std::unique_ptr<phraz3::PhrazLookAndFeel> lookAndFeel;
        std::unique_ptr<MainWindow> mainWindow;
    };
}

START_JUCE_APPLICATION (PhrazApplication)
