#pragma once

#include "AppState.h"
#include "PhrazLookAndFeel.h"

namespace phraz3
{
    class ExportView : public juce::Component
    {
    public:
        explicit ExportView (AppState& state);

        void refresh();
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        AudioRenderer::Options buildOptions() const;
        void exportSingle();
        void exportBatch();
        void exportMidi();
        void dragOut();
        void appendLog (const juce::String& line, bool error = false);
        juce::String prefix() const;

        AppState& state;

        juce::ComboBox bitDepthBox;
        juce::Label bitDepthLabel, tailLabel, variationsLabel, prefixLabel;
        juce::ToggleButton normaliseButton { "NORMALISE" };

        Knob tailKnob { "TAIL", 0.0, 2.0, 0.3, 0.05 };
        Knob variationsKnob { "VARIATIONS", 1.0, 64.0, 8.0, 1.0 };

        juce::TextEditor prefixEditor;
        juce::TextButton exportButton { "EXPORT PHRASE WAV" };
        juce::TextButton batchButton { "EXPORT VARIATION BANK" };
        juce::TextButton midiButton { "EXPORT MIDI" };
        juce::TextButton dragButton { "DRAG TO DAW" };

        juce::TextEditor log;

        std::unique_ptr<juce::FileChooser> fileChooser;
    };
}
