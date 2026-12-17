#include "PluginEditor.h"

namespace
{
    constexpr auto lightModeKey = "lightMode", editorWidthKey = "editorWidth";
    constexpr int userPresetIdOffset = 1000;

    const VoxWaveTheme& darkTheme()  { static const auto t = VoxWaveTheme::dark();  return t; }
    const VoxWaveTheme& lightTheme() { static const auto t = VoxWaveTheme::light(); return t; }

    juce::PropertiesFile::Options settingsOptions()
    {
        juce::PropertiesFile::Options options;
        options.applicationName = "VoxWave Glue";
        options.filenameSuffix = "settings";
        options.folderName = "VoxWave";
        options.osxLibrarySubFolder = "Application Support";
        options.millisecondsBeforeSaving = 500;
        return options;
    }
}

UserSettings::UserSettings() : file (settingsOptions()) {}

//==============================================================================
SavePresetSheet::SavePresetSheet()
{
    nameField.setFont (VoxWaveLookAndFeel::font (13.0f));
    nameField.setJustification (juce::Justification::centredLeft);
    nameField.setIndents (10, 0);
    nameField.setInputRestrictions (60);
    nameField.setTitle ("Preset name");
    nameField.onTextChange = [this] { updateState(); };
    nameField.onReturnKey  = [this] { confirm(); };
    nameField.onEscapeKey  = [this] { close(); };
    cancelButton.onClick   = [this] { close(); };
    saveButton.onClick     = [this] { confirm(); };

    for (auto* c : std::initializer_list<juce::Component*> { &nameField, &cancelButton, &saveButton })
        addAndMakeVisible (c);
}

void SavePresetSheet::open (const juce::String& suggestedName)
{
    nameField.applyFontToAllText (nameField.getFont());
    nameField.applyColourToAllText (findColour (juce::TextEditor::textColourId));
    nameField.setText (suggestedName, juce::dontSendNotification);
    updateState();
    setVisible (true);
    toFront (false);
    nameField.grabKeyboardFocus();
    nameField.selectAll();
}

void SavePresetSheet::updateState()
{
    const auto file = PresetManager::getFileForName (nameField.getText());
    const auto isFactory = PresetManager::getFactoryNames().contains (file.getFileNameWithoutExtension(), true);
    const auto exists = file.existsAsFile();

    hint = isFactory ? "This name belongs to a factory preset" : exists ? "Replaces the existing preset" : "";
    saveButton.setButtonText (exists && ! isFactory ? "REPLACE" : "SAVE");
    saveButton.setEnabled (file != juce::File() && ! isFactory);
    saveButton.setAlpha (saveButton.isEnabled() ? 1.0f : 0.4f);
    repaint();
}

void SavePresetSheet::confirm()
{
    if (! saveButton.isEnabled())
        return;

    const auto file = PresetManager::getFileForName (nameField.getText());
    close();
    onSave (file);
}

void SavePresetSheet::close()
{
    setVisible (false);
}

void SavePresetSheet::mouseDown (const juce::MouseEvent& e)
{
    if (! getSheetBounds().contains (e.getPosition()))
        close();
}

void SavePresetSheet::paint (juce::Graphics& g)
{
    const auto& t = VoxWaveLookAndFeel::theme (*this);
    const auto sheet = getSheetBounds().toFloat();

    g.fillAll (juce::Colours::black.withAlpha (0.45f));
    g.setColour (t.popupBackground);
    g.fillRoundedRectangle (sheet, VoxWaveLookAndFeel::panelRadius);
    g.setColour (t.panelBorder);
    g.drawRoundedRectangle (sheet.reduced (0.5f), VoxWaveLookAndFeel::panelRadius, 1.0f);

    auto text = getSheetBounds().reduced (20, 14);
    g.setColour (t.textSecondary);
    g.setFont (VoxWaveLookAndFeel::font (10.0f, true, 2.0f));
    g.drawText ("SAVE PRESET", text.removeFromTop (16), juce::Justification::centred);

    g.setFont (VoxWaveLookAndFeel::font (10.0f));
    g.drawText (hint, text.withTop (nameField.getBottom() + 2).withHeight (16), juce::Justification::centredLeft);
}

void SavePresetSheet::resized()
{
    auto area = getSheetBounds().reduced (20, 14);
    area.removeFromTop (24);
    nameField.setBounds (area.removeFromTop (32));

    auto buttons = area.removeFromBottom (32);
    cancelButton.setBounds (buttons.removeFromLeft (buttons.getWidth() / 2 - 4));
    saveButton.setBounds (buttons.withTrimmedLeft (8));
}

//==============================================================================
GlueView::GlueView (VoxWaveGlueProcessor& p)
    : processor (p),
      threshold    ("Threshold", p.apvts, ParamID::threshold),
      sidechainHpf ("SC HPF",    p.apvts, ParamID::scHpf),
      attack       ("Attack",    p.apvts, ParamID::attack),
      release      ("Release",   p.apvts, ParamID::release, (double) GlueCompressor::autoRelease),
      makeUp       ("Make-Up",   p.apvts, ParamID::makeUp),
      mix          ("Mix",       p.apvts, ParamID::mix),
      ratio (p.apvts, ParamID::ratio),
      mode  (p.apvts, ParamID::midSide),
      softClipAttachment (p.apvts, ParamID::softClip, softClip),
      grMeter ([&p] { return p.readGainReductionDb(); }),
      levelMeter ([&p] (int channel) { return p.readOutputPeak (channel); },
                  [&p] { return p.getMainBusNumOutputChannels(); })
{
    setOpaque (true);

    softClip.setClickingTogglesState (true);

    presetBox.setJustificationType (juce::Justification::centred);
    presetBox.setTitle ("Preset");
    presetBox.onChange = [this] { presetSelected(); };

    previousButton.setConnectedEdges (juce::Button::ConnectedOnRight);
    nextButton.setConnectedEdges (juce::Button::ConnectedOnLeft);
    previousButton.setTitle ("Previous preset");
    nextButton.setTitle ("Next preset");
    previousButton.onClick = [this] { stepPreset (-1); };
    nextButton.onClick     = [this] { stepPreset (+1); };
    loadButton.onClick     = [this] { loadPresetFromFile(); };
    themeButton.onClick    = [this] { toggleTheme(); };

    saveButton.onClick = [this]
    {
        const auto isFactory = PresetManager::getFactoryNames().contains (shownPresetName);
        saveSheet.open (isFactory ? juce::String ("My Preset") : shownPresetName);
    };

    saveSheet.onSave = [this] (const juce::File& file)
    {
        if (! processor.presets.save (file))
            showError ("The preset could not be saved to\n" + file.getFullPathName());

        refreshPresetList();
    };

    for (auto* c : std::initializer_list<juce::Component*> { &threshold, &sidechainHpf, &attack, &release, &makeUp, &mix,
                                                            &ratio, &mode, &softClip, &grMeter, &levelMeter,
                                                            &presetBox, &previousButton, &nextButton, &saveButton, &loadButton, &themeButton })
        addAndMakeVisible (c);

    addChildComponent (saveSheet);

    // After adding the children, so that all of them are notified
    setLookAndFeel (&lookAndFeel);
    themeBlend.jumpTo (isLightMode() ? 1.0f : 0.0f);
    applyTheme();

    refreshPresetList();
    addMouseListener (this, true); // panel hover, also while the mouse is over a control

    setSize (designWidth, designHeight);
    startTimerHz (60);
}

GlueView::~GlueView()
{
    removeMouseListener (this);
    setLookAndFeel (nullptr);
}

//==============================================================================
void GlueView::resized()
{
    auto area = getLocalBounds();
    headerArea = area.removeFromTop (72);
    const auto footerArea = area.removeFromBottom (60);

    {
        auto h = headerArea.reduced (16, 20);
        themeButton.setBounds (h.removeFromRight (h.getHeight()));
        h.removeFromRight (6);
        loadButton.setBounds (h.removeFromRight (48));
        h.removeFromRight (4);
        saveButton.setBounds (h.removeFromRight (48));
        h.removeFromRight (8);
        nextButton.setBounds (h.removeFromRight (24));
        presetBox.setBounds (h.removeFromRight (108));
        previousButton.setBounds (h.removeFromRight (24));
    }

    {
        panels[panelFooter] = footerArea.toFloat().reduced (12.0f, 6.0f);
        auto f = footerArea.reduced (24, 14);
        softClip.setBounds (f.removeFromLeft (100));
        f.removeFromLeft (10);
        mode.setBounds (f.removeFromLeft (136));
        f.removeFromLeft (18);
        grMeter.setBounds (f.removeFromLeft (206));
        f.removeFromLeft (18);
        levelMeter.setBounds (f);
    }

    // Same panel geometry as the 808: 200 px outer panels, 12 px gaps
    const auto body = area.toFloat().reduced (16.0f, 8.0f);
    panels[panelLeft]   = body.withWidth (200.0f);
    panels[panelRight]  = body.withLeft (body.getRight() - 200.0f);
    panels[panelCentre] = body.withLeft (panels[panelLeft].getRight() + 12.0f).withRight (panels[panelRight].getX() - 12.0f);

    constexpr int largeKnob = 190, mediumKnob = 160, pairKnob = 144, smallKnob = 128; // 808: HARMONICS 190, MIX 128
    const auto top = juce::roundToInt (body.getY()) + 10;
    const auto lowerRow = top + 188;
    const auto leftX   = juce::roundToInt (panels[panelLeft].getCentreX());
    const auto centreX = juce::roundToInt (panels[panelCentre].getCentreX());
    const auto rightX  = juce::roundToInt (panels[panelRight].getCentreX());

    threshold.place ({ leftX, top }, largeKnob);
    sidechainHpf.place ({ leftX, lowerRow }, smallKnob);

    ratioLabelArea = { centreX - 100, top - 4, 202, 22 };
    ratio.setBounds (centreX - 138, top + 20, 276, 34);
    attack.place  ({ centreX - 73, top + 116 }, pairKnob);
    release.place ({ centreX + 73, top + 116 }, pairKnob);

    makeUp.place ({ rightX, top }, mediumKnob);
    mix.place ({ rightX, lowerRow }, smallKnob);

    saveSheet.setBounds (getLocalBounds());
    staticLayer = {};
}

void GlueView::renderStaticLayer (float scale)
{
    using namespace juce;
    const auto& t = lookAndFeel.getTheme();

    staticLayer = Image (Image::RGB, jmax (1, roundToInt ((float) getWidth() * scale)),
                         jmax (1, roundToInt ((float) getHeight() * scale)), false);
    staticLayerScale = scale;
    staticLayerBlend = themeBlend.getValue();

    Graphics g (staticLayer);
    g.addTransform (AffineTransform::scale (scale));
    const auto bounds = getLocalBounds().toFloat();

    g.setGradientFill (ColourGradient (t.backgroundTop, 0.0f, 0.0f, t.backgroundBottom, bounds.getWidth(), bounds.getHeight(), false));
    g.fillAll();

    {
        const auto frame = bounds.reduced (1.0f);
        g.setColour (t.panelBorder);
        g.drawRoundedRectangle (frame.reduced (0.5f), 16.0f, 1.0f);

        ColourGradient edge (t.glassHighlight.withAlpha (0.0f), frame.getX() + 16.0f, 0.0f,
                             t.glassHighlight.withAlpha (0.0f), frame.getRight() - 16.0f, 0.0f, false);
        edge.addColour (0.5, t.glassHighlight.withMultipliedAlpha (0.6f));
        g.setGradientFill (edge);
        g.fillRect (Rectangle<float> (frame.getX() + 16.0f, frame.getY() + 1.0f, frame.getWidth() - 32.0f, 1.0f));
    }

    for (const auto& panel : panels)
        VoxWaveLookAndFeel::drawPanelShadow (g, t, panel, VoxWaveLookAndFeel::panelRadius);

    for (const auto& panel : panels)
        VoxWaveLookAndFeel::drawGlassPanel (g, t, panel);

    for (const auto* knob : { &threshold, &sidechainHpf, &attack, &release, &makeUp, &mix })
    {
        Path body;
        body.addEllipse (knob->getGeometryInParent().body());
        VoxWaveLookAndFeel::drawShadowOutside (g, body, DropShadow (t.shadow.withMultipliedAlpha (1.2f),
                                                                    roundToInt (t.shadowRadius * 1.4f), { 0, 3 }));
    }
}

void GlueView::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = lookAndFeel.getTheme();

    const auto scale = jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());

    if (staticLayer.isNull() || ! exactlyEqual (scale, staticLayerScale) || ! exactlyEqual (themeBlend.getValue(), staticLayerBlend))
        renderStaticLayer (scale);

    g.drawImageTransformed (staticLayer, AffineTransform::scale (1.0f / scale));

    for (size_t i = 0; i < panels.size(); ++i)
    {
        const auto h = panelHover[i].eased();

        if (h <= 0.0f)
            continue;

        const auto r = panels[i];
        const auto radius = VoxWaveLookAndFeel::panelRadius;
        const auto highlight = t.glassHighlightStrong.withMultipliedAlpha (h);

        g.setGradientFill (ColourGradient (highlight.withMultipliedAlpha (0.35f), r.getX(), r.getY(),
                                           highlight.withAlpha (0.0f), r.getX(), r.getY() + r.getHeight() * 0.35f, false));
        g.fillRoundedRectangle (r, radius);
        g.setColour (highlight.withMultipliedAlpha (0.35f));
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
    }

    paintLogo (g);

    g.setColour (t.textSecondary);
    g.setFont (VoxWaveLookAndFeel::font (10.0f, true, 2.0f));
    g.drawText ("RATIO", ratioLabelArea, Justification::centred);
}

void GlueView::paintLogo (juce::Graphics& g) const
{
    using namespace juce;
    const auto& t = lookAndFeel.getTheme();
    const auto cx = (float) headerArea.getCentreX();

    // Identical metrics to the 808 logo
    g.setFont (VoxWaveLookAndFeel::font (14.0f, true, 4.0f));
    g.setColour (t.accent);
    g.drawText ("VOXWAVE", Rectangle<float> (cx - 100.0f, 10.0f, 204.0f, 20.0f), Justification::centred);

    g.setFont (VoxWaveLookAndFeel::font (26.0f, true));
    g.setColour (t.textPrimary);
    g.drawText ("GLUE", Rectangle<float> (cx - 100.0f, 27.0f, 200.0f, 32.0f), Justification::centred);

    g.setColour (t.accent);
    g.fillRoundedRectangle (Rectangle<float> (cx - 30.0f, 61.0f, 60.0f, 2.0f), 1.0f);
}

//==============================================================================
void GlueView::setHoveredPanel (int index)
{
    if (std::exchange (hoveredPanel, index) != index)
        for (int i = 0; i < numPanels; ++i)
            panelHover[(size_t) i].setTarget (i == index ? 1.0f : 0.0f);
}

void GlueView::mouseMove (const juce::MouseEvent& e)
{
    const auto position = e.getEventRelativeTo (this).position;
    int index = -1;

    if (! saveSheet.isVisible())
        for (int i = 0; i < numPanels; ++i)
            if (panels[(size_t) i].contains (position))
                index = i;

    setHoveredPanel (index);
}

void GlueView::mouseEnter (const juce::MouseEvent& e) { mouseMove (e); }

void GlueView::mouseExit (const juce::MouseEvent& e)
{
    // Moving onto a child control also ends up here; only leaving the window clears the hover.
    if (getLocalBounds().reduced (1).contains (e.getEventRelativeTo (this).getPosition()))
        mouseMove (e);
    else
        setHoveredPanel (-1);
}

//==============================================================================
bool GlueView::isLightMode() const
{
    return settings->file.getBoolValue (lightModeKey, false);
}

void GlueView::toggleTheme()
{
    settings->file.setValue (lightModeKey, ! isLightMode());
}

void GlueView::applyTheme()
{
    const auto blend = themeBlend.eased();
    lookAndFeel.setTheme (VoxWaveTheme::lerp (darkTheme(), lightTheme(), blend));
    themeButton.setBlend (blend);
    themeButton.setTooltip (isLightMode() ? "Dark Mode" : "Light Mode");
    presetBox.sendLookAndFeelChange(); // the ComboBox caches its text colour
    repaint();
}

void GlueView::timerCallback()
{
    // Polling the shared setting keeps every open instance in step.
    themeBlend.setTarget (isLightMode() ? 1.0f : 0.0f);

    if (themeBlend.tick())
        applyTheme();

    for (size_t i = 0; i < panels.size(); ++i)
        if (panelHover[i].tick())
            repaint (panels[i].expanded (2.0f).getSmallestIntegerContainer());

    // The host may restore a session while the editor is open.
    if (++presetSyncCounter >= 6)
    {
        presetSyncCounter = 0;

        if (processor.presets.getCurrentName() != shownPresetName)
            refreshPresetList();
    }
}

//==============================================================================
void GlueView::refreshPresetList()
{
    const auto factory = PresetManager::getFactoryNames();
    userPresets = PresetManager::getUserPresets();
    shownPresetName = processor.presets.getCurrentName();

    auto selectedId = factory.indexOf (shownPresetName) + 1; // 0 if it is not a factory preset

    presetBox.clear (juce::dontSendNotification);
    presetBox.addSectionHeading ("Factory");
    presetBox.addItemList (factory, 1);

    if (! userPresets.isEmpty())
    {
        presetBox.addSeparator();
        presetBox.addSectionHeading ("User");

        for (int i = 0; i < userPresets.size(); ++i)
        {
            const auto name = userPresets[i].getFileNameWithoutExtension();
            presetBox.addItem (name, userPresetIdOffset + i);

            if (selectedId == 0 && name == shownPresetName)
                selectedId = userPresetIdOffset + i;
        }
    }

    if (selectedId != 0)
        presetBox.setSelectedId (selectedId, juce::dontSendNotification);
    else
        presetBox.setText (shownPresetName, juce::dontSendNotification);
}

void GlueView::presetSelected()
{
    const auto id = presetBox.getSelectedId();

    if (id >= userPresetIdOffset)
    {
        if (! processor.presets.load (userPresets[id - userPresetIdOffset]))
        {
            showError ("This preset could not be read.");
            refreshPresetList();
        }
    }
    else if (id > 0)
    {
        processor.presets.loadFactory (id - 1);
    }

    shownPresetName = processor.presets.getCurrentName();
}

void GlueView::stepPreset (int delta)
{
    const auto count = presetBox.getNumItems();
    const auto current = presetBox.getSelectedItemIndex();
    const auto next = current < 0 ? (delta > 0 ? 0 : count - 1) : (current + delta + count) % count;
    presetBox.setSelectedItemIndex (next, juce::sendNotificationSync);
}

void GlueView::loadPresetFromFile()
{
    const auto directory = PresetManager::getUserDirectory();
    directory.createDirectory();

    fileChooser = std::make_unique<juce::FileChooser> ("Load VoxWave Glue preset", directory,
                                                       juce::String ("*") + PresetManager::fileExtension);

    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& chooser)
                              {
                                  const auto file = chooser.getResult();

                                  if (file == juce::File())
                                      return;

                                  if (! processor.presets.load (file))
                                      showError ("This is not a VoxWave Glue preset.");

                                  refreshPresetList();
                              });
}

void GlueView::showError (const juce::String& message)
{
    juce::NativeMessageBox::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "VoxWave Glue", message, this);
}

//==============================================================================
VoxWaveGlueEditor::VoxWaveGlueEditor (VoxWaveGlueProcessor& p)
    : AudioProcessorEditor (p), view (p)
{
    setOpaque (true);
    addAndMakeVisible (view);

    constexpr auto width = GlueView::designWidth, height = GlueView::designHeight;
    const auto saved = juce::jlimit (width * 3 / 4, width * 2, settings->file.getIntValue (editorWidthKey, width));

    setResizable (true, true);
    setResizeLimits (width * 3 / 4, height * 3 / 4, width * 2, height * 2);
    getConstrainer()->setFixedAspectRatio ((double) width / height);

    resizableCorner->setLookAndFeel (&view.getLookAndFeel());
    setSize (saved, juce::roundToInt ((double) saved * height / width));
    rememberSize = true;
}

VoxWaveGlueEditor::~VoxWaveGlueEditor()
{
    resizableCorner->setLookAndFeel (nullptr); // it outlives the view
}

void VoxWaveGlueEditor::resized()
{
    const auto scaleX = (float) getWidth() / (float) GlueView::designWidth;
    const auto scaleY = (float) getHeight() / (float) GlueView::designHeight;
    view.setTransform (juce::AffineTransform::scale (scaleX, scaleY));

    if (rememberSize) // setting the resize limits already resizes the window
        settings->file.setValue (editorWidthKey, getWidth());
}
