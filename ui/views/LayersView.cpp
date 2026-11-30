#include "views/LayersView.h"

#include "PhrazLookAndFeel.h"

namespace phraz3
{
    class LayersView::LayerRow : public juce::Component
    {
    public:
        LayerRow (AppState& stateIn, int slotIn) : state (stateIn), slot (slotIn)
        {
            loadButton.setColour (juce::TextButton::buttonColourId, theme::panelRaised);
            loadButton.setColour (juce::TextButton::textColourOffId, theme::accent);
            loadButton.onClick = [this] { if (onLoad) onLoad (slot); };
            addAndMakeVisible (loadButton);

            removeButton.setColour (juce::TextButton::buttonColourId, theme::panelRaised);
            removeButton.setColour (juce::TextButton::textColourOffId, theme::danger);
            removeButton.onClick = [this]
            {
                state.layerStack.removeLayer (slot);
                state.setStatus ("Layer " + juce::String (slot + 1) + " cleared.");
                state.sendChangeMessage();
            };
            addAndMakeVisible (removeButton);

            auto setupToggle = [this] (juce::TextButton& button, juce::Colour colour)
            {
                button.setClickingTogglesState (true);
                button.setColour (juce::TextButton::buttonColourId, theme::panelRaised);
                button.setColour (juce::TextButton::buttonOnColourId, colour.withAlpha (0.28f));
                button.setColour (juce::TextButton::textColourOnId, colour);
                button.setColour (juce::TextButton::textColourOffId, theme::textDim);
                addAndMakeVisible (button);
            };

            setupToggle (autoButton, theme::accentCool);
            setupToggle (muteButton, theme::danger);
            setupToggle (soloButton, theme::accentWarm);

            autoButton.onClick = [this]
            {
                state.layerStack.getLayer (slot).autoMatch = autoButton.getToggleState();

                if (autoButton.getToggleState())
                    state.layerStack.autoMatch (slot, state.tempo, state.getProjectRootPitchClass());

                state.sendChangeMessage();
            };

            muteButton.onClick = [this]
            {
                state.layerStack.getLayer (slot).mute = muteButton.getToggleState();
                state.sendChangeMessage();
            };

            soloButton.onClick = [this]
            {
                state.layerStack.getLayer (slot).solo = soloButton.getToggleState();
                state.sendChangeMessage();
            };

            gainKnob.setDecimals (1);
            gainKnob.setSuffix (" dB");
            gainKnob.onChange = [this] (double value)
            {
                if (! updating)
                    state.layerStack.getLayer (slot).gainDb = (float) value;
            };
            addAndMakeVisible (gainKnob);

            semiKnob.setDecimals (0);
            semiKnob.setSuffix (" st");
            semiKnob.onChange = [this] (double value)
            {
                if (! updating)
                    state.layerStack.getLayer (slot).transpose = (int) std::lround (value);
            };
            addAndMakeVisible (semiKnob);

            stretchKnob.setDecimals (2);
            stretchKnob.setSuffix (" x");
            stretchKnob.onChange = [this] (double value)
            {
                if (! updating)
                    state.layerStack.getLayer (slot).stretch = value;
            };
            addAndMakeVisible (stretchKnob);
        }

        std::function<void (int)> onLoad;

        void refresh()
        {
            updating = true;

            const auto& layer = state.layerStack.getLayer (slot);
            const auto hasLayer = ! layer.isEmpty();

            loadButton.setButtonText (hasLayer ? "REPLACE" : "LOAD LOOP");
            removeButton.setEnabled (hasLayer);
            muteButton.setEnabled (hasLayer);
            soloButton.setEnabled (hasLayer);
            autoButton.setEnabled (hasLayer);
            gainKnob.setEnabled (hasLayer);
            semiKnob.setEnabled (hasLayer);
            stretchKnob.setEnabled (hasLayer);

            autoButton.setToggleState (hasLayer && layer.autoMatch, juce::dontSendNotification);
            muteButton.setToggleState (hasLayer && layer.mute, juce::dontSendNotification);
            soloButton.setToggleState (hasLayer && layer.solo, juce::dontSendNotification);

            gainKnob.setValue (layer.gainDb, juce::dontSendNotification);
            semiKnob.setValue (layer.transpose, juce::dontSendNotification);
            stretchKnob.setValue (layer.stretch, juce::dontSendNotification);

            updating = false;
            repaint();
        }

        void paint (juce::Graphics& g) override
        {
            const auto& layer = state.layerStack.getLayer (slot);
            const auto hasLayer = ! layer.isEmpty();
            const auto bounds = getLocalBounds().toFloat();

            g.setColour (hasLayer ? theme::panel : theme::panelDeep);
            g.fillRoundedRectangle (bounds, 6.0f);

            auto border = theme::line;

            if (layer.solo)
                border = theme::accentWarm;
            else if (hasLayer && ! layer.mute)
                border = theme::lineBright;

            g.setColour (border);
            g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);

            auto area = getLocalBounds().reduced (10);
            auto indexArea = area.removeFromLeft (46);

            g.setColour (hasLayer ? theme::accent : theme::textFaint);
            g.setFont (theme::displayFont (24.0f));
            g.drawText (juce::String (slot + 1).paddedLeft ('0', 2), indexArea,
                        juce::Justification::centredLeft);

            auto textArea = area;
            textArea.removeFromRight (300 + 96);
            textArea.removeFromBottom (30);

            if (! hasLayer)
            {
                g.setColour (theme::textFaint);
                g.setFont (theme::monoFont (10.0f));
                g.drawText ("EMPTY SLOT  -  LOAD A LOOP TO DETECT TEMPO AND KEY",
                            textArea, juce::Justification::centredLeft);
                return;
            }

            g.setColour (layer.mute ? theme::textDim : theme::text);
            g.setFont (theme::displayFont (13.0f));
            g.drawText (layer.source->getName(),
                        textArea.removeFromTop (22), juce::Justification::centredLeft);

            juce::StringArray details;

            details.add (layer.tempo.valid ? layer.tempo.toString() : juce::String ("NO TEMPO"));
            details.add (layer.key.valid ? layer.key.toString() : juce::String ("NO KEY"));
            details.add (juce::String (layer.source->getLengthSeconds(), 2) + " s");

            g.setColour (layer.tempo.valid ? theme::accentCool : theme::textDim);
            g.setFont (theme::monoFont (10.0f));
            g.drawText (details.joinIntoString ("   |   "),
                        textArea.removeFromTop (18), juce::Justification::centredLeft);

            g.setColour (theme::textFaint);
            g.setFont (theme::monoFont (9.0f));

            auto matchText = juce::String ("STRETCH ") + juce::String (layer.stretch, 2)
                               + "x   TRANSPOSE " + (layer.transpose >= 0 ? "+" : "")
                               + juce::String (layer.transpose) + " st";

            g.drawText (matchText, textArea.removeFromTop (16), juce::Justification::centredLeft);
        }

        void resized() override
        {
            auto area = getLocalBounds().reduced (10);
            area.removeFromLeft (46);

            auto knobArea = area.removeFromRight (300);
            auto actionArea = area.removeFromRight (96);

            auto buttons = area.removeFromBottom (26);
            loadButton.setBounds (buttons.removeFromLeft (110));
            buttons.removeFromLeft (6);
            removeButton.setBounds (buttons.removeFromLeft (30));

            const auto knobWidth = knobArea.getWidth() / 3;
            gainKnob.setBounds (knobArea.removeFromLeft (knobWidth).withSizeKeepingCentre (knobWidth, 96));
            semiKnob.setBounds (knobArea.removeFromLeft (knobWidth).withSizeKeepingCentre (knobWidth, 96));
            stretchKnob.setBounds (knobArea.withSizeKeepingCentre (knobWidth, 96));

            actionArea.removeFromTop (juce::jmax (0, (actionArea.getHeight() - (3 * 24 + 8)) / 2));
            autoButton.setBounds (actionArea.removeFromTop (24));
            actionArea.removeFromTop (4);
            muteButton.setBounds (actionArea.removeFromTop (24));
            actionArea.removeFromTop (4);
            soloButton.setBounds (actionArea.removeFromTop (24));
        }

    private:
        AppState& state;
        const int slot;
        bool updating = false;

        juce::TextButton loadButton   { "LOAD LOOP" };
        juce::TextButton removeButton { "X" };
        juce::TextButton autoButton   { "AUTO" };
        juce::TextButton muteButton   { "MUTE" };
        juce::TextButton soloButton   { "SOLO" };

        Knob gainKnob    { "GAIN", -24.0, 6.0, 0.0, 0.5 };
        Knob semiKnob    { "SEMITONES", -12.0, 12.0, 0.0, 1.0 };
        Knob stretchKnob { "STRETCH", 0.5, 2.0, 1.0, 0.01 };

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LayerRow)
    };

    LayersView::LayersView (AppState& stateIn)
        : state (stateIn)
    {
        for (int i = 0; i < LayerStack::maxLayers; ++i)
        {
            rows[(size_t) i] = std::make_unique<LayerRow> (state, i);
            rows[(size_t) i]->onLoad = [this] (int slot) { loadLayer (slot); };
            addAndMakeVisible (*rows[(size_t) i]);
        }

        analyseButton.setColour (juce::TextButton::buttonColourId, theme::panelRaised);
        analyseButton.setColour (juce::TextButton::textColourOffId, theme::text);
        analyseButton.onClick = [this] { analyseAll(); };
        addAndMakeVisible (analyseButton);

        autoMatchButton.setColour (juce::TextButton::buttonColourId, theme::accentCool.withAlpha (0.18f));
        autoMatchButton.setColour (juce::TextButton::textColourOffId, theme::accentCool);
        autoMatchButton.onClick = [this] { autoMatch(); };
        addAndMakeVisible (autoMatchButton);

        mixButton.setColour (juce::TextButton::buttonColourId, theme::accent);
        mixButton.setColour (juce::TextButton::textColourOffId, theme::bg);
        mixButton.onClick = [this] { mixToSource(); };
        addAndMakeVisible (mixButton);

        clearButton.setColour (juce::TextButton::buttonColourId, theme::panelRaised);
        clearButton.setColour (juce::TextButton::textColourOffId, theme::textDim);
        clearButton.onClick = [this] { clearAll(); };
        addAndMakeVisible (clearButton);
    }

    LayersView::~LayersView() = default;

    void LayersView::refresh()
    {
        for (auto& row : rows)
            row->refresh();

        const auto active = state.layerStack.getNumActive();
        mixButton.setEnabled (active > 0);
        autoMatchButton.setEnabled (state.layerStack.getNumLayers() > 0);
        analyseButton.setEnabled (state.layerStack.getNumLayers() > 0);
        clearButton.setEnabled (state.layerStack.getNumLayers() > 0);
    }

    void LayersView::paint (juce::Graphics& g)
    {
        g.fillAll (theme::bg);

        auto area = getLocalBounds().reduced (12);
        auto caption = area.removeFromTop (22);

        g.setColour (theme::textDim);
        g.setFont (theme::monoFont (10.0f));
        g.drawText ("LOOP LAYERS", caption, juce::Justification::centredLeft);

        g.setColour (theme::textFaint);
        g.drawText (juce::String (state.tempo, 1) + " BPM   /   " + state.key + "   /   "
                     + juce::String (state.layerStack.getNumActive()) + " OF "
                     + juce::String (LayerStack::maxLayers) + " ACTIVE",
                     caption, juce::Justification::centredRight);
    }

    void LayersView::resized()
    {
        auto area = getLocalBounds().reduced (12);
        area.removeFromTop (22);

        auto toolbar = area.removeFromTop (30);

        analyseButton.setBounds (toolbar.removeFromLeft (140));
        toolbar.removeFromLeft (8);
        autoMatchButton.setBounds (toolbar.removeFromLeft (120));
        toolbar.removeFromLeft (8);
        mixButton.setBounds (toolbar.removeFromLeft (150));
        toolbar.removeFromLeft (8);
        clearButton.setBounds (toolbar.removeFromLeft (80));

        area.removeFromTop (8);

        const auto gap = 8;
        const auto rowHeight = (area.getHeight() - gap * 3) / LayerStack::maxLayers;

        for (auto& row : rows)
        {
            row->setBounds (area.removeFromTop (rowHeight));
            area.removeFromTop (gap);
        }
    }

    void LayersView::loadLayer (int slot)
    {
        fileChooser = std::make_unique<juce::FileChooser> (
            "Load loop into layer " + juce::String (slot + 1),
            juce::File::getSpecialLocation (juce::File::userMusicDirectory),
            "*.wav;*.aif;*.aiff;*.flac");

        fileChooser->launchAsync (juce::FileBrowserComponent::openMode
                                   | juce::FileBrowserComponent::canSelectFiles,
                                  [this, slot] (const juce::FileChooser& chooser)
                                  {
                                      const auto file = chooser.getResult();

                                      if (! file.existsAsFile())
                                          return;

                                      juce::String error;

                                      if (! state.addLayerFile (file, error, slot))
                                      {
                                          state.setStatus (error);
                                          state.sendChangeMessage();
                                      }
                                  });
    }

    void LayersView::analyseAll()
    {
        state.layerStack.analyseAll();
        state.setStatus ("Analysed " + juce::String (state.layerStack.getNumLayers()) + " loops.");
        state.sendChangeMessage();
    }

    void LayersView::autoMatch()
    {
        state.autoMatchLayers();
    }

    void LayersView::mixToSource()
    {
        juce::String error;

        if (! state.mixLayersToSource (error))
        {
            state.setStatus (error);
            state.sendChangeMessage();
        }
    }

    void LayersView::clearAll()
    {
        state.layerStack.clear();
        state.setStatus ("Layer stack cleared.");
        state.sendChangeMessage();
    }
}
