#pragma once

#include "AppState.h"
#include "Theme.h"

#include <array>
#include <memory>

namespace phraz3
{
    /**
        Four-loop layering page: load several loops, detect their tempo and key,
        auto-match them to the project, then render one mixed source to slice.
    */
    class LayersView : public juce::Component
    {
    public:
        explicit LayersView (AppState& state);
        ~LayersView() override;

        void refresh();
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        class LayerRow;

        void loadLayer (int slot);
        void analyseAll();
        void autoMatch();
        void mixToSource();
        void clearAll();

        AppState& state;

        std::array<std::unique_ptr<LayerRow>, LayerStack::maxLayers> rows;

        juce::TextButton analyseButton  { "ANALYSE LOOPS" };
        juce::TextButton autoMatchButton { "AUTO MATCH" };
        juce::TextButton mixButton      { "MIX TO SOURCE" };
        juce::TextButton clearButton    { "CLEAR" };

        std::unique_ptr<juce::FileChooser> fileChooser;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LayersView)
    };
}
