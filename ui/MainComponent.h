#pragma once

#include "AppState.h"
#include "Meters.h"
#include "views/DesignView.h"
#include "views/ExportView.h"
#include "views/FxView.h"
#include "views/LayersView.h"
#include "views/PerformView.h"
#include "views/SliceView.h"
#include "views/SourceView.h"

namespace phraz3
{
    /**
        The single instrument UI used by both the standalone application and the
        VST3 editor.
    */
    class MainComponent : public juce::Component,
                          private juce::Timer,
                          private juce::ChangeListener
    {
    public:
        explicit MainComponent (AppState& state);
        ~MainComponent() override;

        void showTab (const juce::String& name);
        void showPageByName (const juce::String& name);

        void paint (juce::Graphics&) override;
        void resized() override;
        bool keyPressed (const juce::KeyPress&) override;

    private:
        enum class Tab { perform = 0, source, layers, slice, design, fx, exportTab };

        void setTab (Tab tab);
        void refreshAll();
        void updateTransportDisplay();
        void changeListenerCallback (juce::ChangeBroadcaster*) override;
        void timerCallback() override;

        AppState& state;
        Tab currentTab = Tab::source;

        juce::TextButton tabPerform { "PERFORM" };
        juce::TextButton tabSource { "SOURCE" };
        juce::TextButton tabLayers { "LAYERS" };
        juce::TextButton tabSlice  { "SLICE" };
        juce::TextButton tabDesign { "DESIGN" };
        juce::TextButton tabFx     { "FX" };
        juce::TextButton tabExport { "EXPORT" };

        juce::TextButton playButton { "PLAY" };
        juce::TextButton stopButton { "STOP" };
        juce::Slider tempoSlider;
        juce::Label tempoCaption;
        juce::Label positionLabel;

        ScopeDisplay scope;
        LevelMeter meter;

        juce::Label statusLabel;

        SourceView sourceView;
        SliceView sliceView;
        PerformView performView;
        LayersView layersView;
        DesignView designView;
        FxView fxView;
        ExportView exportView;

        bool refreshing = false;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
    };
}
