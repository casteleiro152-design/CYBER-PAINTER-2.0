#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "CyberPainterEngine.h"
#include "PresetManager.h"

class CyberPainterAudioProcessor : public juce::AudioProcessor
{
public:
    CyberPainterAudioProcessor();
    ~CyberPainterAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "CYBER PAINTER"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.5; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() { return apvts; }
    cyber::CyberPainterEngine& getEngine() { return engine; }
    cyber::PresetManager& getPresetManager() { return presetManager; }

    double getLastKnownBpm() const { return lastBpm.load(); }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    juce::AudioProcessorValueTreeState apvts;
    cyber::CyberPainterEngine engine;
    cyber::PresetManager presetManager;
    std::atomic<double> lastBpm { 120.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CyberPainterAudioProcessor)
};
