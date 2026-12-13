#include "PluginEditor.h"

namespace
{
    constexpr int editorWidth = 700, editorHeight = 350;

    struct Sections
    {
        juce::Rectangle<int> toolbar, input, compressor, output, meters;
    };

    Sections getSections()
    {
        constexpr int margin = 12, gap = 8;

        auto area = juce::Rectangle<int> (editorWidth, editorHeight).reduced (margin);
        Sections s;
        s.toolbar = area.removeFromTop (32);
        area.removeFromTop (gap);
        s.input = area.removeFromLeft (152);
        area.removeFromLeft (gap);
        s.compressor = area.removeFromLeft (232);
        area.removeFromLeft (gap);
        s.output = area.removeFromLeft (126);
        area.removeFromLeft (gap);
        s.meters = area;
        return s;
    }

    juce::AudioParameterChoice& getChoice (VoxWaveGlueProcessor& p, const char* id)
    {
        return *dynamic_cast<juce::AudioParameterChoice*> (p.apvts.getParameter (id));
    }
}

//==============================================================================
ChoiceButtons::ChoiceButtons (juce::AudioParameterChoice& parameter)
    : attachment (parameter, [this] (float value)
                  {
                      for (int i = 0; i < buttons.size(); ++i)
                          buttons[i]->setToggleState (i == juce::roundToInt (value), juce::dontSendNotification);
                  })
{
    for (int i = 0; i < parameter.choices.size(); ++i)
    {
        auto* button = buttons.add (new juce::TextButton (parameter.choices[i].toUpperCase()));
        button->setTitle (parameter.getName (64) + " " + parameter.choices[i]);
        button->onClick = [this, i] { attachment.setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (button);
    }

    attachment.sendInitialUpdate();
}

void ChoiceButtons::resized()
{
    const auto width = getWidth() / buttons.size();

    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setBounds (i * width, 0, width, getHeight());
}

//==============================================================================
VoxWaveGlueEditor::Backdrop::Backdrop()
{
    setOpaque (true);
    setBufferedToImage (true);
    setInterceptsMouseClicks (false, false);
}

void VoxWaveGlueEditor::Backdrop::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.fillAll (theme::background);

    // Soft out-of-focus light behind the glass
    const auto light = [&] (juce::Colour colour, float x, float y, float radius)
    {
        g.setGradientFill (juce::ColourGradient (colour, x, y, colour.withAlpha (0.0f), x + radius, y, true));
        g.fillRect (bounds);
    };

    light (theme::accent.withAlpha (0.26f),          bounds.getWidth() * 0.86f, bounds.getHeight() * 0.10f, 330.0f);
    light (juce::Colour (0xff5e5ce6).withAlpha (0.24f), bounds.getWidth() * 0.12f, bounds.getHeight() * 0.95f, 360.0f);
    light (juce::Colour (0xff64d2ff).withAlpha (0.08f), bounds.getWidth() * 0.45f, bounds.getHeight() * 0.15f, 260.0f);

    // Frost: fine monochrome grain with a fixed seed
    juce::Image grain (juce::Image::ARGB, 256, 256, true);
    {
        juce::Image::BitmapData pixels (grain, juce::Image::BitmapData::writeOnly);
        juce::Random random (42);

        for (int y = 0; y < grain.getHeight(); ++y)
            for (int x = 0; x < grain.getWidth(); ++x)
                pixels.setPixelColour (x, y, juce::Colours::white.withAlpha ((juce::uint8) random.nextInt (9)));
    }
    g.setTiledImageFill (grain, 0, 0, 1.0f);
    g.fillRect (bounds);

    const auto sections = getSections();

    for (const auto& panel : { sections.input, sections.compressor, sections.output, sections.meters })
        theme::drawGlassPanel (g, panel.toFloat(), 16.0f);

    auto title = sections.toolbar.withTrimmedLeft (6);
    const auto font = theme::font (15.0f, true).withExtraKerningFactor (0.08f);
    g.setFont (font);
    g.setColour (theme::text);
    g.drawText ("VOXWAVE", title, juce::Justification::centredLeft, false);
    title.removeFromLeft (juce::roundToInt (juce::GlyphArrangement::getStringWidth (font, "VOXWAVE ")));
    g.setColour (theme::accent);
    g.drawText ("GLUE", title, juce::Justification::centredLeft, false);
}

//==============================================================================
VoxWaveGlueEditor::VoxWaveGlueEditor (VoxWaveGlueProcessor& p)
    : AudioProcessorEditor (p),
      processorRef (p),
      threshold    (p.apvts, ParamID::threshold, "THRESHOLD"),
      sidechainHpf (p.apvts, ParamID::scHpf,     "SC HPF"),
      ratio        (getChoice (p, ParamID::ratio)),
      attack       (p.apvts, ParamID::attack,    "ATTACK"),
      release      (p.apvts, ParamID::release,   "RELEASE", (double) GlueCompressor::autoRelease),
      makeUp       (p.apvts, ParamID::makeUp,    "MAKE-UP"),
      mix          (p.apvts, ParamID::mix,       "MIX"),
      mode         (getChoice (p, ParamID::midSide)),
      softClipAttachment (p.apvts, ParamID::softClip, softClip)
{
    setOpaque (true);

    ratioTitle.setText ("RATIO", juce::dontSendNotification);
    ratioTitle.setFont (theme::font (11.0f, true));
    ratioTitle.setColour (juce::Label::textColourId, theme::textDim);
    ratioTitle.setJustificationType (juce::Justification::centred);

    softClip.setClickingTogglesState (true);

    for (auto* c : std::initializer_list<juce::Component*> { &backdrop, &threshold, &sidechainHpf, &ratioTitle, &ratio, &attack,
                                                            &release, &makeUp, &mix, &grMeter, &outputMeter, &mode, &softClip })
        addAndMakeVisible (c);

    setLookAndFeel (&lookAndFeel); // after adding the children, so that they are notified
    setSize (editorWidth, editorHeight);
    startTimerHz (30);
}

VoxWaveGlueEditor::~VoxWaveGlueEditor()
{
    setLookAndFeel (nullptr);
}

void VoxWaveGlueEditor::timerCallback()
{
    grMeter.push (processorRef.readGainReductionDb());
    outputMeter.push (processorRef.readOutputPeak (0), processorRef.readOutputPeak (1));
}

void VoxWaveGlueEditor::resized()
{
    backdrop.setBounds (getLocalBounds());

    auto [toolbar, input, compressor, output, meters] = getSections();

    softClip.setBounds (toolbar.removeFromRight (96));
    toolbar.removeFromRight (10);
    mode.setBounds (toolbar.removeFromRight (148));

    input.reduce (8, 12);
    threshold.setBounds (input.removeFromTop (158));
    sidechainHpf.setBounds (input.withTrimmedTop (4));

    compressor.reduce (12, 12);
    ratioTitle.setBounds (compressor.removeFromTop (16));
    compressor.removeFromTop (6);
    ratio.setBounds (compressor.removeFromTop (38));
    compressor.removeFromTop (34);
    const auto knobs = compressor.removeFromTop (134);
    attack.setBounds (knobs.withWidth (knobs.getWidth() / 2));
    release.setBounds (knobs.withTrimmedLeft (knobs.getWidth() / 2));

    output.reduce (8, 12);
    makeUp.setBounds (output.removeFromTop (output.getHeight() / 2).withTrimmedBottom (4));
    mix.setBounds (output.withTrimmedTop (4));

    meters.reduce (8, 12);
    grMeter.setBounds (meters.removeFromLeft (meters.getWidth() / 2));
    outputMeter.setBounds (meters);
}
