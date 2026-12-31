#include "PresetManager.h"

namespace cyber
{

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& state, CyberPainterEngine& eng)
    : apvts (state), engine (eng)
{
    initFactoryPresets();
}

void PresetManager::initFactoryPresets()
{
    auto makeB = [] (EffectType t, float s, float e, float p1, float p2, float mix, float lvl = 0.0f, int mode = 0)
    {
        EffectBlock b;
        b.type = t; b.startNorm = s; b.endNorm = e;
        b.param1 = p1; b.param2 = p2; b.mix = mix; b.levelDb = lvl; b.mode = mode;
        return b;
    };

    factoryPresets.push_back ({
        "NEON VOX DRIFT", 0.0f, 0.0f, 6.0f, 3,
        {
            makeB (EffectType::Swell,   0.04f, 0.18f, 0.55f, 0.85f, 1.0f),
            makeB (EffectType::Phone,   0.19f, 0.36f, 0.45f, 0.50f, 0.90f),
            makeB (EffectType::Stutter, 0.37f, 0.53f, 0.65f, 0.40f, 1.0f),
            makeB (EffectType::Doubler, 0.54f, 0.70f, 0.60f, 0.50f, 0.70f),
            makeB (EffectType::Pan,     0.71f, 0.77f, 0.65f, 0.85f, 1.0f, 0.0f, 0),
            makeB (EffectType::Harmony, 0.78f, 0.96f, 0.80f, 0.55f, 0.48f, 1.5f, 0)
        },
        { {0.0f, 0.0f}, {0.20f, 2.5f}, {0.35f, -3.5f}, {0.55f, 1.5f}, {0.85f, 3.0f}, {1.0f, 0.0f} }
    });

    factoryPresets.push_back ({
        "80S TAPE BRAKE", 0.0f, 0.0f, 5.0f, 2,
        {
            makeB (EffectType::Reverb, 0.05f, 0.45f, 0.65f, 0.40f, 0.45f, 0.0f, 1),
            makeB (EffectType::Tape,   0.50f, 0.85f, 0.60f, 0.75f, 1.0f,  0.0f, 0)
        },
        { {0.0f, 0.0f}, {0.80f, 0.0f}, {1.0f, -6.0f} }
    });

    factoryPresets.push_back ({
        "CYBER HARMONY CHORUS", 0.0f, 0.0f, 8.0f, 2,
        {
            makeB (EffectType::Doubler, 0.05f, 0.45f, 0.55f, 0.45f, 0.65f),
            makeB (EffectType::Harmony, 0.46f, 0.95f, 0.85f, 0.55f, 0.52f, 1.0f, 0)
        },
        { {0.0f, 0.0f}, {0.5f, 2.0f}, {1.0f, 0.0f} }
    });

    factoryPresets.push_back ({
        "GLITCH STUTTER DROP", 0.0f, 0.0f, 4.0f, 3,
        {
            makeB (EffectType::Stutter, 0.10f, 0.35f, 0.80f, 0.55f, 1.0f),
            makeB (EffectType::Crush,   0.36f, 0.58f, 0.65f, 0.50f, 0.85f),
            makeB (EffectType::Reverse, 0.60f, 0.80f, 0.50f, 0.50f, 1.0f),
            makeB (EffectType::Tape,    0.81f, 0.96f, 0.70f, 0.65f, 1.0f, 0.0f, 0)
        },
        { {0.0f, 0.0f}, {1.0f, 0.0f} }
    });

    factoryPresets.push_back ({
        "RADIO PHONE HOOK", 0.0f, 0.0f, 5.0f, 2,
        {
            makeB (EffectType::Phone, 0.05f, 0.50f, 0.55f, 0.45f, 0.95f, 1.0f, 0),
            makeB (EffectType::Delay, 0.52f, 0.92f, 0.50f, 0.55f, 0.50f, 0.0f, 2)
        },
        { {0.0f, -2.0f}, {0.50f, 0.0f}, {1.0f, 0.0f} }
    });

    factoryPresets.push_back ({
        "TRANCE GATE PULSE", 0.0f, 0.0f, 4.0f, 3,
        {
            makeB (EffectType::Gate,   0.05f, 0.60f, 0.55f, 0.50f, 1.0f, 0.0f, 0),
            makeB (EffectType::Pan,    0.61f, 0.95f, 0.70f, 0.90f, 1.0f, 0.0f, 0)
        },
        { {0.0f, 0.0f}, {0.5f, 1.5f}, {1.0f, 0.0f} }
    });

    factoryPresets.push_back ({
        "OCTAVE PITCH SLAYER", 0.0f, 0.0f, 6.0f, 2,
        {
            makeB (EffectType::Pitch,   0.10f, 0.48f, 0.15f, 0.50f, 0.85f, 0.0f, 2),
            makeB (EffectType::Harmony, 0.50f, 0.90f, 0.50f, 0.70f, 0.55f, 1.0f, 1)
        },
        { {0.0f, 0.0f}, {1.0f, 0.0f} }
    });

    factoryPresets.push_back ({
        "DUCKING SPACE ECHO", 0.0f, 0.0f, 8.0f, 1,
        {
            makeB (EffectType::Delay,  0.05f, 0.50f, 0.50f, 0.60f, 0.55f, 0.0f, 1),
            makeB (EffectType::Reverb, 0.51f, 0.95f, 0.78f, 0.35f, 0.50f, 0.0f, 1)
        },
        { {0.0f, 0.0f}, {1.0f, 0.0f} }
    });

    factoryPresets.push_back ({
        "WIDE STEREO SWEEP", 0.0f, 0.0f, 6.0f, 2,
        {
            makeB (EffectType::Filter,  0.05f, 0.40f, 0.45f, 0.55f, 0.90f, 0.0f, 0),
            makeB (EffectType::Pan,     0.42f, 0.72f, 0.50f, 1.00f, 1.0f,  0.0f, 2),
            makeB (EffectType::Doubler, 0.73f, 0.96f, 0.80f, 0.60f, 0.75f, 0.5f, 0)
        },
        { {0.0f, -3.0f}, {0.5f, 2.0f}, {1.0f, 0.0f} }
    });

    factoryPresets.push_back ({
        "REVERSE SWELL BUILD", 0.0f, 0.0f, 10.0f, 1,
        {
            makeB (EffectType::Swell,   0.02f, 0.38f, 0.70f, 0.95f, 1.0f),
            makeB (EffectType::Reverse, 0.40f, 0.75f, 0.50f, 0.50f, 1.0f),
            makeB (EffectType::Reverb,  0.76f, 0.98f, 0.85f, 0.30f, 0.60f, 0.0f, 0)
        },
        { {0.0f, -6.0f}, {0.75f, 3.0f}, {1.0f, 0.0f} }
    });

    factoryPresets.push_back ({
        "LO-FI BIT ARCADE", 0.0f, 0.0f, 4.0f, 3,
        {
            makeB (EffectType::Crush, 0.08f, 0.45f, 0.75f, 0.60f, 0.90f),
            makeB (EffectType::Gate,  0.48f, 0.78f, 0.65f, 0.45f, 1.0f, 0.0f, 0),
            makeB (EffectType::Tape,  0.80f, 0.96f, 0.50f, 0.60f, 1.0f, 0.0f, 0)
        },
        { {0.0f, 0.0f}, {1.0f, 0.0f} }
    });

    factoryPresets.push_back ({
        "CLEAN CANVAS (EMPTY)", 0.0f, 0.0f, 5.0f, 3,
        {},
        { {0.0f, 0.0f}, {1.0f, 0.0f} }
    });
}

juce::String PresetManager::getFactoryPresetName (int index) const
{
    if (index >= 0 && index < static_cast<int>(factoryPresets.size()))
        return factoryPresets[static_cast<size_t>(index)].name;
    return "INIT";
}

void PresetManager::loadFactoryPreset (int index)
{
    if (index < 0 || index >= static_cast<int>(factoryPresets.size()))
        return;

    currentPresetIndex = index;
    const auto& p = factoryPresets[static_cast<size_t>(index)];

    if (auto* param = apvts.getParameter ("inGain"))   param->setValueNotifyingHost (param->convertTo0to1 (p.inGainDb));
    if (auto* param = apvts.getParameter ("outGain"))  param->setValueNotifyingHost (param->convertTo0to1 (p.outGainDb));
    if (auto* param = apvts.getParameter ("smoothMs")) param->setValueNotifyingHost (param->convertTo0to1 (p.smoothMs));
    if (auto* param = apvts.getParameter ("snapMode")) param->setValueNotifyingHost (param->convertTo0to1 (static_cast<float>(p.snapMode)));

    engine.clearAllBlocks();
    for (const auto& b : p.blocks)
        engine.addBlock (b);
    engine.setVolumeNodes (p.volNodes);
}

void PresetManager::savePresetToFile (const juce::File& file)
{
    juce::ValueTree root ("CyberPainterPreset");
    root.addChild (apvts.copyState(), -1, nullptr);
    root.addChild (engine.saveTimelineState(), -1, nullptr);

    if (auto xml = root.createXml())
        xml->writeTo (file);
}

bool PresetManager::loadPresetFromFile (const juce::File& file)
{
    if (! file.existsAsFile())
        return false;

    if (auto xml = juce::XmlDocument::parse (file))
    {
        auto root = juce::ValueTree::fromXml (*xml);
        if (root.isValid() && root.hasType ("CyberPainterPreset"))
        {
            if (auto apvtsTree = root.getChildWithName (apvts.state.getType()); apvtsTree.isValid())
                apvts.replaceState (apvtsTree);
            if (auto tlTree = root.getChildWithName ("CyberPainterTimeline"); tlTree.isValid())
                engine.loadTimelineState (tlTree);
            return true;
        }
    }
    return false;
}

} // namespace cyber
