#pragma once

#include "AppState.h"
#include "KeyboardMap.h"
#include "LayerConstellation.h"
#include "PhrazLookAndFeel.h"
#include "WaveformDisplay.h"
#include "WaveformSequencer.h"

namespace phraz3
{
    /**
        The main performance surface, laid out like Superslicer: a layer constellation,
        a full-width slice lane, a right rail of feel controls, and a bottom deck with
        Sequence / Generate / Keyboard / Effects pages.
    */
    class PerformView : public juce::Component
    {
    public:
        explicit PerformView (AppState& state);
        ~PerformView() override;

        void refresh();
        void setPlayheadStep (int step)         { sequencer.setPlayheadStep (step); }
        void showPageByName (const juce::String& name);

        /** Set by MainComponent so the layer button can open the detailed LAYERS page. */
        std::function<void()> onOpenLayers;

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        enum class Page { sequence = 0, generate, keyboard, effects };

        void showPage (Page page);
        void regenerate();
        void applySeedFromEditor();
        void loadLayer (int slot);
        void dragToDaw();
        void savePreset();
        void updateEnabledStates();
        void applyBusA();
        void applyBusB();
        void layoutTitleBar (juce::Rectangle<int> area);
        void layoutRightRail (juce::Rectangle<int> area);
        void layoutSequencePage (juce::Rectangle<int> area);
        void layoutGeneratePage (juce::Rectangle<int> area);
        void layoutEffectsPage (juce::Rectangle<int> area);

        AppState& state;

        LayerConstellation constellation;
        WaveformDisplay waveform;
        WaveformSequencer sequencer;
        KeyboardMap keyboard;

        // ---- title bar ----
        juce::TextButton dragButton       { "DRAG TO DAW" };
        juce::TextButton randomizeButton  { "RANDOMIZE" };
        juce::TextButton savePresetButton { "SAVE PRESET" };
        juce::TextButton layersButton     { "LAYERS" };
        juce::Label guideLabel;
        juce::ComboBox rootBox;
        juce::ComboBox scaleBox;

        // ---- right rail ----
        Knob chanceKnob      { "CHANCE", 0.0, 1.0, 0.0 };
        Knob nudgeKnob       { "NUDGE", 0.0, 1.0, 0.0 };
        Knob randomPitchKnob { "RND PITCH", 0.0, 1.0, 0.0 };
        Knob tightenKnob     { "TIGHTEN", 0.0, 1.0, 0.0 };
        Knob gainKnob        { "MASTER dB", -48.0, 6.0, -1.0, 0.1 };
        Knob transposeKnob   { "TRANSPOSE", -24.0, 24.0, 0.0, 1.0 };
        juce::TextButton varispeedButton { "VARISPEED" };
        juce::TextButton preserveButton  { "PRESERVE" };
        juce::TextButton autoMatchButton { "AUTO MATCH" };
        juce::TextButton mixButton       { "MIX TO SOURCE" };

        // ---- bottom deck ----
        juce::TextButton pageSequenceButton { "SEQUENCE" };
        juce::TextButton pageGenerateButton { "GENERATE" };
        juce::TextButton pageKeyboardButton { "KEYBOARD" };
        juce::TextButton pageEffectsButton  { "EFFECTS" };
        juce::TextButton undoButton         { "UNDO" };
        juce::TextButton redoButton         { "REDO" };

        // Sequence page.
        juce::TextButton generateButton { "GENERATE" };
        juce::TextButton rollButton     { "ROLL" };
        juce::TextButton newSeedButton  { "NEW SEED" };
        juce::TextButton mutateButton   { "MUTATE" };
        juce::TextButton clearButton    { "CLEAR" };
        juce::Label barsLabel, stepsLabel, rateLabel;
        juce::ComboBox barsBox, stepsBox, rateBox;

        // Generate page.
        Knob complexityKnob  { "COMPLEXITY",  0.0, 1.0, 0.6 };
        Knob randomnessKnob  { "RANDOMNESS",  0.0, 1.0, 0.35 };
        Knob repetitionKnob  { "REPETITION",  0.0, 1.0, 0.45 };
        Knob syncopationKnob { "SYNCOPATION", 0.0, 1.0, 0.30 };
        Knob diversityKnob   { "DIVERSITY",   0.0, 1.0, 0.60 };
        Knob densityKnob     { "DENSITY",     0.0, 1.0, 0.65 };
        Knob pitchVarKnob    { "PITCH VAR",   0.0, 1.0, 0.40 };
        Knob mutationKnob    { "MUTATION",    0.0, 1.0, 0.08 };
        juce::Label seedLabel;
        juce::TextEditor seedEditor;

        // Effects page.
        juce::TextButton busAButton { "BUS A ON" };
        juce::TextButton busBButton { "BUS B ON" };
        Knob busACutoffKnob    { "CUTOFF",   80.0, 18000.0, 6000.0, 1.0 };
        Knob busAResonanceKnob { "RESONANCE", 0.0, 0.95, 0.25 };
        Knob busADriveKnob     { "DRIVE",     0.0, 1.0, 0.25 };
        Knob busALevelKnob     { "LEVEL",     0.0, 1.0, 1.0 };
        Knob busBDelayKnob     { "DELAY",     0.25, 2.0, 0.75 };
        Knob busBFeedbackKnob  { "FEEDBACK",  0.0, 0.9, 0.35 };
        Knob busBReverbKnob    { "REVERB",    0.0, 1.0, 0.35 };
        Knob busBLevelKnob     { "LEVEL",     0.0, 1.0, 1.0 };

        Page currentPage = Page::sequence;

        juce::Rectangle<int> topBarArea;
        juce::Rectangle<int> rightRailArea;
        juce::Rectangle<int> pageArea;
        juce::Rectangle<int> busAArea;
        juce::Rectangle<int> busBArea;

        std::unique_ptr<juce::FileChooser> fileChooser;
        bool updating = false;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PerformView)
    };
}
