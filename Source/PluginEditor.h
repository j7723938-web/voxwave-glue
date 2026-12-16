#pragma once

#include "PluginProcessor.h"
#include "UI/GRMeter.h"
#include "UI/LevelMeter.h"

#include <voxwave_liquid_glass/voxwave_liquid_glass.h>

/** Preferences shared by all instances, independent of the host session. */
struct UserSettings
{
    UserSettings();

    juce::PropertiesFile file;
};

/** Modal sheet inside the plugin window that asks for a preset name. */
class SavePresetSheet final : public juce::Component
{
public:
    SavePresetSheet();

    void open (const juce::String& suggestedName);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    std::function<void (const juce::File&)> onSave;

private:
    void updateState();
    void confirm();
    void close();
    juce::Rectangle<int> getSheetBounds() const { return getLocalBounds().withSizeKeepingCentre (320, 156); }

    juce::TextEditor nameField;
    juce::TextButton cancelButton { "CANCEL" }, saveButton { "SAVE" };
    juce::String hint;
};

/** The whole interface at its design size; the editor scales it to the window.
    Glass bodies (panels, knobs, buttons) are rendered by the editor's LiquidGlass. */
class GlueView final : public juce::Component, private juce::Timer
{
public:
    static constexpr int designWidth = 760, designHeight = 456; // 8 px grid

    explicit GlueView (VoxWaveGlueProcessor&);
    ~GlueView() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** Called with the current (cross-faded) theme whenever it changes. */
    std::function<void (const VoxWaveTheme&)> onThemeChanged;
    void applyTheme();

private:
    void timerCallback() override;

    void toggleTheme();
    bool isLightMode() const;

    void refreshPresetList();
    void presetSelected();
    void stepPreset (int delta);
    void loadPresetFromFile();
    void showError (const juce::String& message);

    VoxWaveGlueProcessor& processor;
    juce::SharedResourcePointer<UserSettings> settings;
    VoxWaveLookAndFeel lookAndFeel;

    voxwave::GlassPanel panelLeft, panelCentre, panelRight, panelFooter;
    voxwave::GlassLogo logo { "Glue" };
    voxwave::GlassPresetBar presetBar;
    juce::ComboBox& presetBox = presetBar.presetBox;

    voxwave::GlassKnob threshold, sidechainHpf, attack, release, makeUp, mix;
    voxwave::SegmentedSwitch ratio, mode;
    voxwave::GlassButton softClip { "SOFT CLIP" };
    juce::AudioProcessorValueTreeState::ButtonAttachment softClipAttachment;
    GRMeter grMeter;
    LevelMeter levelMeter;

    ThemeToggle themeButton;
    SavePresetSheet saveSheet;
    juce::TooltipWindow tooltipWindow { this, 600 };
    std::unique_ptr<juce::FileChooser> fileChooser;

    juce::Array<juce::File> userPresets;
    juce::String shownPresetName;

    juce::Rectangle<int> ratioLabelArea;

    LinearAnimation themeBlend { 200.0 };
    int presetSyncCounter = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GlueView)
};

class VoxWaveGlueEditor final : public juce::AudioProcessorEditor
{
public:
    explicit VoxWaveGlueEditor (VoxWaveGlueProcessor&);
    ~VoxWaveGlueEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::SharedResourcePointer<UserSettings> settings;
    voxwave::LiquidGlass glass;
    GlueView view;
    bool rememberSize = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxWaveGlueEditor)
};
