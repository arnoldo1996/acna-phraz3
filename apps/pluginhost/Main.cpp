#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>

/**
    Minimal VST3 host used to load ACNA PHRAZ3 the way a DAW would.

    It exists for two reasons: to prove the exported plug-in really loads through
    the standard VST3 path, and to show the plug-in editor in a host window.
*/

namespace
{
    constexpr int toolbarHeight = 44;

    class HostPlayHead : public juce::AudioPlayHead
    {
    public:
        void setPlaying (bool shouldPlay) noexcept { playing.store (shouldPlay); }
        bool isPlaying() const noexcept           { return playing.load(); }
        void reset() noexcept                     { ppq.store (0.0); }
        void advance (double beats) noexcept      { ppq.fetch_add (beats); }

        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo info;
            info.setIsPlaying (playing.load());
            info.setBpm (140.0);
            info.setPpqPosition (ppq.load());
            info.setTimeSignature (TimeSignature { 4, 4 });
            return info;
        }

    private:
        std::atomic<bool> playing { false };
        std::atomic<double> ppq { 0.0 };
    };

    class PluginHostComponent : public juce::Component,
                                private juce::Timer
    {
    public:
        explicit PluginHostComponent (const juce::File& pluginFile)
        {
            formats.addDefaultFormats();

            addAndMakeVisible (playButton);
            addAndMakeVisible (stopButton);
            addAndMakeVisible (status);

            playButton.setColour (juce::TextButton::buttonColourId,
                                  juce::Colour (0xffc9f75a).withAlpha (0.18f));
            playButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffc9f75a));
            stopButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff191d25));

            playButton.onClick = [this]
            {
                playHead.setPlaying (true);
                lastTick = juce::Time::getMillisecondCounterHiRes();
            };

            stopButton.onClick = [this]
            {
                playHead.setPlaying (false);
                playHead.reset();
            };

            status.setColour (juce::Label::textColourId, juce::Colour (0xff7e8798));
            status.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(),
                                                           11.0f, juce::Font::plain)));
            status.setText ("Loading plug-in...", juce::dontSendNotification);

            loadPlugin (pluginFile);
        }

        ~PluginHostComponent() override
        {
            stopTimer();
            deviceManager.removeAudioCallback (&player);
            player.setProcessor (nullptr);

            if (instance != nullptr)
                instance->setPlayHead (nullptr);

            instance.reset();
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (juce::Colour (0xff0a0b0e));

            auto toolbar = getLocalBounds().removeFromTop (toolbarHeight);

            g.setColour (juce::Colour (0xff11141a));
            g.fillRect (toolbar);

            g.setColour (juce::Colour (0xff242a33));
            g.drawHorizontalLine (toolbar.getBottom() - 1, 0.0f, (float) getWidth());

            g.setColour (juce::Colour (0xffc9f75a));
            g.setFont (juce::Font (juce::FontOptions (13.0f).withStyle ("Bold")));
            g.drawText ("VST3 HOST", 12, 0, 100, toolbarHeight, juce::Justification::centredLeft);

            g.setColour (juce::Colour (0xffe9edf3));
            g.setFont (juce::Font (juce::FontOptions (13.0f)));
            g.drawText (pluginName, 118, 0, 300, toolbarHeight, juce::Justification::centredLeft);
        }

        void resized() override
        {
            auto toolbar = getLocalBounds().removeFromTop (toolbarHeight);

            playButton.setBounds (toolbar.removeFromRight (80).reduced (4, 8));
            toolbar.removeFromRight (6);
            stopButton.setBounds (toolbar.removeFromRight (64).reduced (4, 8));

            toolbar.removeFromLeft (430);
            status.setBounds (toolbar.withTrimmedRight (6));

            if (editor != nullptr)
                editor->setBounds (getLocalBounds().withTrimmedTop (toolbarHeight));
        }

    private:
        void loadPlugin (const juce::File& pluginFile)
        {
            juce::VST3PluginFormat format;
            juce::OwnedArray<juce::PluginDescription> descriptions;
            format.findAllTypesForFile (descriptions, pluginFile.getFullPathName());

            if (descriptions.isEmpty())
            {
                status.setText ("No VST3 found at " + pluginFile.getFullPathName(),
                                juce::dontSendNotification);
                return;
            }

            pluginName = descriptions[0]->name;
            status.setText (pluginFile.getFileName(), juce::dontSendNotification);
            resized();
            repaint();

            juce::String error;
            auto newInstance = formats.createPluginInstance (*descriptions[0], 48000.0, 512, error);

            finishLoading (std::move (newInstance), error);
        }

        void finishLoading (std::unique_ptr<juce::AudioPluginInstance> newInstance,
                            const juce::String& error)
        {
            if (newInstance == nullptr)
            {
                status.setText ("Load failed: " + error, juce::dontSendNotification);
                return;
            }

            instance = std::move (newInstance);
            instance->setPlayHead (&playHead);
            instance->enableAllBuses();

            player.setProcessor (instance.get());

            const auto deviceError = deviceManager.initialiseWithDefaultDevices (0, 2);

            if (juce::SystemStats::getEnvironmentVariable ("PHRASE_HOST_SILENT", {}) != "1")
                deviceManager.addAudioCallback (&player);

            editor = instance->createEditorIfNeeded();

            if (editor != nullptr)
            {
                addAndMakeVisible (*editor);
                setSize (editor->getWidth(), editor->getHeight() + toolbarHeight);
            }
            else
            {
                setSize (900, 300);
            }

            resized();

            juce::String info;

            if (deviceError.isNotEmpty())
            {
                info = "Audio: " + deviceError;
            }
            else
            {
                auto* device = deviceManager.getCurrentAudioDevice();

                info = juce::String (instance->getTotalNumInputChannels()) + " in / "
                         + juce::String (instance->getTotalNumOutputChannels()) + " out";

                if (device != nullptr)
                    info << "  |  " << juce::String (device->getCurrentSampleRate() / 1000.0, 1) << " kHz";
            }

            status.setText (info, juce::dontSendNotification);

            startTimerHz (30);
            repaint();
        }

        void timerCallback() override
        {
            const auto now = juce::Time::getMillisecondCounterHiRes();

            if (playHead.isPlaying() && lastTick > 0.0)
                playHead.advance ((now - lastTick) / 1000.0 * 140.0 / 60.0);

            lastTick = now;
        }

        juce::AudioPluginFormatManager formats;
        juce::AudioDeviceManager deviceManager;
        juce::AudioProcessorPlayer player;
        HostPlayHead playHead;

        std::unique_ptr<juce::AudioPluginInstance> instance;
        juce::AudioProcessorEditor* editor = nullptr;

        juce::TextButton playButton { "PLAY" };
        juce::TextButton stopButton { "STOP" };
        juce::Label status;
        juce::String pluginName { "ACNA PHRAZ3" };

        double lastTick = 0.0;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginHostComponent)
    };

    class HostWindow : public juce::DocumentWindow
    {
    public:
        explicit HostWindow (const juce::File& pluginFile)
            : DocumentWindow ("ACNA PHRAZ3  -  VST3 HOST", juce::Colour (0xff0a0b0e),
                              DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            setResizable (true, false);
            setContentOwned (new PluginHostComponent (pluginFile), true);
            setResizeLimits (800, 500, 3200, 1900);

            if (auto* component = getContentComponent())
                centreWithSize (component->getWidth(), component->getHeight() + 34);

            setVisible (true);
        }

        void closeButtonPressed() override
        {
            juce::JUCEApplication::getInstance()->systemRequestedQuit();
        }
    };

    juce::File findPluginFile (const juce::String& commandLine)
    {
        juce::StringArray tokens;
        tokens.addTokens (commandLine, " ", "\"");

        for (const auto& token : tokens)
        {
            const auto candidate = juce::File::getCurrentWorkingDirectory().getChildFile (token);

            if (candidate.exists() && candidate.getFileExtension().equalsIgnoreCase (".vst3"))
                return candidate;
        }

        const auto cwd = juce::File::getCurrentWorkingDirectory();
        const auto relativePath = juce::String ("PHRAZ3_artefacts/Release/VST3/ACNA PHRAZ3.vst3");

        const auto candidates = juce::Array<juce::File> {
            cwd.getChildFile ("build").getChildFile (relativePath),
            juce::File::getSpecialLocation (juce::File::currentExecutableFile)
                .getParentDirectory().getParentDirectory().getParentDirectory()
                .getChildFile (relativePath)
        };

        for (const auto& file : candidates)
            if (file.exists())
                return file;

        return candidates[0];
    }

    class HostApplication : public juce::JUCEApplication
    {
    public:
        const juce::String getApplicationName() override    { return "PHRAZ3 Plugin Host"; }
        const juce::String getApplicationVersion() override { return "0.1.0"; }
        bool moreThanOneInstanceAllowed() override          { return true; }

        void initialise (const juce::String& commandLine) override
        {
            window = std::make_unique<HostWindow> (findPluginFile (commandLine));
        }

        void shutdown() override { window.reset(); }

        void systemRequestedQuit() override { quit(); }
        void anotherInstanceStarted (const juce::String&) override {}

    private:
        std::unique_ptr<HostWindow> window;
    };
}

START_JUCE_APPLICATION (HostApplication)
