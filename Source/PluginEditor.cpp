#include "PluginEditor.h"
#include <cmath>

namespace cyber
{

// ==============================================================================
// StereoLedMeter
// ==============================================================================
void StereoLedMeter::setLevels (float leftLin, float rightLin)
{
    levelL = juce::jmax (leftLin, levelL * 0.84f);
    levelR = juce::jmax (rightLin, levelR * 0.84f);
    repaint();
}

void StereoLedMeter::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (Palette::bgPanelDeep);
    g.fillRoundedRectangle (b, 4.0f);
    g.setColour (Palette::borderMetal);
    g.drawRoundedRectangle (b, 4.0f, 1.0f);

    auto drawBar = [&] (juce::Rectangle<float> area, float lin)
    {
        float db = juce::Decibels::gainToDecibels (lin, -60.0f);
        float norm = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f);
        const int numSegs = 20;
        float segW = (area.getWidth() - static_cast<float>(numSegs - 1) * 1.5f) / static_cast<float>(numSegs);

        for (int i = 0; i < numSegs; ++i)
        {
            float segNorm = static_cast<float>(i + 1) / static_cast<float>(numSegs);
            auto segRect = juce::Rectangle<float> (area.getX() + static_cast<float>(i) * (segW + 1.5f),
                                                   area.getY(), segW, area.getHeight());
            juce::Colour col = (segNorm < 0.6f) ? Palette::neonCyan
                             : (segNorm < 0.85f) ? Palette::neonPurple
                                                 : Palette::neonMagenta;
            g.setColour (norm >= segNorm ? col : col.withAlpha (0.14f));
            g.fillRoundedRectangle (segRect, 1.2f);
        }
    };

    auto inner = b.reduced (4.0f, 3.0f);
    float halfH = (inner.getHeight() - 3.0f) * 0.5f;
    drawBar (inner.withHeight (halfH), levelL);
    drawBar (inner.withY (inner.getY() + halfH + 3.0f).withHeight (halfH), levelR);
}

// ==============================================================================
// WaveformTimelineComponent
// ==============================================================================
WaveformTimelineComponent::WaveformTimelineComponent (CyberPainterEngine& eng)
    : engine (eng)
{
}

float WaveformTimelineComponent::xToNorm (float x) const
{
    auto w = static_cast<float>(juce::jmax (1, getWidth() - 16));
    return juce::jlimit (0.0f, 1.0f, (x - 8.0f) / w);
}

float WaveformTimelineComponent::normToX (float norm) const
{
    auto w = static_cast<float>(juce::jmax (1, getWidth() - 16));
    return 8.0f + juce::jlimit (0.0f, 1.0f, norm) * w;
}

float WaveformTimelineComponent::yToDb (float y) const
{
    float top = 34.0f;
    float bot = static_cast<float>(getHeight()) - 14.0f;
    float norm = 1.0f - juce::jlimit (0.0f, 1.0f, (y - top) / juce::jmax (1.0f, bot - top));
    return -24.0f + norm * 36.0f; // -24..+12 dB
}

float WaveformTimelineComponent::dbToY (float db) const
{
    float top = 34.0f;
    float bot = static_cast<float>(getHeight()) - 14.0f;
    float norm = juce::jlimit (0.0f, 1.0f, (db + 24.0f) / 36.0f);
    return bot - norm * (bot - top);
}

float WaveformTimelineComponent::applySnap (float norm) const
{
    if (snapDivisions <= 0)
        return norm;
    float step = 1.0f / static_cast<float>(snapDivisions);
    return juce::jlimit (0.0f, 1.0f, std::round (norm / step) * step);
}

void WaveformTimelineComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (Palette::bgPanelDeep);
    g.fillRoundedRectangle (bounds, 8.0f);

    // Ruler bar
    auto ruler = bounds.withHeight (24.0f);
    g.setColour (juce::Colour (0xFF141B2E));
    g.fillRoundedRectangle (ruler, 6.0f);

    const int gridCols = (snapDivisions > 0) ? snapDivisions : 16;
    for (int i = 0; i <= gridCols; ++i)
    {
        float norm = static_cast<float>(i) / static_cast<float>(gridCols);
        float x = normToX (norm);
        bool major = (i % 4 == 0);
        g.setColour (major ? Palette::borderMetal.brighter (0.15f) : Palette::borderMetal.withAlpha (0.35f));
        g.drawVerticalLine (static_cast<int>(x), major ? 4.0f : 24.0f, bounds.getBottom() - 6.0f);
        if (major && i < gridCols)
        {
            g.setColour (Palette::textMuted);
            g.setFont (juce::Font (juce::FontOptions (11.0f).withStyle ("Bold")));
            g.drawText (juce::String (i / 4 + 1), static_cast<int>(x) + 4, 4, 24, 16, juce::Justification::left);
        }
    }

    // Center stereo divider
    float waveTop = 28.0f;
    float waveBot = bounds.getBottom() - 10.0f;
    float midY = 0.5f * (waveTop + waveBot);
    float midL = 0.5f * (waveTop + midY);
    float midR = 0.5f * (midY + waveBot);
    float chAmp = (midY - waveTop) * 0.44f;

    g.setColour (Palette::borderMetal.withAlpha (0.4f));
    g.drawHorizontalLine (static_cast<int>(midY), 8.0f, bounds.getRight() - 8.0f);

    // Draw captured stereo waveform
    int capLen = engine.getCapturedLengthSamples();
    if (capLen > 0)
    {
        int numPts = juce::jlimit (64, 600, getWidth() - 16);
        engine.copyWaveformOverview (minL, maxL, minR, maxR, numPts);

        for (int i = 0; i < numPts; ++i)
        {
            float x = 8.0f + (static_cast<float>(i) / static_cast<float>(numPts)) * static_cast<float>(getWidth() - 16);
            float yL1 = midL - maxL[static_cast<size_t>(i)] * chAmp;
            float yL2 = midL - minL[static_cast<size_t>(i)] * chAmp;
            float yR1 = midR - maxR[static_cast<size_t>(i)] * chAmp;
            float yR2 = midR - minR[static_cast<size_t>(i)] * chAmp;

            g.setColour (juce::Colour (0xFF5A7CA8).withAlpha (0.72f));
            g.drawVerticalLine (static_cast<int>(x), juce::jmin (yL1, yL2), juce::jmax (yL1, yL2) + 1.0f);
            g.drawVerticalLine (static_cast<int>(x), juce::jmin (yR1, yR2), juce::jmax (yR1, yR2) + 1.0f);
        }
    }
    else
    {
        g.setColour (Palette::textMuted.withAlpha (0.7f));
        g.setFont (juce::Font (juce::FontOptions (15.0f).withStyle ("Bold")));
        g.drawText ("PRESIONA [CAPTURE] PARA GRABAR AUDIO DE REAPER — O ACTIVA [LIVE] PARA PROCESAR EN TIEMPO REAL",
                    bounds.reduced (20.0f), juce::Justification::centred);
    }

    // Draw painted effect blocks
    auto blocks = engine.getBlocksSnapshot();
    int selId = engine.selectedBlockId.load();

    for (const auto& b : blocks)
    {
        float x1 = normToX (b.startNorm);
        float x2 = normToX (b.endNorm);
        auto rect = juce::Rectangle<float> (x1, waveTop + 2.0f, juce::jmax (10.0f, x2 - x1), waveBot - waveTop - 4.0f);
        auto col = getEffectColour (b.type);
        bool isSel = (b.id == selId);

        g.setColour (col.withAlpha (isSel ? 0.28f : 0.17f));
        g.fillRoundedRectangle (rect, 5.0f);

        // Top tag header
        auto headerRect = rect.withHeight (20.0f);
        g.setColour (col.withAlpha (isSel ? 0.92f : 0.72f));
        g.fillRoundedRectangle (headerRect, 4.0f);

        g.setColour (juce::Colour (0xFF0A0D18));
        g.setFont (juce::Font (juce::FontOptions (11.5f).withStyle ("Bold")));
        g.drawText (getEffectDescriptor (b.type).name, headerRect.reduced (5.0f, 1.0f),
                    juce::Justification::centredLeft, true);

        g.setColour (col.withAlpha (isSel ? 1.0f : 0.78f));
        g.drawRoundedRectangle (rect, 5.0f, isSel ? 2.2f : 1.3f);

        // Selection corner brackets
        if (isSel)
        {
            g.setColour (juce::Colours::white);
            float c = 9.0f;
            auto r = rect.expanded (2.0f);
            g.drawLine (r.getX(), r.getY(), r.getX() + c, r.getY(), 2.2f);
            g.drawLine (r.getX(), r.getY(), r.getX(), r.getY() + c, 2.2f);
            g.drawLine (r.getRight(), r.getY(), r.getRight() - c, r.getY(), 2.2f);
            g.drawLine (r.getRight(), r.getY(), r.getRight(), r.getY() + c, 2.2f);
            g.drawLine (r.getX(), r.getBottom(), r.getX() + c, r.getBottom(), 2.2f);
            g.drawLine (r.getX(), r.getBottom(), r.getX(), r.getBottom() - c, 2.2f);
            g.drawLine (r.getRight(), r.getBottom(), r.getRight() - c, r.getBottom(), 2.2f);
            g.drawLine (r.getRight(), r.getBottom(), r.getRight(), r.getBottom() - c, 2.2f);
        }
    }

    // Active drag-painting preview
    if (isPaintingBlock)
    {
        float x1 = normToX (juce::jmin (paintStartNorm, paintEndNorm));
        float x2 = normToX (juce::jmax (paintStartNorm, paintEndNorm));
        auto rect = juce::Rectangle<float> (x1, waveTop + 2.0f, juce::jmax (6.0f, x2 - x1), waveBot - waveTop - 4.0f);
        auto col = getEffectColour (brushEffect);
        g.setColour (col.withAlpha (0.28f));
        g.fillRoundedRectangle (rect, 5.0f);
        g.setColour (col);
        g.drawRoundedRectangle (rect, 5.0f, 2.0f);
    }

    // Drawable Volume Automation Curve (always visible; bright & interactive in VOL mode)
    auto volNodes = engine.getVolumeNodesSnapshot();
    if (! volNodes.empty())
    {
        bool volActive = (currentTool == TimelineTool::Volume);
        juce::Path volPath;
        const int curveSteps = 120;
        for (int i = 0; i <= curveSteps; ++i)
        {
            float t = static_cast<float>(i) / static_cast<float>(curveSteps);
            float db = CyberPainterEngine::evaluateVolumeDb (volNodes, t);
            float px = normToX (t);
            float py = dbToY (db);
            if (i == 0) volPath.startNewSubPath (px, py);
            else        volPath.lineTo (px, py);
        }

        if (volActive)
        {
            g.setColour (Palette::neonCyan.withAlpha (0.28f));
            g.strokePath (volPath, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour (Palette::neonCyan.withAlpha (volActive ? 0.95f : 0.55f));
        g.strokePath (volPath, juce::PathStrokeType (volActive ? 2.6f : 1.6f));

        for (size_t i = 0; i < volNodes.size(); ++i)
        {
            float nx = normToX (volNodes[i].timeNorm);
            float ny = dbToY (volNodes[i].gainDb);
            float r = volActive ? 5.5f : 3.5f;
            g.setColour (Palette::bgDark);
            g.fillEllipse (nx - r, ny - r, r * 2.0f, r * 2.0f);
            g.setColour (volActive ? juce::Colours::white : Palette::neonCyan.withAlpha (0.8f));
            g.drawEllipse (nx - r, ny - r, r * 2.0f, r * 2.0f, volActive ? 2.0f : 1.3f);
        }
    }

    // Playhead
    float phX = normToX (engine.getPlayheadNorm());
    g.setColour (juce::Colours::white.withAlpha (0.22f));
    g.fillRect (phX - 3.0f, 24.0f, 6.0f, bounds.getHeight() - 28.0f);
    g.setColour (juce::Colours::white);
    g.drawVerticalLine (static_cast<int>(phX), 16.0f, bounds.getBottom() - 4.0f);
    g.fillRoundedRectangle (phX - 5.0f, 12.0f, 10.0f, 10.0f, 2.0f);

    // Outer metallic border
    g.setColour (Palette::borderMetal);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 8.0f, 1.4f);
}

void WaveformTimelineComponent::mouseDown (const juce::MouseEvent& e)
{
    auto pos = e.position;
    float normX = xToNorm (pos.x);

    // Clicking on the top ruler moves playhead
    if (pos.y < 24.0f)
    {
        engine.setPlayheadNorm (normX);
        repaint();
        return;
    }

    // Volume automation editing
    if (currentTool == TimelineTool::Volume)
    {
        workingVolNodes = engine.getVolumeNodesSnapshot();
        int hitIdx = -1;
        for (size_t i = 0; i < workingVolNodes.size(); ++i)
        {
            float nx = normToX (workingVolNodes[i].timeNorm);
            float ny = dbToY (workingVolNodes[i].gainDb);
            if (pos.getDistanceFrom ({ nx, ny }) <= 12.0f)
            {
                hitIdx = static_cast<int>(i);
                break;
            }
        }

        if (e.mods.isRightButtonDown())
        {
            if (hitIdx > 0 && hitIdx < static_cast<int>(workingVolNodes.size()) - 1)
            {
                workingVolNodes.erase (workingVolNodes.begin() + hitIdx);
                engine.setVolumeNodes (workingVolNodes);
                repaint();
            }
            return;
        }

        if (hitIdx >= 0)
        {
            draggingVolNodeIdx = hitIdx;
        }
        else
        {
            VolumeNode n { normX, yToDb (pos.y) };
            workingVolNodes.push_back (n);
            std::sort (workingVolNodes.begin(), workingVolNodes.end(),
                       [] (const VolumeNode& a, const VolumeNode& b) { return a.timeNorm < b.timeNorm; });
            engine.setVolumeNodes (workingVolNodes);
            // Find inserted index
            for (size_t i = 0; i < workingVolNodes.size(); ++i)
                if (std::abs (workingVolNodes[i].timeNorm - n.timeNorm) < 1e-4f)
                    draggingVolNodeIdx = static_cast<int>(i);
            repaint();
        }
        return;
    }

    // Hit-test existing blocks (top-most first)
    auto blocks = engine.getBlocksSnapshot();
    int hitBlockId = -1;
    EffectBlock hitBlock;
    for (auto it = blocks.rbegin(); it != blocks.rend(); ++it)
    {
        if (normX >= it->startNorm && normX <= it->endNorm)
        {
            hitBlockId = it->id;
            hitBlock = *it;
            break;
        }
    }

    // Right-click or Erase tool deletes block
    if (hitBlockId >= 0 && (e.mods.isRightButtonDown() || currentTool == TimelineTool::Erase))
    {
        engine.removeBlock (hitBlockId);
        if (onSelectionChanged) onSelectionChanged();
        repaint();
        return;
    }

    // Select / Resize / Move existing block
    if (hitBlockId >= 0)
    {
        engine.selectedBlockId.store (hitBlockId);
        draggingBlockId = hitBlockId;
        dragOriginalBlock = hitBlock;

        float x1 = normToX (hitBlock.startNorm);
        float x2 = normToX (hitBlock.endNorm);
        if (std::abs (pos.x - x1) < 10.0f)      dragEdgeMode = 1;
        else if (std::abs (pos.x - x2) < 10.0f) dragEdgeMode = 2;
        else                                    dragEdgeMode = 0;
        dragOffsetNorm = normX - hitBlock.startNorm;

        if (onSelectionChanged) onSelectionChanged();
        repaint();
        return;
    }

    // Draw new block on empty space
    if (currentTool == TimelineTool::Draw)
    {
        isPaintingBlock = true;
        paintStartNorm = applySnap (normX);
        paintEndNorm = paintStartNorm;
        repaint();
    }
}

void WaveformTimelineComponent::mouseDrag (const juce::MouseEvent& e)
{
    float normX = xToNorm (e.position.x);

    if (e.position.y < 24.0f && ! isPaintingBlock && draggingBlockId < 0 && draggingVolNodeIdx < 0)
    {
        engine.setPlayheadNorm (normX);
        repaint();
        return;
    }

    if (draggingVolNodeIdx >= 0 && draggingVolNodeIdx < static_cast<int>(workingVolNodes.size()))
    {
        if (draggingVolNodeIdx == 0)
            workingVolNodes[0].timeNorm = 0.0f;
        else if (draggingVolNodeIdx == static_cast<int>(workingVolNodes.size()) - 1)
            workingVolNodes.back().timeNorm = 1.0f;
        else
            workingVolNodes[static_cast<size_t>(draggingVolNodeIdx)].timeNorm = juce::jlimit (0.01f, 0.99f, normX);

        workingVolNodes[static_cast<size_t>(draggingVolNodeIdx)].gainDb = yToDb (e.position.y);
        engine.setVolumeNodes (workingVolNodes);
        repaint();
        return;
    }

    if (isPaintingBlock)
    {
        paintEndNorm = applySnap (normX);
        repaint();
        return;
    }

    if (draggingBlockId >= 0)
    {
        EffectBlock updated = dragOriginalBlock;
        float snapped = applySnap (normX);

        if (dragEdgeMode == 1)
            updated.startNorm = juce::jlimit (0.0f, updated.endNorm - 0.02f, snapped);
        else if (dragEdgeMode == 2)
            updated.endNorm = juce::jlimit (updated.startNorm + 0.02f, 1.0f, snapped);
        else
        {
            float len = dragOriginalBlock.endNorm - dragOriginalBlock.startNorm;
            float newStart = applySnap (normX - dragOffsetNorm);
            newStart = juce::jlimit (0.0f, 1.0f - len, newStart);
            updated.startNorm = newStart;
            updated.endNorm   = newStart + len;
        }
        engine.updateBlock (updated);
        repaint();
    }
}

void WaveformTimelineComponent::mouseUp (const juce::MouseEvent&)
{
    if (isPaintingBlock)
    {
        isPaintingBlock = false;
        float s = juce::jmin (paintStartNorm, paintEndNorm);
        float e = juce::jmax (paintStartNorm, paintEndNorm);
        if (e - s < 0.02f)
            e = juce::jmin (1.0f, s + 0.08f);

        EffectBlock newBlk = engine.getDefaultParamsForEffect (brushEffect);
        newBlk.type = brushEffect;
        newBlk.startNorm = s;
        newBlk.endNorm = e;
        engine.addBlock (newBlk);
        if (onSelectionChanged) onSelectionChanged();
    }

    draggingBlockId = -1;
    draggingVolNodeIdx = -1;
    repaint();
}

// ==============================================================================
// EffectPadButton
// ==============================================================================
EffectPadButton::EffectPadButton (EffectType type) : fxType (type)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void EffectPadButton::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (2.0f);
    auto col = getEffectColour (fxType);
    const auto& desc = getEffectDescriptor (fxType);

    if (selected)
    {
        g.setColour (col.withAlpha (0.24f));
        g.fillRoundedRectangle (b.expanded (1.5f), 8.0f);
    }

    g.setColour (selected ? col.withAlpha (0.22f) : (hovered ? Palette::bgPanel.brighter (0.14f) : Palette::bgPanel));
    g.fillRoundedRectangle (b, 7.0f);

    g.setColour (selected ? col : col.withAlpha (hovered ? 0.85f : 0.45f));
    g.drawRoundedRectangle (b, 7.0f, selected ? 2.2f : 1.2f);

    // Left neon icon dot/wave
    auto iconArea = b.removeFromLeft (28.0f).reduced (7.0f);
    g.setColour (col);
    g.drawEllipse (iconArea, 1.8f);
    g.fillEllipse (iconArea.reduced (4.0f));

    // Right count badge
    auto badgeArea = b.removeFromRight (26.0f).reduced (4.0f, 8.0f);
    g.setColour (Palette::bgPanelDeep);
    g.fillRoundedRectangle (badgeArea, 4.0f);
    g.setColour (count > 0 ? col : Palette::textMuted.withAlpha (0.6f));
    g.setFont (juce::Font (juce::FontOptions (11.0f).withStyle ("Bold")));
    g.drawText (juce::String (count), badgeArea, juce::Justification::centred);

    // Name
    g.setColour (selected ? juce::Colours::white : Palette::textPrimary);
    g.setFont (juce::Font (juce::FontOptions (12.5f).withStyle ("Bold")));
    g.drawText (desc.name, b.reduced (2.0f, 0.0f), juce::Justification::centredLeft);
}

void EffectPadButton::mouseDown (const juce::MouseEvent&)
{
    if (onClick) onClick (fxType);
}

// ==============================================================================
// ContextualGraphComponent
// ==============================================================================
void ContextualGraphComponent::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (2.0f);
    auto col = getEffectColour (block.type);

    g.setColour (Palette::bgPanelDeep);
    g.fillRoundedRectangle (b, 7.0f);

    // Grid lines
    g.setColour (Palette::borderMetal.withAlpha (0.35f));
    for (int i = 1; i < 8; ++i)
        g.drawVerticalLine (static_cast<int>(b.getX() + b.getWidth() * (static_cast<float>(i) / 8.0f)), b.getY() + 4.0f, b.getBottom() - 4.0f);
    for (int j = 1; j < 4; ++j)
        g.drawHorizontalLine (static_cast<int>(b.getY() + b.getHeight() * (static_cast<float>(j) / 4.0f)), b.getX() + 4.0f, b.getRight() - 4.0f);

    auto area = b.reduced (14.0f, 14.0f);

    if (block.type == EffectType::Harmony)
    {
        // Musical interval visualizer (-12, -7, -3, UNISON, +3rd, +5th, +7th, +12th)
        const char* labels[8] = { "-12", "-7", "-3", "ROOT", "+3rd", "+5th", "+7th", "+12th" };
        int numVoices = (block.param1 < 0.33f) ? 1 : (block.param1 < 0.66f) ? 2 : 3;
        bool active[8] = { false, false, false, true, true, numVoices >= 2, false, false };
        if (numVoices >= 3)
        {
            if (block.param2 < 0.33f) active[0] = true;
            else if (block.param2 < 0.66f) active[7] = true;
            else active[6] = true;
        }

        juce::Path line;
        bool started = false;
        for (int i = 0; i < 8; ++i)
        {
            float px = area.getX() + (static_cast<float>(i) / 7.0f) * area.getWidth();
            float py = active[i] ? (area.getY() + area.getHeight() * (i == 3 ? 0.32f : 0.44f))
                                 : (area.getBottom() - 18.0f);

            if (! started) { line.startNewSubPath (px, py); started = true; }
            else line.lineTo (px, py);

            if (active[i])
            {
                g.setColour (col.withAlpha (0.28f));
                g.fillRoundedRectangle (px - 6.0f, py, 12.0f, area.getBottom() - 16.0f - py, 4.0f);
                g.setColour (col);
                g.fillEllipse (px - 5.0f, py - 5.0f, 10.0f, 10.0f);
            }
            else
            {
                g.setColour (Palette::borderMetal);
                g.fillEllipse (px - 3.5f, py - 3.5f, 7.0f, 7.0f);
            }

            g.setColour (active[i] ? Palette::textPrimary : Palette::textMuted);
            g.setFont (juce::Font (juce::FontOptions (10.0f).withStyle ("Bold")));
            g.drawText (labels[i], static_cast<int>(px - 20.0f), static_cast<int>(area.getBottom() - 12.0f), 40, 14, juce::Justification::centred);
        }
        g.setColour (col.withAlpha (0.85f));
        g.strokePath (line, juce::PathStrokeType (2.0f));
    }
    else
    {
        juce::Path p;
        const int steps = 80;
        for (int i = 0; i <= steps; ++i)
        {
            float t = static_cast<float>(i) / static_cast<float>(steps);
            float yNorm = 0.5f;

            if (block.type == EffectType::Tape)
            {
                float curve = 0.5f + block.param1 * 2.5f;
                float dur = juce::jlimit (0.15f, 1.0f, block.param2 + 0.2f);
                float u = juce::jlimit (0.0f, 1.0f, t / dur);
                yNorm = (block.mode == 0) ? std::pow (1.0f - u, curve)
                      : (block.mode == 1) ? std::pow (u, curve)
                                          : 0.5f + 0.35f * std::sin (t * 18.0f * (0.5f + block.param1));
            }
            else if (block.type == EffectType::Swell)
            {
                float exp = (block.mode == 0) ? (1.0f + block.param1 * 3.5f) : (block.mode == 1 ? 1.0f : 0.4f);
                yNorm = 1.0f - block.param2 * (1.0f - std::pow (t, exp));
            }
            else if (block.type == EffectType::Pan)
            {
                if (block.mode == 0)      yNorm = 0.5f + 0.45f * block.param2 * std::sin (t * juce::MathConstants<float>::twoPi * (1.0f + block.param1 * 4.0f));
                else if (block.mode == 1) yNorm = 0.5f + (block.param1 - 0.5f) * block.param2;
                else                      yNorm = 0.5f + (t - 0.5f) * block.param2;
            }
            else if (block.type == EffectType::Gate || block.type == EffectType::Stutter)
            {
                float cyc = std::fmod (t * (2.0f + block.param1 * 6.0f), 1.0f);
                float duty = 0.2f + block.param2 * 0.65f;
                yNorm = (cyc < duty) ? 0.85f : 0.12f;
            }
            else if (block.type == EffectType::Filter || block.type == EffectType::Phone)
            {
                float c = (block.type == EffectType::Phone) ? 0.45f : block.param1;
                float dist = std::abs (t - c);
                float peak = std::exp (-dist * dist * 35.0f) * block.param2 * 0.45f;
                if (block.mode == 0 && block.type == EffectType::Filter)
                    yNorm = (t < c ? 0.65f : 0.65f * std::exp (-(t - c) * 7.0f)) + peak;
                else if (block.mode == 1 && block.type == EffectType::Filter)
                    yNorm = (t > c ? 0.65f : 0.65f * std::exp (-(c - t) * 7.0f)) + peak;
                else
                    yNorm = 0.15f + 0.7f * std::exp (-dist * dist * 18.0f);
            }
            else
            {
                float freq = 2.0f + block.param1 * 6.0f;
                float decay = std::exp (-t * (1.2f + (1.0f - block.param2) * 2.5f));
                yNorm = 0.5f + 0.42f * decay * std::sin (t * juce::MathConstants<float>::twoPi * freq);
            }

            float px = area.getX() + t * area.getWidth();
            float py = area.getBottom() - juce::jlimit (0.0f, 1.0f, yNorm) * area.getHeight();
            if (i == 0) p.startNewSubPath (px, py);
            else        p.lineTo (px, py);
        }

        g.setColour (col.withAlpha (0.22f));
        g.strokePath (p, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (col);
        g.strokePath (p, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    g.setColour (Palette::borderMetal);
    g.drawRoundedRectangle (b, 7.0f, 1.2f);
}

// ==============================================================================
// DragExportButton
// ==============================================================================
DragExportButton::DragExportButton (const juce::String& labelText, bool fxOnlyMode)
    : text (labelText), fxOnly (fxOnlyMode)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void DragExportButton::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    auto accent = fxOnly ? Palette::neonPurple : Palette::neonCyan;
    g.setColour (hovered ? accent.withAlpha (0.24f) : Palette::bgPanel);
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (hovered ? accent : accent.withAlpha (0.65f));
    g.drawRoundedRectangle (b, 6.0f, 1.4f);

    g.setColour (Palette::textPrimary);
    g.setFont (juce::Font (juce::FontOptions (11.5f).withStyle ("Bold")));
    g.drawText (text, b, juce::Justification::centred);
}

void DragExportButton::mouseDown (const juce::MouseEvent& e)
{
    dragStartPos = e.getPosition();
    dragStarted = false;
}

void DragExportButton::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragStarted && e.getPosition().getDistanceFrom (dragStartPos) > 6)
    {
        dragStarted = true;
        if (onRequestRender)
        {
            auto wavFile = onRequestRender (fxOnly);
            if (wavFile.existsAsFile())
            {
                juce::StringArray files;
                files.add (wavFile.getFullPathName());
                juce::DragAndDropContainer::performExternalDragDropOfFiles (files, false, this);
            }
        }
    }
}

} // namespace cyber

// ==============================================================================
// Main Plugin Editor
// ==============================================================================
CyberPainterAudioProcessorEditor::CyberPainterAudioProcessorEditor (CyberPainterAudioProcessor& p)
    : AudioProcessorEditor (&p),
      processorRef (p),
      timeline (p.getEngine())
{
    setLookAndFeel (&lookAndFeel);



    // Header: Presets
    addAndMakeVisible (prevPresetBtn);
    addAndMakeVisible (presetBox);
    addAndMakeVisible (nextPresetBtn);
    addAndMakeVisible (savePresetBtn);
    addAndMakeVisible (loadPresetBtn);

    auto& pm = processorRef.getPresetManager();
    for (int i = 0; i < pm.getNumFactoryPresets(); ++i)
        presetBox.addItem (pm.getFactoryPresetName (i), i + 1);
    presetBox.setSelectedId (pm.getCurrentPresetIndex() + 1, juce::dontSendNotification);

    presetBox.onChange = [this]
    {
        int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0)
        {
            processorRef.getPresetManager().loadFactoryPreset (idx);
            syncContextualPanelFromEngine();
            timeline.repaint();
        }
    };
    prevPresetBtn.onClick = [this]
    {
        int n = processorRef.getPresetManager().getNumFactoryPresets();
        int next = (processorRef.getPresetManager().getCurrentPresetIndex() - 1 + n) % n;
        presetBox.setSelectedId (next + 1, juce::sendNotificationSync);
    };
    nextPresetBtn.onClick = [this]
    {
        int n = processorRef.getPresetManager().getNumFactoryPresets();
        int next = (processorRef.getPresetManager().getCurrentPresetIndex() + 1) % n;
        presetBox.setSelectedId (next + 1, juce::sendNotificationSync);
    };
    savePresetBtn.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser> ("Guardar Preset CYBER PAINTER",
                                                           juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                                                           "*.xml");
        fileChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc)
                                  {
                                      auto f = fc.getResult();
                                      if (f != juce::File())
                                          processorRef.getPresetManager().savePresetToFile (f.withFileExtension (".xml"));
                                  });
    };
    loadPresetBtn.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser> ("Cargar Preset CYBER PAINTER",
                                                           juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                                                           "*.xml");
        fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc)
                                  {
                                      auto f = fc.getResult();
                                      if (f.existsAsFile())
                                      {
                                          processorRef.getPresetManager().loadPresetFromFile (f);
                                          syncContextualPanelFromEngine();
                                          timeline.repaint();
                                      }
                                  });
    };

    // Header: Snap & BPM
    snapBox.addItemList ({ "FREE", "1/4", "1/8", "1/16" }, 1);
    addAndMakeVisible (snapBox);
    snapAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processorRef.getAPVTS(), "snapMode", snapBox);
    snapBox.onChange = [this]
    {
        int id = snapBox.getSelectedId();
        timeline.setSnapDivisions (id == 1 ? 0 : (id == 2 ? 4 : (id == 3 ? 8 : 16)));
    };
    timeline.setSnapDivisions (16);

    bpmLabel.setJustificationType (juce::Justification::centred);
    bpmLabel.setFont (juce::Font (juce::FontOptions (12.0f).withStyle ("Bold")));
    bpmLabel.setColour (juce::Label::textColourId, cyber::Palette::neonCyan);
    addAndMakeVisible (bpmLabel);

    // Header: Meters & I/O Gain
    addAndMakeVisible (meterIn);
    addAndMakeVisible (meterOut);

    auto setupSmallKnob = [this] (juce::Slider& s, juce::Colour col)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setColour (juce::Slider::rotarySliderFillColourId, col);
        addAndMakeVisible (s);
    };
    setupSmallKnob (inGainSlider, cyber::Palette::neonCyan);
    setupSmallKnob (outGainSlider, cyber::Palette::neonPurple);
    inGainAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processorRef.getAPVTS(), "inGain", inGainSlider);
    outGainAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processorRef.getAPVTS(), "outGain", outGainSlider);

    // Timeline & vertical tool buttons
    addAndMakeVisible (timeline);
    timeline.onSelectionChanged = [this] { syncContextualPanelFromEngine(); };

    for (auto* btn : { &toolVolBtn, &toolDrawBtn, &toolSelectBtn, &toolEraseBtn, &toolClearBtn })
        addAndMakeVisible (*btn);

    toolVolBtn.onClick    = [this] { timeline.setActiveTool (cyber::TimelineTool::Volume); updateToolButtonStates(); };
    toolDrawBtn.onClick   = [this] { timeline.setActiveTool (cyber::TimelineTool::Draw);   updateToolButtonStates(); };
    toolSelectBtn.onClick = [this] { timeline.setActiveTool (cyber::TimelineTool::Select); updateToolButtonStates(); };
    toolEraseBtn.onClick  = [this] { timeline.setActiveTool (cyber::TimelineTool::Erase);  updateToolButtonStates(); };
    toolClearBtn.onClick  = [this]
    {
        processorRef.getEngine().clearAllBlocks();
        processorRef.getEngine().resetVolumeNodes();
        syncContextualPanelFromEngine();
        timeline.repaint();
    };
    updateToolButtonStates();

    // Transport bar
    for (auto* btn : { &captureBtn, &newTakeBtn, &playBtn, &originalBtn, &liveBtn })
        addAndMakeVisible (*btn);

    captureBtn.setColour (juce::TextButton::buttonOnColourId, cyber::Palette::neonMagenta.withAlpha (0.55f));
    playBtn.setColour (juce::TextButton::buttonOnColourId, cyber::Palette::neonCyan.withAlpha (0.45f));
    liveBtn.setColour (juce::TextButton::buttonOnColourId, cyber::Palette::neonPurple.withAlpha (0.45f));
    originalBtn.setClickingTogglesState (true);
    originalAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processorRef.getAPVTS(), "originalBypass", originalBtn);

    captureBtn.onClick = [this]
    {
        auto& eng = processorRef.getEngine();
        if (eng.getTransportMode() == cyber::TransportMode::Capture)
            eng.setTransportMode (cyber::TransportMode::Idle);
        else
            eng.setTransportMode (cyber::TransportMode::Capture);
        updateTransportButtonStates();
    };
    newTakeBtn.onClick = [this]
    {
        processorRef.getEngine().startNewTake();
        updateTransportButtonStates();
    };
    playBtn.onClick = [this]
    {
        auto& eng = processorRef.getEngine();
        if (eng.getTransportMode() == cyber::TransportMode::Play)
            eng.setTransportMode (cyber::TransportMode::Idle);
        else
            eng.setTransportMode (cyber::TransportMode::Play);
        updateTransportButtonStates();
    };
    liveBtn.onClick = [this]
    {
        auto& eng = processorRef.getEngine();
        if (eng.getTransportMode() == cyber::TransportMode::Live)
            eng.setTransportMode (cyber::TransportMode::Idle);
        else
            eng.setTransportMode (cyber::TransportMode::Live);
        updateTransportButtonStates();
    };

    addAndMakeVisible (dragToDawBtn);
    addAndMakeVisible (dragFxBtn);
    auto renderCb = [this] (bool fxOnly)
    {
        float sm = processorRef.getAPVTS().getRawParameterValue ("smoothMs")->load();
        float og = processorRef.getAPVTS().getRawParameterValue ("outGain")->load();
        return processorRef.getEngine().renderToTempWav (fxOnly, sm, processorRef.getLastKnownBpm(), og);
    };
    dragToDawBtn.onRequestRender = renderCb;
    dragFxBtn.onRequestRender    = renderCb;

    bufferStatusLabel.setJustificationType (juce::Justification::centredRight);
    bufferStatusLabel.setFont (juce::Font (juce::FontOptions (11.5f).withStyle ("Bold")));
    bufferStatusLabel.setColour (juce::Label::textColourId, cyber::Palette::textMuted);
    addAndMakeVisible (bufferStatusLabel);

    // 14 Effect Pads (2 rows of 7)
    for (int i = 0; i < cyber::kNumEffects; ++i)
    {
        auto pad = std::make_unique<cyber::EffectPadButton> (static_cast<cyber::EffectType>(i));
        pad->onClick = [this] (cyber::EffectType t) { selectEffectPad (t); };
        addAndMakeVisible (*pad);
        effectPads.push_back (std::move (pad));
    }

    // Bottom Contextual Editor Panel
    ctxTitleLabel.setFont (juce::Font (juce::FontOptions (20.0f).withStyle ("Bold")));
    ctxSubtitleLabel.setFont (juce::Font (juce::FontOptions (11.5f).withStyle ("Bold")));
    ctxSubtitleLabel.setColour (juce::Label::textColourId, cyber::Palette::textMuted);
    addAndMakeVisible (ctxTitleLabel);
    addAndMakeVisible (ctxSubtitleLabel);

    addAndMakeVisible (ctxModeBox);
    addAndMakeVisible (ctxKeyBox);
    ctxKeyBox.addItemList ({ "KEY: C", "KEY: C#", "KEY: D", "KEY: D#", "KEY: E", "KEY: F",
                             "KEY: F#", "KEY: G", "KEY: G#", "KEY: A", "KEY: A#", "KEY: B" }, 1);
    ctxModeBox.onChange = [this] { applyContextualPanelToEngine(); };
    ctxKeyBox.onChange  = [this] { applyContextualPanelToEngine(); };

    addAndMakeVisible (ctxGraph);

    auto setupCtxKnob = [this] (juce::Slider& s, juce::Label& nameLbl, juce::Label& valLbl,
                                double minV, double maxV, double defV)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setRange (minV, maxV, 0.01);
        s.setValue (defV, juce::dontSendNotification);
        s.onValueChange = [this] { applyContextualPanelToEngine(); };
        addAndMakeVisible (s);

        nameLbl.setJustificationType (juce::Justification::centred);
        nameLbl.setFont (juce::Font (juce::FontOptions (11.5f).withStyle ("Bold")));
        nameLbl.setColour (juce::Label::textColourId, cyber::Palette::textMuted);
        addAndMakeVisible (nameLbl);

        valLbl.setJustificationType (juce::Justification::centred);
        valLbl.setFont (juce::Font (juce::FontOptions (11.5f).withStyle ("Bold")));
        valLbl.setColour (juce::Label::textColourId, cyber::Palette::textPrimary);
        addAndMakeVisible (valLbl);
    };

    setupCtxKnob (ctxParam1Slider, ctxParam1Name, ctxParam1Val, 0.0, 1.0, 0.5);
    setupCtxKnob (ctxParam2Slider, ctxParam2Name, ctxParam2Val, 0.0, 1.0, 0.5);
    setupCtxKnob (ctxMixSlider,    ctxMixName,    ctxMixVal,    0.0, 1.0, 1.0);
    setupCtxKnob (ctxLevelSlider,  ctxLevelName,  ctxLevelVal, -18.0, 12.0, 0.0);
    ctxMixName.setText ("MIX", juce::dontSendNotification);
    ctxLevelName.setText ("LEVEL", juce::dontSendNotification);

    smoothSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    smoothSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 20);
    smoothSlider.setTextValueSuffix (" ms");
    addAndMakeVisible (smoothSlider);
    smoothAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processorRef.getAPVTS(), "smoothMs", smoothSlider);

    smoothLabel.setText ("SMOOTH", juce::dontSendNotification);
    smoothLabel.setFont (juce::Font (juce::FontOptions (10.5f).withStyle ("Bold")));
    smoothLabel.setColour (juce::Label::textColourId, cyber::Palette::textMuted);
    addAndMakeVisible (smoothLabel);

    addAndMakeVisible (quickExportBtn);
    quickExportBtn.onClick = [this] { triggerExportToDaw (false, true); };

    syncContextualPanelFromEngine();
    updateTransportButtonStates();

    // Generous default size for comfortable drawing in REAPER + resizable
    // (Must be called AFTER all child components including effectPads are created!)
    setResizable (true, true);
    setResizeLimits (1060, 640, 1920, 1150);
    setSize (1280, 760);

    startTimerHz (30);
}

CyberPainterAudioProcessorEditor::~CyberPainterAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void CyberPainterAudioProcessorEditor::selectEffectPad (cyber::EffectType type)
{
    timeline.setBrushEffect (type);
    processorRef.getEngine().setLiveEffectType (type);

    // If a painted block of another type is selected, deselect so user can inspect/edit defaults or paint new
    cyber::EffectBlock cur;
    int selId = processorRef.getEngine().selectedBlockId.load();
    if (selId >= 0 && processorRef.getEngine().getBlockById (selId, cur))
    {
        if (cur.type != type)
            processorRef.getEngine().selectedBlockId.store (-1);
    }

    syncContextualPanelFromEngine();
    timeline.repaint();
}

void CyberPainterAudioProcessorEditor::syncContextualPanelFromEngine()
{
    isUpdatingContextUI = true;

    auto& eng = processorRef.getEngine();
    cyber::EffectBlock activeBlk;
    int selId = eng.selectedBlockId.load();
    bool hasSelectedBlock = (selId >= 0 && eng.getBlockById (selId, activeBlk));

    if (! hasSelectedBlock)
        activeBlk = eng.getDefaultParamsForEffect (eng.getLiveEffectType());

    const auto& desc = cyber::getEffectDescriptor (activeBlk.type);
    auto col = cyber::getEffectColour (activeBlk.type);

    ctxTitleLabel.setText (desc.name, juce::dontSendNotification);
    ctxTitleLabel.setColour (juce::Label::textColourId, col);
    ctxSubtitleLabel.setText (hasSelectedBlock ? (juce::String (desc.subtitle) + "  •  BLOQUE ACTIVO")
                                               : (juce::String (desc.subtitle) + "  •  MODO PINCEL / LIVE"),
                              juce::dontSendNotification);

    ctxModeBox.clear (juce::dontSendNotification);
    ctxModeBox.addItem (juce::String (desc.modeLabel) + ": " + desc.modeOptionA, 1);
    ctxModeBox.addItem (juce::String (desc.modeLabel) + ": " + desc.modeOptionB, 2);
    ctxModeBox.addItem (juce::String (desc.modeLabel) + ": " + desc.modeOptionC, 3);
    ctxModeBox.setSelectedId (juce::jlimit (1, 3, activeBlk.mode + 1), juce::dontSendNotification);

    ctxKeyBox.setVisible (activeBlk.type == cyber::EffectType::Harmony);
    ctxKeyBox.setSelectedId (juce::jlimit (1, 12, activeBlk.keyRoot + 1), juce::dontSendNotification);

    ctxParam1Name.setText (desc.param1Name, juce::dontSendNotification);
    ctxParam2Name.setText (desc.param2Name, juce::dontSendNotification);

    for (auto* s : { &ctxParam1Slider, &ctxParam2Slider, &ctxMixSlider, &ctxLevelSlider })
        s->setColour (juce::Slider::rotarySliderFillColourId, col);

    ctxParam1Slider.setValue (activeBlk.param1, juce::dontSendNotification);
    ctxParam2Slider.setValue (activeBlk.param2, juce::dontSendNotification);
    ctxMixSlider.setValue    (activeBlk.mix,    juce::dontSendNotification);
    ctxLevelSlider.setValue  (activeBlk.levelDb, juce::dontSendNotification);

    ctxParam1Val.setText (juce::String (static_cast<int>(activeBlk.param1 * 100.0f)) + "%", juce::dontSendNotification);
    ctxParam2Val.setText (juce::String (static_cast<int>(activeBlk.param2 * 100.0f)) + "%", juce::dontSendNotification);
    ctxMixVal.setText    (juce::String (static_cast<int>(activeBlk.mix * 100.0f)) + "% WET", juce::dontSendNotification);
    ctxLevelVal.setText  (juce::String (activeBlk.levelDb, 1) + " dB", juce::dontSendNotification);

    ctxGraph.setBlockState (activeBlk);

    for (size_t i = 0; i < effectPads.size(); ++i)
    {
        auto t = static_cast<cyber::EffectType>(i);
        effectPads[i]->setSelected (t == activeBlk.type);
        effectPads[i]->setCount (eng.getCountForEffect (t));
    }

    isUpdatingContextUI = false;
}

void CyberPainterAudioProcessorEditor::applyContextualPanelToEngine()
{
    if (isUpdatingContextUI)
        return;

    auto& eng = processorRef.getEngine();
    cyber::EffectBlock blk;
    int selId = eng.selectedBlockId.load();
    bool hasSel = (selId >= 0 && eng.getBlockById (selId, blk));
    if (! hasSel)
        blk = eng.getDefaultParamsForEffect (eng.getLiveEffectType());

    blk.param1  = static_cast<float>(ctxParam1Slider.getValue());
    blk.param2  = static_cast<float>(ctxParam2Slider.getValue());
    blk.mix     = static_cast<float>(ctxMixSlider.getValue());
    blk.levelDb = static_cast<float>(ctxLevelSlider.getValue());
    blk.mode    = juce::jmax (0, ctxModeBox.getSelectedId() - 1);
    blk.keyRoot = juce::jmax (0, ctxKeyBox.getSelectedId() - 1);

    if (hasSel)
        eng.updateBlock (blk);
    else
        eng.setDefaultParamsForEffect (blk.type, blk);

    ctxParam1Val.setText (juce::String (static_cast<int>(blk.param1 * 100.0f)) + "%", juce::dontSendNotification);
    ctxParam2Val.setText (juce::String (static_cast<int>(blk.param2 * 100.0f)) + "%", juce::dontSendNotification);
    ctxMixVal.setText    (juce::String (static_cast<int>(blk.mix * 100.0f)) + "% WET", juce::dontSendNotification);
    ctxLevelVal.setText  (juce::String (blk.levelDb, 1) + " dB", juce::dontSendNotification);

    ctxGraph.setBlockState (blk);
    timeline.repaint();
}

void CyberPainterAudioProcessorEditor::updateToolButtonStates()
{
    auto t = timeline.getActiveTool();
    toolVolBtn.setToggleState    (t == cyber::TimelineTool::Volume, juce::dontSendNotification);
    toolDrawBtn.setToggleState   (t == cyber::TimelineTool::Draw,   juce::dontSendNotification);
    toolSelectBtn.setToggleState (t == cyber::TimelineTool::Select, juce::dontSendNotification);
    toolEraseBtn.setToggleState  (t == cyber::TimelineTool::Erase,  juce::dontSendNotification);
}

void CyberPainterAudioProcessorEditor::updateTransportButtonStates()
{
    auto m = processorRef.getEngine().getTransportMode();
    captureBtn.setToggleState (m == cyber::TransportMode::Capture, juce::dontSendNotification);
    playBtn.setToggleState    (m == cyber::TransportMode::Play,    juce::dontSendNotification);
    liveBtn.setToggleState    (m == cyber::TransportMode::Live,    juce::dontSendNotification);
}

void CyberPainterAudioProcessorEditor::triggerExportToDaw (bool fxOnly, bool allowSaveDialog)
{
    float sm = processorRef.getAPVTS().getRawParameterValue ("smoothMs")->load();
    float og = processorRef.getAPVTS().getRawParameterValue ("outGain")->load();
    auto wavFile = processorRef.getEngine().renderToTempWav (fxOnly, sm, processorRef.getLastKnownBpm(), og);
    if (! wavFile.existsAsFile())
        return;

    if (allowSaveDialog)
    {
        fileChooser = std::make_unique<juce::FileChooser> ("Exportar Audio WAV para REAPER",
                                                           juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile (wavFile.getFileName()),
                                                           "*.wav");
        fileChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                                  [wavFile] (const juce::FileChooser& fc)
                                  {
                                      auto dest = fc.getResult();
                                      if (dest != juce::File())
                                          wavFile.copyFileTo (dest.withFileExtension (".wav"));
                                  });
    }
}

void CyberPainterAudioProcessorEditor::timerCallback()
{
    auto& eng = processorRef.getEngine();
    meterIn.setLevels  (eng.inputPeakL.load(), eng.inputPeakR.load());
    meterOut.setLevels (eng.outputPeakL.load(), eng.outputPeakR.load());

    bpmLabel.setText ("SYNC: " + juce::String (processorRef.getLastKnownBpm(), 1) + " BPM", juce::dontSendNotification);

    float secs = eng.getCapturedSeconds();
    double srKhz = eng.getSampleRate() * 0.001;
    bufferStatusLabel.setText ("BUF: " + juce::String (secs, 1) + "s  •  " + juce::String (srKhz, 1) + " kHz",
                               juce::dontSendNotification);

    for (size_t i = 0; i < effectPads.size(); ++i)
        effectPads[i]->setCount (eng.getCountForEffect (static_cast<cyber::EffectType>(i)));

    updateTransportButtonStates();
    timeline.repaint();
}

void CyberPainterAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (cyber::Palette::bgDark);

    // Header panel
    auto headerArea = juce::Rectangle<float> (10.0f, 10.0f, static_cast<float>(getWidth()) - 20.0f, 64.0f);
    g.setColour (cyber::Palette::bgPanel);
    g.fillRoundedRectangle (headerArea, 8.0f);
    g.setColour (cyber::Palette::borderMetal);
    g.drawRoundedRectangle (headerArea, 8.0f, 1.3f);

    // Neon Title
    juce::ColourGradient titleGrad (cyber::Palette::neonCyan, 24.0f, 20.0f,
                                    cyber::Palette::neonPurple, 245.0f, 20.0f, false);
    g.setGradientFill (titleGrad);
    g.setFont (juce::Font (juce::FontOptions (25.0f).withStyle ("Bold")));
    g.drawText ("CYBER PAINTER", 24, 15, 240, 32, juce::Justification::centredLeft);

    g.setColour (cyber::Palette::textMuted);
    g.setFont (juce::Font (juce::FontOptions (10.5f).withStyle ("Bold")));
    g.drawText ("VST3 • 64-BIT • REAPER EDITION", 26, 46, 220, 16, juce::Justification::centredLeft);

    // Bottom Contextual Panel background
    auto bottomArea = juce::Rectangle<float> (10.0f, static_cast<float>(getHeight()) - 184.0f,
                                              static_cast<float>(getWidth()) - 20.0f, 174.0f);
    g.setColour (cyber::Palette::bgPanel);
    g.fillRoundedRectangle (bottomArea, 9.0f);
    g.setColour (cyber::Palette::borderMetal);
    g.drawRoundedRectangle (bottomArea, 9.0f, 1.3f);
}

void CyberPainterAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (10);

    // 1. Header (64 px)
    auto header = area.removeFromTop (64).reduced (10, 10);
    header.removeFromLeft (250); // Title space

    auto presetArea = header.removeFromLeft (340);
    prevPresetBtn.setBounds (presetArea.removeFromLeft (28).reduced (2));
    nextPresetBtn.setBounds (presetArea.removeFromLeft (28).reduced (2));
    presetBox.setBounds     (presetArea.removeFromLeft (180).reduced (2));
    savePresetBtn.setBounds (presetArea.removeFromLeft (52).reduced (2));
    loadPresetBtn.setBounds (presetArea.removeFromLeft (52).reduced (2));

    header.removeFromLeft (12);
    auto syncArea = header.removeFromLeft (200);
    snapBox.setBounds  (syncArea.removeFromLeft (78).reduced (2));
    bpmLabel.setBounds (syncArea.reduced (2));

    auto ioArea = header.removeFromRight (320);
    outGainSlider.setBounds (ioArea.removeFromRight (44));
    inGainSlider.setBounds  (ioArea.removeFromRight (44));
    auto metersArea = ioArea.reduced (4, 0);
    meterIn.setBounds  (metersArea.removeFromTop (metersArea.getHeight() / 2).reduced (1));
    meterOut.setBounds (metersArea.reduced (1));

    area.removeFromTop (10);

    // 2. Bottom Contextual Panel (174 px)
    auto bottomPanel = area.removeFromBottom (174).reduced (12, 10);
    area.removeFromBottom (10);

    // 3. 14 Effect Pads (2 rows x 7 cols = 104 px)
    auto padsArea = area.removeFromBottom (104);
    int padW = padsArea.getWidth() / 7;
    int padH = padsArea.getHeight() / 2;
    for (int i = 0; i < static_cast<int>(effectPads.size()); ++i)
    {
        int row = i / 7;
        int col = i % 7;
        if (effectPads[static_cast<size_t>(i)] != nullptr)
            effectPads[static_cast<size_t>(i)]->setBounds (padsArea.getX() + col * padW,
                                                           padsArea.getY() + row * padH,
                                                           padW, padH);
    }

    area.removeFromBottom (8);

    // 4. Transport & Export Bar (40 px)
    auto transport = area.removeFromBottom (40);
    int btnW = 94;
    captureBtn.setBounds  (transport.removeFromLeft (btnW).reduced (2));
    newTakeBtn.setBounds  (transport.removeFromLeft (btnW).reduced (2));
    playBtn.setBounds     (transport.removeFromLeft (btnW).reduced (2));
    originalBtn.setBounds (transport.removeFromLeft (btnW).reduced (2));
    liveBtn.setBounds     (transport.removeFromLeft (btnW).reduced (2));
    transport.removeFromLeft (14);
    dragToDawBtn.setBounds (transport.removeFromLeft (124).reduced (2));
    dragFxBtn.setBounds    (transport.removeFromLeft (124).reduced (2));
    bufferStatusLabel.setBounds (transport.reduced (4, 0));

    area.removeFromBottom (8);

    // 5. Main Waveform Timeline + Right vertical tool bar (gets all remaining space!)
    auto rightTools = area.removeFromRight (52);
    area.removeFromRight (6);
    timeline.setBounds (area);

    int toolH = juce::jmin (46, rightTools.getHeight() / 5);
    toolVolBtn.setBounds    (rightTools.removeFromTop (toolH).reduced (2));
    toolDrawBtn.setBounds   (rightTools.removeFromTop (toolH).reduced (2));
    toolSelectBtn.setBounds (rightTools.removeFromTop (toolH).reduced (2));
    toolEraseBtn.setBounds  (rightTools.removeFromTop (toolH).reduced (2));
    toolClearBtn.setBounds  (rightTools.removeFromTop (toolH).reduced (2));

    // Layout Bottom Contextual Panel internals
    auto leftInfo = bottomPanel.removeFromLeft (220);
    ctxTitleLabel.setBounds    (leftInfo.removeFromTop (28));
    ctxSubtitleLabel.setBounds (leftInfo.removeFromTop (20));
    leftInfo.removeFromTop (8);
    ctxModeBox.setBounds (leftInfo.removeFromTop (30).reduced (0, 2));
    ctxKeyBox.setBounds  (leftInfo.removeFromTop (30).reduced (0, 2));

    auto rightKnobs = bottomPanel.removeFromRight (410);
    auto bottomSubBar = rightKnobs.removeFromBottom (30);
    smoothLabel.setBounds    (bottomSubBar.removeFromLeft (62));
    smoothSlider.setBounds   (bottomSubBar.removeFromLeft (230).reduced (2, 2));
    quickExportBtn.setBounds (bottomSubBar.removeFromRight (96).reduced (2));

    int knobW = rightKnobs.getWidth() / 4;
    auto placeKnob = [&] (int idx, juce::Slider& s, juce::Label& n, juce::Label& v)
    {
        auto cell = juce::Rectangle<int> (rightKnobs.getX() + idx * knobW, rightKnobs.getY(), knobW, rightKnobs.getHeight());
        n.setBounds (cell.removeFromTop (18));
        v.setBounds (cell.removeFromBottom (18));
        s.setBounds (cell.reduced (4, 2));
    };
    placeKnob (0, ctxParam1Slider, ctxParam1Name, ctxParam1Val);
    placeKnob (1, ctxParam2Slider, ctxParam2Name, ctxParam2Val);
    placeKnob (2, ctxMixSlider,    ctxMixName,    ctxMixVal);
    placeKnob (3, ctxLevelSlider,  ctxLevelName,  ctxLevelVal);

    bottomPanel.reduce (12, 0);
    ctxGraph.setBounds (bottomPanel);
}
