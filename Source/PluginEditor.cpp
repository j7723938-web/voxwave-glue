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
    // Transparent: the Liquid Glass layer underneath draws background and glass.
    setOpaque (false);

    softClip.setClickingTogglesState (true);

    presetBox.setJustificationType (juce::Justification::centred);
    presetBox.setTitle ("Preset");
    presetBox.onChange = [this] { presetSelected(); };

    presetBar.previousButton.setTitle ("Previous preset");
    presetBar.nextButton.setTitle ("Next preset");
    presetBar.onStep = [this] (int delta) { stepPreset (delta); };
    presetBar.onLoad = [this] { loadPresetFromFile(); };
    themeButton.onClick = [this] { toggleTheme(); };

    presetBar.onSave = [this]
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

    for (auto* c : std::initializer_list<juce::Component*> { &panelLeft, &panelCentre, &panelRight, &panelFooter, &logo, &presetBar,
                                                            &threshold, &sidechainHpf, &attack, &release, &makeUp, &mix,
                                                            &ratio, &mode, &softClip, &grMeter, &levelMeter, &themeButton })
        addAndMakeVisible (c);

    addChildComponent (saveSheet);

    // After adding the children, so that all of them are notified
    setLookAndFeel (&lookAndFeel);
    themeBlend.jumpTo (isLightMode() ? 1.0f : 0.0f);
    applyTheme();

    refreshPresetList();

    setSize (designWidth, designHeight);
    startTimerHz (60);
}

GlueView::~GlueView()
{
    setLookAndFeel (nullptr);
}

//==============================================================================
void GlueView::resized()
{
    // 8 px grid. Header 72 px, body 72..384, status bar 392..440.
    logo.setBounds (getWidth() / 2 - 64, 8, 128, 56);
    presetBar.setBounds (16, 20, 288, 32);
    themeButton.setBounds (getWidth() - 48, 22, 32, 28);

    panelLeft.setBounds   (16,  72, 192, 312);
    panelCentre.setBounds (224, 72, 312, 312);
    panelRight.setBounds  (552, 72, 192, 312);
    panelFooter.setBounds (16, 392, 728, 48);

    {
        auto f = panelFooter.getBounds().reduced (16, 8);
        softClip.setBounds (f.removeFromLeft (96));
        f.removeFromLeft (8);
        mode.setBounds (f.removeFromLeft (136));
        f.removeFromLeft (24);
        grMeter.setBounds (f.removeFromLeft (208));
        f.removeFromLeft (24);
        levelMeter.setBounds (f);
    }

    const auto leftX   = panelLeft.getBounds().getCentreX();
    const auto centreX = panelCentre.getBounds().getCentreX();
    const auto rightX  = panelRight.getBounds().getCentreX();

    threshold.place    ({ leftX, 80 }, 152);
    sidechainHpf.place ({ leftX, 264 }, 104);

    ratioLabelArea = { centreX - 100, 84, 200, 16 };
    ratio.setBounds (centreX - 128, 104, 256, 32);
    attack.place  ({ centreX - 72, 184 }, 136);
    release.place ({ centreX + 72, 184 }, 136);

    makeUp.place ({ rightX, 80 }, 152);
    mix.place    ({ rightX, 264 }, 104);

    saveSheet.setBounds (getLocalBounds());
}

void GlueView::paint (juce::Graphics& g)
{
    const auto& t = lookAndFeel.getTheme();
    g.setColour (t.textSecondary);
    g.setFont (VoxWaveLookAndFeel::font (10.0f, true, 2.0f));
    g.drawText ("RATIO", ratioLabelArea, juce::Justification::centred);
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

    if (onThemeChanged)
        onThemeChanged (lookAndFeel.getTheme());

    repaint();
}

void GlueView::timerCallback()
{
    // Polling the shared setting keeps every open instance in step.
    themeBlend.setTarget (isLightMode() ? 1.0f : 0.0f);

    if (themeBlend.tick())
        applyTheme();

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
    setOpaque (false);
    addAndMakeVisible (view);

    view.onThemeChanged = [this] (const VoxWaveTheme& t)
    {
        glass.setTheme (t, 0.5f);
        repaint();
    };
    view.applyTheme();
    glass.attachTo (*this);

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
    glass.detach();
    view.onThemeChanged = nullptr;
    resizableCorner->setLookAndFeel (nullptr); // it outlives the view
}

void VoxWaveGlueEditor::paint (juce::Graphics& g)
{
    // Software stand-in while OpenGL isn't (yet) rendering
    if (! glass.isRendering())
        glass.paintFallback (g);
}

void VoxWaveGlueEditor::resized()
{
    const auto scaleX = (float) getWidth() / (float) GlueView::designWidth;
    const auto scaleY = (float) getHeight() / (float) GlueView::designHeight;
    view.setTransform (juce::AffineTransform::scale (scaleX, scaleY));

    if (rememberSize) // setting the resize limits already resizes the window
        settings->file.setValue (editorWidthKey, getWidth());
}
