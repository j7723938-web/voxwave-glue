#include "PresetManager.h"
#include "DSP/GlueCompressor.h"

#include <cmath>
#include <map>

namespace
{
    constexpr auto presetTag = "VoxWaveGluePreset";
    const juce::Identifier nameProperty { "presetName" };

    struct FactoryPreset
    {
        const char* name;
        std::map<juce::String, float> values; // anything not listed uses the parameter default
    };

    // Thresholds are set for a mix peaking around -6 dBFS: about 2 dB of gain
    // reduction for Gentle Glue and 3-4 dB for Mix Bus.
    const std::vector<FactoryPreset>& getFactoryPresets()
    {
        constexpr auto autoRelease = (float) GlueCompressor::autoRelease;

        static const std::vector<FactoryPreset> presets {
            { "Init", {} },
            { "Gentle Glue",    { { "threshold",  2.5f }, { "ratio", 0.0f }, { "attack", 5.0f }, { "release", autoRelease }, { "schpf", 60.0f }, { "makeup", 1.5f } } },
            { "Mix Bus",        { { "threshold",  3.5f }, { "ratio", 1.0f }, { "attack", 4.0f }, { "release", autoRelease }, { "schpf", 80.0f }, { "makeup", 2.5f } } },
            { "Slam",           { { "threshold",  0.0f }, { "ratio", 2.0f }, { "attack", 0.0f }, { "release", 1.0f }, { "makeup", 7.0f }, { "softclip", 1.0f } } },
            { "Parallel Crush", { { "threshold", -6.0f }, { "ratio", 2.0f }, { "attack", 0.0f }, { "release", 0.0f }, { "makeup", 10.0f }, { "mix", 40.0f } } },
        };
        return presets;
    }
}

template <typename ValueForParameter>
void PresetManager::apply (const juce::String& name, ValueForParameter&& valueFor)
{
    for (auto* p : state.processor.getParameters())
    {
        if (auto* parameter = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            const std::optional<float> value = valueFor (parameter->paramID);
            const auto normalised = value.has_value() && std::isfinite (*value) ? parameter->convertTo0to1 (*value)
                                                                                : parameter->getDefaultValue();
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost (normalised);
            parameter->endChangeGesture();
        }
    }

    state.state.setProperty (nameProperty, name, nullptr);
}

juce::StringArray PresetManager::getFactoryNames()
{
    juce::StringArray names;

    for (const auto& preset : getFactoryPresets())
        names.add (preset.name);

    return names;
}

void PresetManager::loadFactory (int index)
{
    const auto& preset = getFactoryPresets()[(size_t) index];

    apply (preset.name, [&preset] (const juce::String& id) -> std::optional<float>
    {
        const auto found = preset.values.find (id);
        return found != preset.values.end() ? std::optional<float> (found->second) : std::nullopt;
    });
}

juce::File PresetManager::getUserDirectory()
{
    auto directory = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);

   #if JUCE_MAC
    directory = directory.getChildFile ("Application Support");
   #endif

    return directory.getChildFile ("VoxWave").getChildFile ("Glue").getChildFile ("Presets");
}

juce::Array<juce::File> PresetManager::getUserPresets()
{
    auto files = getUserDirectory().findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension);
    files.sort();
    return files;
}

juce::File PresetManager::getFileForName (const juce::String& name)
{
    const auto legal = juce::File::createLegalFileName (name.trim()).trimCharactersAtStart (".");
    return legal.isEmpty() ? juce::File() : getUserDirectory().getChildFile (legal + fileExtension);
}

bool PresetManager::save (const juce::File& file)
{
    juce::XmlElement xml (presetTag);
    xml.setAttribute ("version", 1);

    for (auto* p : state.processor.getParameters())
    {
        if (auto* parameter = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            auto* element = xml.createNewChildElement ("PARAM");
            element->setAttribute ("id", parameter->paramID);
            element->setAttribute ("value", parameter->convertFrom0to1 (parameter->getValue()));
        }
    }

    if (! file.getParentDirectory().createDirectory() || ! xml.writeTo (file))
        return false;

    state.state.setProperty (nameProperty, file.getFileNameWithoutExtension(), nullptr);
    return true;
}

bool PresetManager::load (const juce::File& file)
{
    const auto xml = juce::parseXMLIfTagMatches (file, presetTag);

    if (xml == nullptr)
        return false;

    apply (file.getFileNameWithoutExtension(), [&xml] (const juce::String& id) -> std::optional<float>
    {
        if (const auto* element = xml->getChildByAttribute ("id", id); element != nullptr && element->hasAttribute ("value"))
            return (float) element->getDoubleAttribute ("value");

        return std::nullopt;
    });

    return true;
}

juce::String PresetManager::getCurrentName() const
{
    return state.state.getProperty (nameProperty, "Init").toString();
}

void PresetManager::stateRestored()
{
    // Sessions saved with 1.0 carry no preset name, and their settings are not "Init".
    if (! state.state.hasProperty (nameProperty))
        state.state.setProperty (nameProperty, "Custom", nullptr);
}
