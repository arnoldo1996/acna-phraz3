#pragma once

#include <juce_events/juce_events.h>

#include "audio/Recorder.h"
#include "audio/LayerStack.h"
#include "audio/SourceManager.h"
#include "audio/Transport.h"
#include "export/AudioRenderer.h"
#include "generation/PhraseGenerator.h"
#include "manipulation/SliceRenderCache.h"
#include "manipulation/VariantRenderCache.h"
#include "playback/MidiControl.h"
#include "playback/PhrasePlayer.h"
#include "project/ProjectState.h"
#include "slicing/SliceManager.h"
#include "slicing/Slicer.h"

namespace phraz3
{
    /**
        The session model shared by the standalone app and the plugin editor.

        It owns every engine object and is the only place that pushes changes into
        the real-time player, which keeps the audio thread free of UI concerns.
    */
    class AppState : public juce::ChangeBroadcaster,
                     private juce::AsyncUpdater
    {
    public:
        AppState();
        ~AppState() override;

        void prepareToPlay (double sampleRateIn, int blockSizeIn);
        double getSampleRate() const noexcept       { return engineSampleRate; }

        // ---- source ----
        AudioSource::Ptr loadFile (const juce::File& file, juce::String& error);
        void loadDemo();
        void adoptSource (AudioSource::Ptr source, bool resetSession);
        AudioSource::Ptr getSource() const          { return currentSource; }
        int getSourceIndex() const noexcept         { return currentSourceIndex; }
        juce::String getSourceName() const;

        // ---- recording ----
        bool beginRecording (double maxSeconds = 120.0);
        AudioSource::Ptr endRecording();
        bool isRecording() const noexcept           { return recorder.isRecording(); }
        float getRecordLevel() const noexcept       { return recorder.getLevel(); }
        double getRecordedSeconds() const noexcept  { return recorder.getRecordedSeconds(); }

        // ---- slicing ----
        void sliceCurrent (const SliceSettings& settings);
        void clearSlices();
        void selectSlice (int index);
        int getSelectedSlice() const noexcept       { return selectedSlice; }
        void auditionSlice (int index);
        void auditionSelectedSlice();
        void setSliceGain (int index, float gain);
        void addManualSlice (int startSample, int endSample);
        void setSliceBounds (int index, int startSample, int endSample);
        void setSliceFx (int index, const SliceFx& fx);
        SliceFx getSliceFx (int index) const;
        void analyseSlices();
        void setSelectedStep (int index);

        // ---- phrase ----
        void generate (uint64_t seed);
        void generateWithCurrentSeed()              { generate (0); }
        void newSeedAndGenerate();
        void randomizeAll();
        void mutate();
        void patternEdited();
        void setBars (int bars);
        void setStepsPerBar (int steps);
        void setScaleRoot (int root);
        void setScaleType (int type);
        void clearPattern();
        void undo();
        void redo();
        bool canUndo() const noexcept               { return ! patternUndo.empty(); }
        bool canRedo() const noexcept               { return ! patternRedo.empty(); }

        // ---- playback ----
        void play();
        void stop();
        void togglePlay();
        bool isPlaying() const noexcept             { return player.isPlaying(); }
        void setTempo (double bpm);
        double getTempo() const noexcept            { return tempo; }
        void setMasterGainDb (float db);
        float getMasterGainDb() const noexcept      { return juce::Decibels::gainToDecibels (masterGain, -60.0f); }
        void setTransposeSemitones (int semitones);
        int getTransposeSemitones() const noexcept  { return transposeSemitones; }
        void setPitchMode (PitchMode mode);
        PitchMode getPitchMode() const noexcept     { return pitchMode; }
        void setPhraseRate (double rate);
        double getPhraseRate() const noexcept       { return phraseRate; }
        void setMonitorInput (bool shouldMonitor);
        bool isMonitoringInput() const noexcept     { return monitorInput; }
        void setMonitorInputGainDb (float db);
        float getMonitorInputGain() const noexcept  { return monitorInputGain; }
        void setMidiTriggerMode (MidiTriggerMode mode);
        MidiTriggerMode getMidiTriggerMode() const noexcept { return midiTriggerMode; }
        void handleMidiMessage (const juce::MidiMessage& message) noexcept;
        int getMidiActivityCount() const noexcept   { return midiActivity.load (std::memory_order_relaxed); }
        void setSlicePan (int index, float pan);
        void setSliceStretch (int index, float stretch);
        void setSliceFade (int index, float fade);
        void setSliceBus (int index, int bus);
        void setBusA (const BusASettings& settings);
        void setBusB (const BusBSettings& settings);
        BusASettings getBusA() const noexcept { return busA; }
        BusBSettings getBusB() const noexcept { return busB; }
        void setFeel (float chance, float nudge, float randomPitch, float tighten);
        float getFeelChance() const noexcept        { return feelChance; }
        float getFeelNudge() const noexcept         { return feelNudge; }
        float getFeelRandomPitch() const noexcept   { return feelRandomPitch; }
        float getFeelTighten() const noexcept       { return feelTighten; }
        void roll();
        void splitSelectedSlice();
        int getRenderedVariantCount() const noexcept { return variantCache.getCachedCount(); }
        int getPendingVariantCount() const noexcept  { return variantCache.getPendingCount(); }

        // ---- project ----
        ProjectState buildProjectState() const;
        void applyProjectState (const ProjectState& project);
        bool saveProject (const juce::File& file, juce::String& error);
        bool loadProject (const juce::File& file, juce::String& error);
        bool savePreset (const juce::File& file, juce::String& error);
        bool loadPreset (const juce::File& file, juce::String& error);
        bool renderDragFile (juce::File& file, juce::String& error);

        void setStatus (const juce::String& message);
        juce::String getStatus() const              { return status; }

        // ---- loop layers ----
        bool addLayerFile (const juce::File& file, juce::String& error, int preferredSlot = -1);
        void autoMatchLayers();
        bool mixLayersToSource (juce::String& error);
        int getProjectRootPitchClass() const;
        bool isProjectMinor() const;

        // ---- model ----
        SourceManager sources;
        SliceManager sliceManager;
        PhrasePlayer player;
        Transport transport;
        Recorder recorder;
        LayerStack layerStack;

        Pattern pattern;
        GenerationParams params;

        SliceSettings sliceSettings;
        SliceMode sliceMode = SliceMode::transient;

        double tempo = 140.0;
        int stepsPerBar = 16;
        int bars = 2;
        int transposeSemitones = 0;
        float masterGain = 0.9f;
        PitchMode pitchMode = PitchMode::varispeed;
        double phraseRate = 1.0;
        bool monitorInput = false;
        float monitorInputGain = 1.0f;
        MidiTriggerMode midiTriggerMode = MidiTriggerMode::slices;

        float feelChance = 0.0f;
        float feelNudge = 0.0f;
        float feelRandomPitch = 0.0f;
        float feelTighten = 0.0f;

        BusASettings busA;
        BusBSettings busB;

        juce::String projectName = "Untitled Phrase";
        juce::String key = "F MINOR";
        juce::String sourcePath;

        int selectedStep = 0;

    private:
        void publishToPlayer();
        void resetSessionForSource();
        void clampPatternToSliceBank();
        void capturePatternUndo (bool coalesce = false);
        void updateKeyFromScale();
        void handleAsyncUpdate() override;

        double engineSampleRate = 48000.0;
        int blockSize = 512;

        std::vector<Pattern> patternUndo;
        std::vector<Pattern> patternRedo;
        Pattern lastPatternState;
        double lastUndoCaptureMs = -1000.0;

        AudioSource::Ptr currentSource;
        int currentSourceIndex = -1;
        int selectedSlice = -1;
        juce::String status { "Ready. Import a WAV, AIFF or FLAC file to begin." };

        VariantRenderCache variantCache;
        std::atomic<int> midiActivity { 0 };

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AppState)
    };
}
