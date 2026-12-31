#include "PluginProcessor.h"
#include "PluginEditor.h"

CyberPainterAudioProcessor::CyberPainterAudioProcessor()
    : AudioProcessor (BusesProperties()
                      .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout()),
      presetManager (apvts, engine)
{
    presetManager.loadFactoryPreset (0);
}

juce::AudioProcessorValueTreeState::ParameterLayout CyberPainterAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("inGain", 1), "Input Gain",
        juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("outGain", 1), "Output Gain",
        juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("smoothMs", 1), "Smooth Crossfade",
        juce::NormalisableRange<float> (2.0f, 50.0f, 0.5f), 5.0f));

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("snapMode", 1), "Snap Grid",
        juce::StringArray { "FREE", "1/4", "1/8", "1/16" }, 3));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID ("originalBypass", 1), "Original A/B", false));

    return { params.begin(), params.end() };
}

void CyberPainterAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
}

void CyberPainterAudioProcessor::releaseResources()
{
    engine.reset();
}

bool CyberPainterAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& mainOut = layouts.getMainOutputChannelSet();
    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;

    if (layouts.getMainInputChannelSet() != mainOut)
        return false;

    return true;
}

void CyberPainterAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    auto totalNumInputChannels  = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();
    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    double bpm = 120.0;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto hostBpm = pos->getBpm())
                if (*hostBpm >= 40.0 && *hostBpm <= 240.0)
                    bpm = *hostBpm;
        }
    }
    lastBpm.store (bpm);

    float inGain   = apvts.getRawParameterValue ("inGain")->load();
    float outGain  = apvts.getRawParameterValue ("outGain")->load();
    float smoothMs = apvts.getRawParameterValue ("smoothMs")->load();
    bool  origByp  = apvts.getRawParameterValue ("originalBypass")->load() > 0.5f;

    engine.processBlock (buffer, bpm, inGain, outGain, smoothMs, origByp);
}

int CyberPainterAudioProcessor::getNumPrograms() { return presetManager.getNumFactoryPresets(); }
int CyberPainterAudioProcessor::getCurrentProgram() { return presetManager.getCurrentPresetIndex(); }
void CyberPainterAudioProcessor::setCurrentProgram (int index) { presetManager.loadFactoryPreset (index); }
const juce::String CyberPainterAudioProcessor::getProgramName (int index) { return presetManager.getFactoryPresetName (index); }

void CyberPainterAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree root ("CyberPainterState");
    root.addChild (apvts.copyState(), -1, nullptr);
    root.addChild (engine.saveTimelineState(), -1, nullptr);

    if (auto xml = root.createXml())
        copyXmlToBinary (*xml, destData);
}

void CyberPainterAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto root = juce::ValueTree::fromXml (*xml);
        if (root.isValid() && root.hasType ("CyberPainterState"))
        {
            if (auto apvtsTree = root.getChildWithName (apvts.state.getType()); apvtsTree.isValid())
                apvts.replaceState (apvtsTree);
            if (auto tlTree = root.getChildWithName ("CyberPainterTimeline"); tlTree.isValid())
                engine.loadTimelineState (tlTree);
        }
    }
}

juce::AudioProcessorEditor* CyberPainterAudioProcessor::createEditor()
{
    return new CyberPainterAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CyberPainterAudioProcessor();
}
