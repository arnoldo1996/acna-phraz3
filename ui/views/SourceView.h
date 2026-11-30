#pragma once

#include "AppState.h"
#include "WaveformDisplay.h"

namespace phraz3
{
    class SourceView : public juce::Component,
                       public juce::FileDragAndDropTarget
    {
    public:
        explicit SourceView (AppState& state);
        ~SourceView() override;

        void refresh();
        void paint (juce::Graphics&) override;
        void resized() override;

        bool isInterestedInFileDrag (const juce::StringArray& files) override;
        void fileDragEnter (const juce::StringArray&, int, int) override;
        void fileDragExit (const juce::StringArray&) override;
        void filesDropped (const juce::StringArray& files, int x, int y) override;

    private:
        class SourceListModel;

        void importAudio();
        void openProject();
        void saveProject();
        void savePreset();
        void loadPreset();
        void toggleRecording();
        void importFile (const juce::File& file);

        AppState& state;

        juce::TextButton importButton { "IMPORT AUDIO" };
        juce::TextButton recordButton { "REC" };
        juce::TextButton openButton { "OPEN" };
        juce::TextButton saveButton { "SAVE" };
        juce::TextButton presetSaveButton { "SAVE PRESET" };
        juce::TextButton presetLoadButton { "LOAD PRESET" };
        juce::TextButton demoButton { "LOAD DEMO PHRASE" };
        juce::TextButton monitorButton { "MONITOR IN" };
        juce::Slider monitorGain;

        juce::Label midiLabel;
        juce::ComboBox midiBox;
        int lastMidiActivity = 0;
        int midiFlash = 0;

        juce::ListBox sourceList;
        std::unique_ptr<SourceListModel> sourceModel;

        WaveformDisplay waveform;

        std::unique_ptr<juce::FileChooser> fileChooser;
        bool dragActive = false;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SourceView)
    };
}
