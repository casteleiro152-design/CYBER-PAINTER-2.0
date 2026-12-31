#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"
#include "CyberLookAndFeel.h"

namespace cyber
{

enum class TimelineTool : int
{
    Draw = 0,
    Select,
    Volume,
    Erase
};

// ==============================================================================
// Stereo Segmented LED Meter
// ==============================================================================
class StereoLedMeter : public juce::Component
{
public:
    void setLevels (float leftLin, float rightLin);
    void paint (juce::Graphics& g) override;

private:
    float levelL = 0.0f;
    float levelR = 0.0f;
};

// ==============================================================================
// Interactive Waveform Timeline + Painted Blocks + Volume Automation Curve
// ==============================================================================
class WaveformTimelineComponent : public juce::Component
{
public:
    WaveformTimelineComponent (CyberPainterEngine& eng);

    void setActiveTool (TimelineTool tool) { currentTool = tool; repaint(); }
    TimelineTool getActiveTool() const { return currentTool; }
    void setBrushEffect (EffectType type) { brushEffect = type; }
    void setSnapDivisions (int divs) { snapDivisions = divs; repaint(); }

    std::function<void()> onSelectionChanged;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;

private:
    float xToNorm (float x) const;
    float normToX (float norm) const;
    float yToDb (float y) const;
    float dbToY (float db) const;
    float applySnap (float norm) const;

    CyberPainterEngine& engine;
    TimelineTool currentTool = TimelineTool::Draw;
    EffectType brushEffect = EffectType::Harmony;
    int snapDivisions = 16;

    // Drag states
    bool isPaintingBlock = false;
    float paintStartNorm = 0.0f;
    float paintEndNorm = 0.0f;

    int draggingBlockId = -1;
    int dragEdgeMode = 0; // 0 = move, 1 = left edge, 2 = right edge
    float dragOffsetNorm = 0.0f;
    EffectBlock dragOriginalBlock;

    int draggingVolNodeIdx = -1;
    std::vector<VolumeNode> workingVolNodes;

    std::vector<float> minL, maxL, minR, maxR;
};

// ==============================================================================
// Effect Pad Button (with Neon Glow & Instance Counter)
// ==============================================================================
class EffectPadButton : public juce::Component
{
public:
    EffectPadButton (EffectType type);

    EffectType getEffectType() const { return fxType; }
    void setSelected (bool sel) { selected = sel; repaint(); }
    void setCount (int c) { if (count != c) { count = c; repaint(); } }

    std::function<void(EffectType)> onClick;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { hovered = true; repaint(); }
    void mouseExit  (const juce::MouseEvent&) override { hovered = false; repaint(); }

private:
    EffectType fxType;
    bool selected = false;
    bool hovered = false;
    int count = 0;
};

// ==============================================================================
// Contextual Effect Visualizer Graph (Bottom Panel Center)
// ==============================================================================
class ContextualGraphComponent : public juce::Component
{
public:
    void setBlockState (const EffectBlock& b) { block = b; repaint(); }
    void paint (juce::Graphics& g) override;

private:
    EffectBlock block;
};

// ==============================================================================
// Drag-to-DAW Export Button
// ==============================================================================
class DragExportButton : public juce::Component
{
public:
    DragExportButton (const juce::String& labelText, bool fxOnlyMode);

    std::function<juce::File(bool)> onRequestRender;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseEnter (const juce::MouseEvent&) override { hovered = true; repaint(); }
    void mouseExit  (const juce::MouseEvent&) override { hovered = false; repaint(); }

private:
    juce::String text;
    bool fxOnly = false;
    bool hovered = false;
    bool dragStarted = false;
    juce::Point<int> dragStartPos;
};

} // namespace cyber

// ==============================================================================
// Main Plugin Editor
// ==============================================================================
class CyberPainterAudioProcessorEditor : public juce::AudioProcessorEditor,
                                         public juce::DragAndDropContainer,
                                         private juce::Timer
{
public:
    explicit CyberPainterAudioProcessorEditor (CyberPainterAudioProcessor&);
    ~CyberPainterAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void syncContextualPanelFromEngine();
    void applyContextualPanelToEngine();
    void updateToolButtonStates();
    void updateTransportButtonStates();
    void selectEffectPad (cyber::EffectType type);
    void triggerExportToDaw (bool fxOnly, bool allowSaveDialog);

    CyberPainterAudioProcessor& processorRef;
    cyber::CyberLookAndFeel lookAndFeel;

    // Header controls
    juce::TextButton prevPresetBtn { "<" }, nextPresetBtn { ">" };
    juce::ComboBox presetBox;
    juce::TextButton savePresetBtn { "SAVE" }, loadPresetBtn { "LOAD" };
    juce::ComboBox snapBox;
    juce::Label bpmLabel;

    cyber::StereoLedMeter meterIn, meterOut;
    juce::Slider inGainSlider, outGainSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inGainAtt, outGainAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> snapAtt;

    // Main Timeline + Right vertical toolbar
    cyber::WaveformTimelineComponent timeline;
    juce::TextButton toolVolBtn    { "VOL" };
    juce::TextButton toolDrawBtn   { "DRAW" };
    juce::TextButton toolSelectBtn { "SEL" };
    juce::TextButton toolEraseBtn  { "DEL" };
    juce::TextButton toolClearBtn  { "CLR" };

    // Transport & Export bar
    juce::TextButton captureBtn  { "CAPTURE" };
    juce::TextButton newTakeBtn  { "NEW TAKE" };
    juce::TextButton playBtn     { "PLAY" };
    juce::TextButton originalBtn { "ORIGINAL" };
    juce::TextButton liveBtn     { "LIVE" };
    cyber::DragExportButton dragToDawBtn { "DRAG TO DAW", false };
    cyber::DragExportButton dragFxBtn    { "DRAG FX ONLY", true };
    juce::Label bufferStatusLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> originalAtt;

    // 14 Effect Pads (2 rows x 7 cols)
    std::vector<std::unique_ptr<cyber::EffectPadButton>> effectPads;

    // Bottom Contextual Editor Panel
    juce::Label ctxTitleLabel, ctxSubtitleLabel;
    juce::ComboBox ctxModeBox;
    juce::ComboBox ctxKeyBox;
    cyber::ContextualGraphComponent ctxGraph;

    juce::Slider ctxParam1Slider, ctxParam2Slider, ctxMixSlider, ctxLevelSlider;
    juce::Label  ctxParam1Name,   ctxParam2Name,   ctxMixName,   ctxLevelName;
    juce::Label  ctxParam1Val,    ctxParam2Val,    ctxMixVal,    ctxLevelVal;

    juce::Slider smoothSlider;
    juce::Label  smoothLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> smoothAtt;
    juce::TextButton quickExportBtn { "AL DAW" };

    bool isUpdatingContextUI = false;
    std::unique_ptr<juce::FileChooser> fileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CyberPainterAudioProcessorEditor)
};
