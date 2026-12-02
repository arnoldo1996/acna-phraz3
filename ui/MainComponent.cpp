#include "MainComponent.h"

#include "AcnaBrand.h"
#include "Meters.h"

namespace phraz3
{
    MainComponent::MainComponent (AppState& stateIn)
        : state (stateIn),
          sourceView (stateIn),
          sliceView (stateIn),
          performView (stateIn),
          layersView (stateIn),
          designView (stateIn),
          fxView (stateIn),
          exportView (stateIn),
          scope (stateIn.player)
    {
        setOpaque (true);

        addAndMakeVisible (scope);
        addAndMakeVisible (meter);

        auto setupTab = [this] (juce::TextButton& button, Tab tab)
        {
            button.setClickingTogglesState (true);
            button.setRadioGroupId (0x7101);
            button.setColour (juce::TextButton::buttonOnColourId, theme::accent);
            button.setColour (juce::TextButton::textColourOnId, theme::bg);
            button.onClick = [this, tab] { setTab (tab); };
            addAndMakeVisible (button);
        };

        setupTab (tabPerform, Tab::perform);
        setupTab (tabSource, Tab::source);
        setupTab (tabLayers, Tab::layers);
        setupTab (tabSlice, Tab::slice);
        setupTab (tabDesign, Tab::design);
        setupTab (tabFx, Tab::fx);
        setupTab (tabExport, Tab::exportTab);

        playButton.setClickingTogglesState (false);
        playButton.setColour (juce::TextButton::buttonColourId, theme::accent.withAlpha (0.18f));
        playButton.setColour (juce::TextButton::textColourOffId, theme::accent);
        playButton.onClick = [this]
        {
            state.togglePlay();

            if (state.getSourceIndex() < 0)
                state.setStatus ("Load a source first.");
        };
        addAndMakeVisible (playButton);

        stopButton.setColour (juce::TextButton::buttonColourId, theme::panelRaised);
        stopButton.onClick = [this] { state.stop(); };
        addAndMakeVisible (stopButton);

        tempoSlider.setSliderStyle (juce::Slider::IncDecButtons);
        tempoSlider.setRange (60.0, 200.0, 1.0);
        tempoSlider.setValue (state.tempo, juce::dontSendNotification);
        tempoSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 54, 22);
        tempoSlider.setColour (juce::Slider::textBoxTextColourId, theme::text);
        tempoSlider.setColour (juce::Slider::textBoxBackgroundColourId, theme::panelDeep);
        tempoSlider.setColour (juce::Slider::textBoxOutlineColourId, theme::line);
        tempoSlider.onValueChange = [this] { state.setTempo (tempoSlider.getValue()); };
        addAndMakeVisible (tempoSlider);

        tempoCaption.setText ("BPM", juce::dontSendNotification);
        tempoCaption.setColour (juce::Label::textColourId, theme::textDim);
        tempoCaption.setFont (theme::monoFont (9.0f));
        addAndMakeVisible (tempoCaption);

        positionLabel.setColour (juce::Label::textColourId, theme::textDim);
        positionLabel.setFont (theme::monoFont (10.0f));
        positionLabel.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (positionLabel);

        statusLabel.setColour (juce::Label::textColourId, theme::textDim);
        statusLabel.setFont (theme::monoFont (10.0f));
        addAndMakeVisible (statusLabel);

        addChildComponent (performView);
        addChildComponent (sourceView);
        addChildComponent (layersView);
        addChildComponent (sliceView);
        addChildComponent (designView);
        addChildComponent (fxView);
        addChildComponent (exportView);

        state.addChangeListener (this);

        performView.onOpenLayers = [this] { setTab (Tab::layers); };

        setTab (Tab::perform);

        startTimerHz (30);
    }

    MainComponent::~MainComponent()
    {
        stopTimer();
        state.removeChangeListener (this);
    }

    bool MainComponent::keyPressed (const juce::KeyPress& key)
    {
        if (acna::brandtheme::handleThemeKey (key))
        {
            repaint();
            return true;
        }
        return false;
    }

    void MainComponent::paint (juce::Graphics& g)
    {
        g.fillAll (theme::bg);

        auto header = getLocalBounds().removeFromTop (66);

        g.setColour (theme::panel);
        g.fillRect (header);

        g.setColour (theme::line);
        g.drawHorizontalLine (header.getBottom() - 1, 0.0f, (float) getWidth());

        // Logo.
        acna::brand::drawMark (g, juce::Rectangle<float> (14.0f, 16.0f, 14.0f, 14.0f),
                               theme::text, theme::accent);

        g.setColour (theme::accent);
        g.setFont (theme::displayFont (20.0f));
        g.drawText ("PHRAZ3", 28, 31, 90, 22, juce::Justification::centredLeft);

        g.setColour (theme::textFaint);
        g.setFont (theme::monoFont (8.5f));
        g.drawText ("PHRASE ENGINE", 122, 34, 100, 14, juce::Justification::centredLeft);

        auto footer = getLocalBounds().removeFromBottom (26);

        g.setColour (theme::panelDeep);
        g.fillRect (footer);

        g.setColour (theme::line);
        g.drawHorizontalLine (footer.getY(), 0.0f, (float) getWidth());

        g.setColour (theme::textFaint);
        g.setFont (theme::monoFont (9.0f));
        g.drawText ("V0.3  SUPERSLICE PASS", footer.reduced (12, 0),
                    juce::Justification::centredRight);
    }

    void MainComponent::resized()
    {
        auto bounds = getLocalBounds();

        auto header = bounds.removeFromTop (66);
        auto footer = bounds.removeFromBottom (26);

        positionLabel.setBounds (footer.removeFromLeft (250).reduced (12, 5));
        statusLabel.setBounds (footer.reduced (12, 4).withTrimmedRight (170));

        header.removeFromLeft (226);
        header.removeFromRight (12);

        const auto transportWidth = juce::jlimit (230, 300, getWidth() / 4);
        auto transport = header.removeFromRight (transportWidth);

        playButton.setBounds (transport.removeFromLeft (76).reduced (0, 16));
        transport.removeFromLeft (6);
        stopButton.setBounds (transport.removeFromLeft (56).reduced (0, 16));
        transport.removeFromLeft (12);

        auto tempoArea = transport.removeFromLeft (juce::jmin (128, transport.getWidth()));
        tempoCaption.setBounds (tempoArea.removeFromLeft (28).withTrimmedTop (22));
        tempoSlider.setBounds (tempoArea.withSizeKeepingCentre (tempoArea.getWidth(), 26));

        auto tabs = header;
        const auto tabWidth = juce::jmin (78, tabs.getWidth() / 7);

        for (auto* button : { &tabPerform, &tabSource, &tabLayers, &tabSlice, &tabDesign, &tabFx, &tabExport })
            button->setBounds (tabs.removeFromLeft (tabWidth).reduced (2, 18));

        const auto showMeters = tabs.getWidth() > 240;
        scope.setVisible (showMeters);
        meter.setVisible (showMeters);

        if (showMeters)
        {
            auto scopeArea = tabs.removeFromLeft (juce::jmin (210, tabs.getWidth() - 90));
            scope.setBounds (scopeArea.reduced (0, 14));

            auto meterArea = tabs.removeFromLeft (80);
            meter.setBounds (meterArea.withSizeKeepingCentre (80, 10));
        }

        bounds.reduce (12, 10);

        for (auto* view : { (juce::Component*) &performView, (juce::Component*) &sourceView,
                            (juce::Component*) &layersView, (juce::Component*) &sliceView,
                            (juce::Component*) &designView,
                            (juce::Component*) &fxView, (juce::Component*) &exportView })
            view->setBounds (bounds);
    }

    void MainComponent::setTab (Tab tab)
    {
        currentTab = tab;

        tabPerform.setToggleState (tab == Tab::perform, juce::dontSendNotification);
        tabSource.setToggleState (tab == Tab::source, juce::dontSendNotification);
        tabLayers.setToggleState (tab == Tab::layers, juce::dontSendNotification);
        tabSlice.setToggleState (tab == Tab::slice, juce::dontSendNotification);
        tabDesign.setToggleState (tab == Tab::design, juce::dontSendNotification);
        tabFx.setToggleState (tab == Tab::fx, juce::dontSendNotification);
        tabExport.setToggleState (tab == Tab::exportTab, juce::dontSendNotification);

        performView.setVisible (tab == Tab::perform);
        sourceView.setVisible (tab == Tab::source);
        layersView.setVisible (tab == Tab::layers);
        sliceView.setVisible (tab == Tab::slice);
        designView.setVisible (tab == Tab::design);
        fxView.setVisible (tab == Tab::fx);
        exportView.setVisible (tab == Tab::exportTab);

        refreshAll();
    }

    void MainComponent::refreshAll()
    {
        if (refreshing)
            return;

        const juce::ScopedValueSetter<bool> guard (refreshing, true);

        performView.refresh();
        sourceView.refresh();
        layersView.refresh();
        sliceView.refresh();
        designView.refresh();
        fxView.refresh();
        exportView.refresh();

        updateTransportDisplay();
    }

    void MainComponent::updateTransportDisplay()
    {
        const auto playing = state.isPlaying();

        playButton.setButtonText (playing ? "PLAYING" : "PLAY");
        playButton.setToggleState (playing, juce::dontSendNotification);

        const auto stepsPerBar = juce::jmax (1, state.pattern.stepsPerBar);
        const auto step = state.player.getCurrentStep();
        const auto bar = step / stepsPerBar + 1;
        const auto bars = juce::jmax (1, state.pattern.getNumBars());

        positionLabel.setText ("BAR " + juce::String (bar) + "/" + juce::String (bars)
                                + "   STEP " + juce::String (step + 1),
                               juce::dontSendNotification);

        statusLabel.setText (state.getStatus(), juce::dontSendNotification);
        tempoSlider.setValue (state.tempo, juce::dontSendNotification);

        performView.setPlayheadStep (playing ? step : -1);
    }

    void MainComponent::changeListenerCallback (juce::ChangeBroadcaster*)
    {
        refreshAll();
    }

    void MainComponent::timerCallback()
    {
        updateTransportDisplay();

        if (scope.isVisible())
            scope.refresh();

        if (meter.isVisible())
            meter.setLevel (state.player.getOutputLevel());

        if (currentTab == Tab::perform && state.isPlaying())
            performView.setPlayheadStep (state.player.getCurrentStep());
    }

    void MainComponent::showTab (const juce::String& name)
    {
        const auto text = name.trim().toLowerCase();

        if (text == "perform")      setTab (Tab::perform);
        else if (text == "source")  setTab (Tab::source);
        else if (text == "layers")  setTab (Tab::layers);
        else if (text == "slice")   setTab (Tab::slice);
        else if (text == "design")  setTab (Tab::design);
        else if (text == "fx")      setTab (Tab::fx);
        else if (text == "export")  setTab (Tab::exportTab);
        else                        setTab (Tab::perform);
    }

    void MainComponent::showPageByName (const juce::String& name)
    {
        setTab (Tab::perform);
        performView.showPageByName (name);
    }
}

