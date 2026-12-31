#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "CyberPainterEngine.h"

namespace cyber
{

struct FactoryPreset
{
    juce::String name;
    float inGainDb;
    float outGainDb;
    float smoothMs;
    int snapMode;
    std::vector<EffectBlock> blocks;
    std::vector<VolumeNode> volNodes;
};

class PresetManager
{
public:
    PresetManager (juce::AudioProcessorValueTreeState& apvts, CyberPainterEngine& engine);

    int getNumFactoryPresets() const { return static_cast<int>(factoryPresets.size()); }
    juce::String getFactoryPresetName (int index) const;
    void loadFactoryPreset (int index);
    int getCurrentPresetIndex() const { return currentPresetIndex; }

    void savePresetToFile (const juce::File& file);
    bool loadPresetFromFile (const juce::File& file);

private:
    void initFactoryPresets();

    juce::AudioProcessorValueTreeState& apvts;
    CyberPainterEngine& engine;
    std::vector<FactoryPreset> factoryPresets;
    int currentPresetIndex = 0;
};

} // namespace cyber
