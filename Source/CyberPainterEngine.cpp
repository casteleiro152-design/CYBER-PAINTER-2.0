#include "CyberPainterEngine.h"
#include <algorithm>
#include <cmath>

namespace cyber
{

static const std::array<EffectDescriptor, kNumEffects> kDescriptors = {{
    { EffectType::Swell,   "SWELL",   "VOLUME SWELL",      0xFF22E4FF, "CURVE",     "DEPTH",    "SHAPE", "EXP",   "LIN",   "LOG"   },
    { EffectType::Stutter, "STUTTER", "RHYTHMIC STUTTER",  0xFFFF2EA6, "RATE",      "GATE",     "SYNC",  "BPM",   "TRIP",  "FREE"  },
    { EffectType::Reverse, "REVERSE", "AUDIO REVERSE",     0xFF9B5CFF, "SMOOTH",    "TONE",     "MODE",  "FULL",  "SLICE", "ECHO"  },
    { EffectType::Tape,    "TAPE",    "TAPE SPEED BRAKE",  0xFFFF8C24, "CURVE",     "DURATION", "MODE",  "STOP",  "START", "WOBBLE"},
    { EffectType::Delay,   "DELAY",   "STEREO ECHO",       0xFF2D9CFF, "TIME",      "FEEDBACK", "DUCK",  "OFF",   "DUCK",  "PING"  },
    { EffectType::Reverb,  "REVERB",  "CYBER HALL REVERB", 0xFF4F7BFF, "SIZE",      "DAMPING",  "DUCK",  "OFF",   "DUCK",  "FREEZE"},
    { EffectType::Pan,     "PAN",     "STEREO AUTO-PAN",   0xFF1CE6B5, "RATE/POS",  "DEPTH",    "MODE",  "AUTO",  "STATIC","SWEEP" },
    { EffectType::Filter,  "FILTER",  "RESONANT FILTER",   0xFF25D9C7, "CUTOFF",    "RESO",     "TYPE",  "LP",    "HP",    "BP"    },
    { EffectType::Phone,   "PHONE",   "LO-FI TELEPHONE",   0xFFB645FF, "DRIVE",     "BAND",     "STYLE", "PHONE", "RADIO", "MEGA"  },
    { EffectType::Crush,   "CRUSH",   "BIT & RATE CRUSH",  0xFFFF3864, "BITS",      "DOWNSAMP", "MODE",  "RETRO", "HARD",  "ALIAS" },
    { EffectType::Pitch,   "PITCH",   "PITCH SHIFTER",     0xFF22E58B, "SEMITONES", "FINE",     "RANGE", "±12",   "±24",   "OCT"   },
    { EffectType::Gate,    "GATE",    "TRANCE RHYTHM GATE",0xFFFFB82E, "RATE",      "DUTY",     "SYNC",  "1/16",  "1/8",   "1/32"  },
    { EffectType::Doubler, "DOUBLER", "STEREO DOUBLER",    0xFF3FA9FF, "SPREAD",    "DETUNE",   "WIDTH", "WIDE",  "TIGHT", "CHORUS"},
    { EffectType::Harmony, "HARMONY", "VOCAL HARMONIZER",  0xFFFFB020, "VOICES",    "INTERVAL", "SCALE", "MINOR", "MAJOR", "PENTA" }
}};

const EffectDescriptor& getEffectDescriptor (EffectType t)
{
    int idx = juce::jlimit (0, kNumEffects - 1, static_cast<int>(t));
    return kDescriptors[static_cast<size_t>(idx)];
}

juce::Colour getEffectColour (EffectType t)
{
    return juce::Colour (getEffectDescriptor (t).colourHex);
}

// ==============================================================================
// SimplePitchShifter
// ==============================================================================
void SimplePitchShifter::prepare (double sr)
{
    sampleRate = (sr > 0.0) ? sr : 44100.0;
    reset();
}

void SimplePitchShifter::reset()
{
    buffer.fill (0.0f);
    writePos = 0;
    phase = 0.0f;
}

float SimplePitchShifter::processSample (float input, float semitones)
{
    buffer[static_cast<size_t>(writePos)] = input;

    const float ratio = std::pow (2.0f, semitones / 12.0f);
    const float windowSamples = static_cast<float>(juce::jlimit (512.0, 2048.0, sampleRate * 0.035));
    const float phaseInc = (1.0f - ratio) / windowSamples;

    phase += phaseInc;
    while (phase >= 1.0f) phase -= 1.0f;
    while (phase < 0.0f)  phase += 1.0f;

    auto readTap = [&] (float p) -> float
    {
        float delay = p * windowSamples + 2.0f;
        float readPos = static_cast<float>(writePos) - delay;
        while (readPos < 0.0f) readPos += static_cast<float>(kBufSize);
        int i0 = static_cast<int>(readPos) & kBufMask;
        int i1 = (i0 + 1) & kBufMask;
        float frac = readPos - std::floor (readPos);
        float sample = buffer[static_cast<size_t>(i0)] * (1.0f - frac)
                     + buffer[static_cast<size_t>(i1)] * frac;
        float win = 0.5f * (1.0f - std::cos (juce::MathConstants<float>::twoPi * p));
        return sample * win;
    };

    float p2 = phase + 0.5f;
    if (p2 >= 1.0f) p2 -= 1.0f;

    float out = readTap (phase) + readTap (p2);
    writePos = (writePos + 1) & kBufMask;
    return out;
}

// ==============================================================================
// DspState
// ==============================================================================
void CyberPainterEngine::DspState::prepare (double sr, int maxBlock)
{
    delayL.assign (kDelayMax, 0.0f);
    delayR.assign (kDelayMax, 0.0f);
    dblL.assign (kDoublerMax, 0.0f);
    dblR.assign (kDoublerMax, 0.0f);

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sr;
    spec.maximumBlockSize = static_cast<juce::uint32>(juce::jmax (1, maxBlock));
    spec.numChannels = 1;

    svfL.prepare (spec);
    svfR.prepare (spec);
    phoneHpL.prepare (spec);
    phoneHpR.prepare (spec);
    phoneLpL.prepare (spec);
    phoneLpR.prepare (spec);

    phoneHpL.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    phoneHpR.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    phoneLpL.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    phoneLpR.setType (juce::dsp::StateVariableTPTFilterType::lowpass);

    reverb.setSampleRate (sr);
    pitchL.prepare (sr);
    pitchR.prepare (sr);
    for (int i = 0; i < 3; ++i)
    {
        harmL[static_cast<size_t>(i)].prepare (sr);
        harmR[static_cast<size_t>(i)].prepare (sr);
    }

    reset();
}

void CyberPainterEngine::DspState::reset()
{
    std::fill (delayL.begin(), delayL.end(), 0.0f);
    std::fill (delayR.begin(), delayR.end(), 0.0f);
    std::fill (dblL.begin(), dblL.end(), 0.0f);
    std::fill (dblR.begin(), dblR.end(), 0.0f);
    delayWritePos = 0;
    dblWritePos = 0;
    dblPhase = 0.0f;
    reverb.reset();
    svfL.reset();
    svfR.reset();
    phoneHpL.reset();
    phoneHpR.reset();
    phoneLpL.reset();
    phoneLpR.reset();
    crushHoldL = crushHoldR = 0.0f;
    crushCounter = 0;
    pitchL.reset();
    pitchR.reset();
    for (int i = 0; i < 3; ++i)
    {
        harmL[static_cast<size_t>(i)].reset();
        harmR[static_cast<size_t>(i)].reset();
    }
    panPhase = 0.0f;
    gateEnv = 1.0f;
    duckEnv = 0.0f;
    tapeReadPos = 0.0;
    tapeActive = false;
    lastTapeBlockId = -1;
}

// ==============================================================================
// CyberPainterEngine
// ==============================================================================
CyberPainterEngine::CyberPainterEngine()
{
    for (int i = 0; i < kNumEffects; ++i)
    {
        EffectBlock b;
        b.type = static_cast<EffectType>(i);
        b.param1 = 0.55f;
        b.param2 = 0.45f;
        b.mix = 1.0f;
        b.levelDb = 0.0f;
        b.mode = 0;
        b.keyRoot = 0;

        if (b.type == EffectType::Harmony)      { b.param1 = 0.65f; b.param2 = 0.50f; b.mix = 0.45f; }
        else if (b.type == EffectType::Delay)   { b.param1 = 0.35f; b.param2 = 0.45f; b.mix = 0.45f; }
        else if (b.type == EffectType::Reverb)  { b.param1 = 0.60f; b.param2 = 0.40f; b.mix = 0.40f; }
        else if (b.type == EffectType::Doubler) { b.param1 = 0.55f; b.param2 = 0.45f; b.mix = 0.65f; }
        else if (b.type == EffectType::Phone)   { b.param1 = 0.40f; b.param2 = 0.50f; b.mix = 0.90f; }
        else if (b.type == EffectType::Pitch)   { b.param1 = 0.75f; b.param2 = 0.50f; b.mix = 0.85f; }

        defaultEffectParams[static_cast<size_t>(i)] = b;
    }

    resetVolumeNodes();
    realtimeDsp.prepare (44100.0, 512);
}

void CyberPainterEngine::prepare (double sampleRate, int maxBlockSize)
{
    currentSampleRate = (sampleRate > 0.0) ? sampleRate : 44100.0;
    maxSamplesCapacity = static_cast<int>(currentSampleRate * kMaxCaptureSeconds);
    if (captureBuffer.getNumSamples() < maxSamplesCapacity || captureBuffer.getNumChannels() != 2)
    {
        captureBuffer.setSize (2, maxSamplesCapacity, false, true, true);
        captureBuffer.clear();
        capturedLength.store (0);
        captureWritePos.store (0);
        playheadSample.store (0);
        playheadNorm.store (0.0f);
    }

    realtimeDsp.prepare (currentSampleRate, maxBlockSize);

    smoothInGain.reset (currentSampleRate, 0.015);
    smoothOutGain.reset (currentSampleRate, 0.015);
    smoothVolAuto.reset (currentSampleRate, 0.010);
    smoothInGain.setCurrentAndTargetValue (1.0f);
    smoothOutGain.setCurrentAndTargetValue (1.0f);
    smoothVolAuto.setCurrentAndTargetValue (1.0f);
}

void CyberPainterEngine::reset()
{
    realtimeDsp.reset();
}

float CyberPainterEngine::getCapturedSeconds() const
{
    return static_cast<float>(capturedLength.load()) / static_cast<float>(juce::jmax (1.0, currentSampleRate));
}

void CyberPainterEngine::setTransportMode (TransportMode mode)
{
    auto prev = getTransportMode();
    if (mode == TransportMode::Capture && prev != TransportMode::Capture)
    {
        captureWritePos.store (0);
        capturedLength.store (0);
        playheadSample.store (0);
        playheadNorm.store (0.0f);
    }
    else if (mode == TransportMode::Play && prev != TransportMode::Play)
    {
        if (capturedLength.load() <= 0)
            return;
        realtimeDsp.reset();
    }
    transportMode.store (static_cast<int>(mode));
}

void CyberPainterEngine::startNewTake()
{
    captureWritePos.store (0);
    capturedLength.store (0);
    playheadSample.store (0);
    playheadNorm.store (0.0f);
    transportMode.store (static_cast<int>(TransportMode::Capture));
}

void CyberPainterEngine::setPlayheadNorm (float norm)
{
    float clamped = juce::jlimit (0.0f, 1.0f, norm);
    playheadNorm.store (clamped);
    int capLen = capturedLength.load();
    if (capLen > 0)
        playheadSample.store (juce::jlimit (0, capLen - 1, static_cast<int>(clamped * static_cast<float>(capLen))));
}

void CyberPainterEngine::copyWaveformOverview (std::vector<float>& minL, std::vector<float>& maxL,
                                               std::vector<float>& minR, std::vector<float>& maxR,
                                               int numPoints) const
{
    minL.assign (static_cast<size_t>(numPoints), 0.0f);
    maxL.assign (static_cast<size_t>(numPoints), 0.0f);
    minR.assign (static_cast<size_t>(numPoints), 0.0f);
    maxR.assign (static_cast<size_t>(numPoints), 0.0f);

    int capLen = capturedLength.load();
    if (capLen <= 0 || numPoints <= 0)
        return;

    const float* chL = captureBuffer.getReadPointer (0);
    const float* chR = captureBuffer.getReadPointer (1);
    double samplesPerBin = static_cast<double>(capLen) / static_cast<double>(numPoints);

    for (int i = 0; i < numPoints; ++i)
    {
        int start = static_cast<int>(i * samplesPerBin);
        int end   = juce::jmin (capLen, static_cast<int>((i + 1) * samplesPerBin));
        if (end <= start) end = juce::jmin (capLen, start + 1);

        int step = juce::jmax (1, (end - start) / 32);
        float loL = 0.0f, hiL = 0.0f, loR = 0.0f, hiR = 0.0f;
        for (int s = start; s < end; s += step)
        {
            float vL = chL[s];
            float vR = chR[s];
            if (vL < loL) loL = vL;
            if (vL > hiL) hiL = vL;
            if (vR < loR) loR = vR;
            if (vR > hiR) hiR = vR;
        }
        minL[static_cast<size_t>(i)] = loL;
        maxL[static_cast<size_t>(i)] = hiL;
        minR[static_cast<size_t>(i)] = loR;
        maxR[static_cast<size_t>(i)] = hiR;
    }
}

int CyberPainterEngine::addBlock (const EffectBlock& block)
{
    const juce::ScopedLock sl (dataLock);
    EffectBlock b = block;
    b.id = nextBlockId++;
    if (b.endNorm < b.startNorm)
        std::swap (b.startNorm, b.endNorm);
    b.startNorm = juce::jlimit (0.0f, 0.99f, b.startNorm);
    b.endNorm   = juce::jlimit (b.startNorm + 0.01f, 1.0f, b.endNorm);
    blocks.push_back (b);
    selectedBlockId.store (b.id);
    return b.id;
}

void CyberPainterEngine::updateBlock (const EffectBlock& block)
{
    const juce::ScopedLock sl (dataLock);
    for (auto& b : blocks)
    {
        if (b.id == block.id)
        {
            b = block;
            if (b.endNorm < b.startNorm)
                std::swap (b.startNorm, b.endNorm);
            b.startNorm = juce::jlimit (0.0f, 0.99f, b.startNorm);
            b.endNorm   = juce::jlimit (b.startNorm + 0.01f, 1.0f, b.endNorm);
            defaultEffectParams[static_cast<size_t>(b.type)] = b;
            break;
        }
    }
}

void CyberPainterEngine::removeBlock (int blockId)
{
    const juce::ScopedLock sl (dataLock);
    blocks.erase (std::remove_if (blocks.begin(), blocks.end(),
                                  [blockId] (const EffectBlock& b) { return b.id == blockId; }),
                  blocks.end());
    if (selectedBlockId.load() == blockId)
        selectedBlockId.store (blocks.empty() ? -1 : blocks.back().id);
}

void CyberPainterEngine::clearAllBlocks()
{
    const juce::ScopedLock sl (dataLock);
    blocks.clear();
    selectedBlockId.store (-1);
}

std::vector<EffectBlock> CyberPainterEngine::getBlocksSnapshot() const
{
    const juce::ScopedLock sl (dataLock);
    return blocks;
}

bool CyberPainterEngine::getBlockById (int blockId, EffectBlock& outBlock) const
{
    const juce::ScopedLock sl (dataLock);
    for (const auto& b : blocks)
    {
        if (b.id == blockId)
        {
            outBlock = b;
            return true;
        }
    }
    return false;
}

int CyberPainterEngine::getCountForEffect (EffectType type) const
{
    const juce::ScopedLock sl (dataLock);
    int c = 0;
    for (const auto& b : blocks)
        if (b.type == type) ++c;
    return c;
}

std::vector<VolumeNode> CyberPainterEngine::getVolumeNodesSnapshot() const
{
    const juce::ScopedLock sl (dataLock);
    return volumeNodes;
}

void CyberPainterEngine::setVolumeNodes (const std::vector<VolumeNode>& nodes)
{
    const juce::ScopedLock sl (dataLock);
    volumeNodes = nodes;
    std::sort (volumeNodes.begin(), volumeNodes.end(),
               [] (const VolumeNode& a, const VolumeNode& b) { return a.timeNorm < b.timeNorm; });
    if (volumeNodes.empty())
    {
        volumeNodes.push_back ({ 0.0f, 0.0f });
        volumeNodes.push_back ({ 1.0f, 0.0f });
    }
}

void CyberPainterEngine::resetVolumeNodes()
{
    const juce::ScopedLock sl (dataLock);
    volumeNodes.clear();
    volumeNodes.push_back ({ 0.0f, 0.0f });
    volumeNodes.push_back ({ 1.0f, 0.0f });
}

float CyberPainterEngine::evaluateVolumeDb (const std::vector<VolumeNode>& nodes, float timeNorm)
{
    if (nodes.empty()) return 0.0f;
    if (nodes.size() == 1 || timeNorm <= nodes.front().timeNorm) return nodes.front().gainDb;
    if (timeNorm >= nodes.back().timeNorm) return nodes.back().gainDb;

    for (size_t i = 0; i + 1 < nodes.size(); ++i)
    {
        if (timeNorm >= nodes[i].timeNorm && timeNorm <= nodes[i + 1].timeNorm)
        {
            float span = juce::jmax (1e-5f, nodes[i + 1].timeNorm - nodes[i].timeNorm);
            float t = (timeNorm - nodes[i].timeNorm) / span;
            // Smoothstep curve for musical volume transitions
            float st = t * t * (3.0f - 2.0f * t);
            return nodes[i].gainDb + (nodes[i + 1].gainDb - nodes[i].gainDb) * st;
        }
    }
    return 0.0f;
}

void CyberPainterEngine::setLiveEffectType (EffectType type)
{
    liveEffectType.store (static_cast<int>(type));
}

void CyberPainterEngine::setDefaultParamsForEffect (EffectType type, const EffectBlock& params)
{
    const juce::ScopedLock sl (dataLock);
    EffectBlock b = params;
    b.type = type;
    defaultEffectParams[static_cast<size_t>(type)] = b;
}

EffectBlock CyberPainterEngine::getDefaultParamsForEffect (EffectType type) const
{
    const juce::ScopedLock sl (dataLock);
    return defaultEffectParams[static_cast<size_t>(type)];
}

float CyberPainterEngine::readInterpolated (const juce::AudioBuffer<float>& buf, int ch, double pos, int maxLen)
{
    if (maxLen <= 1) return 0.0f;
    pos = juce::jlimit (0.0, static_cast<double>(maxLen - 1), pos);
    int i0 = static_cast<int>(pos);
    int i1 = juce::jmin (maxLen - 1, i0 + 1);
    float frac = static_cast<float>(pos - static_cast<double>(i0));
    const float* ptr = buf.getReadPointer (ch);
    return ptr[i0] * (1.0f - frac) + ptr[i1] * frac;
}

float CyberPainterEngine::softClip (float x)
{
    if (x > 1.2f || x < -1.2f)
        return std::tanh (x * 0.85f) * 1.15f;
    return x;
}

void CyberPainterEngine::processSingleSampleWithEffect (float inL, float inR,
                                                        float& outL, float& outR,
                                                        const EffectBlock& blk,
                                                        float localProgress,
                                                        int playPosSample,
                                                        int capLen,
                                                        double bpm,
                                                        DspState& st,
                                                        const juce::AudioBuffer<float>& sourceBuf,
                                                        bool isBufferPlayback)
{
    float wetL = inL;
    float wetR = inR;
    const float sr = static_cast<float>(currentSampleRate);
    const float safeBpm = static_cast<float>(juce::jlimit (40.0, 240.0, bpm));
    const float samplesPerBeat = (60.0f / safeBpm) * sr;

    switch (blk.type)
    {
        case EffectType::Swell:
        {
            float curveExp = (blk.mode == 0) ? (1.0f + blk.param1 * 3.5f)
                           : (blk.mode == 1) ? 1.0f
                           : (0.25f + (1.0f - blk.param1) * 0.65f);
            float env = std::pow (juce::jlimit (0.0f, 1.0f, localProgress), curveExp);
            float depth = 1.0f - blk.param2 * (1.0f - env);
            wetL = inL * depth;
            wetR = inR * depth;
            break;
        }

        case EffectType::Stutter:
        {
            float div = (blk.param1 < 0.25f) ? 1.0f : (blk.param1 < 0.5f) ? 2.0f : (blk.param1 < 0.75f) ? 4.0f : 8.0f;
            if (blk.mode == 1) div *= 1.5f;
            int sliceLen = juce::jmax (128, static_cast<int>(samplesPerBeat / div));

            if (isBufferPlayback && capLen > 0)
            {
                int blockStart = static_cast<int>(blk.startNorm * static_cast<float>(capLen));
                int offsetInBlock = juce::jmax (0, playPosSample - blockStart);
                int slicePos = offsetInBlock % sliceLen;
                int readIdx = juce::jlimit (0, capLen - 1, blockStart + slicePos);
                float gateDuty = juce::jlimit (0.2f, 1.0f, 1.0f - blk.param2 * 0.7f);
                float normSlice = static_cast<float>(slicePos) / static_cast<float>(sliceLen);
                float win = (normSlice < gateDuty) ? 1.0f : 0.0f;
                if (slicePos < 48) win *= static_cast<float>(slicePos) / 48.0f;
                if (sliceLen - slicePos < 48) win *= static_cast<float>(sliceLen - slicePos) / 48.0f;

                wetL = sourceBuf.getSample (0, readIdx) * win;
                wetR = sourceBuf.getSample (1, readIdx) * win;
            }
            else
            {
                st.delayL[static_cast<size_t>(st.delayWritePos)] = inL;
                st.delayR[static_cast<size_t>(st.delayWritePos)] = inR;
                int phaseIdx = st.delayWritePos % sliceLen;
                int readIdx = (st.delayWritePos - phaseIdx + DspState::kDelayMax) % DspState::kDelayMax;
                wetL = st.delayL[static_cast<size_t>(readIdx)];
                wetR = st.delayR[static_cast<size_t>(readIdx)];
                st.delayWritePos = (st.delayWritePos + 1) % DspState::kDelayMax;
            }
            break;
        }

        case EffectType::Reverse:
        {
            if (isBufferPlayback && capLen > 0)
            {
                int blockStart = static_cast<int>(blk.startNorm * static_cast<float>(capLen));
                int blockEnd   = static_cast<int>(blk.endNorm * static_cast<float>(capLen));
                int revPos = juce::jlimit (0, capLen - 1, blockEnd - (playPosSample - blockStart));
                wetL = sourceBuf.getSample (0, revPos);
                wetR = sourceBuf.getSample (1, revPos);
            }
            else
            {
                int winLen = juce::jmax (256, static_cast<int>(samplesPerBeat * (0.25f + blk.param1 * 0.75f)));
                st.delayL[static_cast<size_t>(st.delayWritePos)] = inL;
                st.delayR[static_cast<size_t>(st.delayWritePos)] = inR;
                int posInWin = st.delayWritePos % winLen;
                int readIdx = (st.delayWritePos - (2 * posInWin) + DspState::kDelayMax) % DspState::kDelayMax;
                wetL = st.delayL[static_cast<size_t>(readIdx)];
                wetR = st.delayR[static_cast<size_t>(readIdx)];
                st.delayWritePos = (st.delayWritePos + 1) % DspState::kDelayMax;
            }
            break;
        }

        case EffectType::Tape:
        {
            if (isBufferPlayback && capLen > 0)
            {
                int blockStart = static_cast<int>(blk.startNorm * static_cast<float>(capLen));
                if (! st.tapeActive || st.lastTapeBlockId != blk.id)
                {
                    st.tapeReadPos = static_cast<double>(blockStart);
                    st.tapeActive = true;
                    st.lastTapeBlockId = blk.id;
                }
                float curve = 0.5f + blk.param1 * 2.5f;
                float durScale = juce::jlimit (0.15f, 1.0f, blk.param2 + 0.2f);
                float t = juce::jlimit (0.0f, 1.0f, localProgress / durScale);
                float speed = 1.0f;
                if (blk.mode == 0)      speed = std::pow (1.0f - t, curve); // STOP
                else if (blk.mode == 1) speed = std::pow (t, curve);        // START
                else                    speed = 1.0f + 0.12f * std::sin (localProgress * 25.0f * (0.5f + blk.param1));

                wetL = readInterpolated (sourceBuf, 0, st.tapeReadPos, capLen);
                wetR = readInterpolated (sourceBuf, 1, st.tapeReadPos, capLen);
                st.tapeReadPos += static_cast<double>(speed);
                if (speed < 0.01f)
                {
                    wetL *= speed * 100.0f;
                    wetR *= speed * 100.0f;
                }
            }
            else
            {
                // Live tape wobble
                st.dblPhase += (2.5f + blk.param1 * 8.0f) / sr;
                if (st.dblPhase >= 1.0f) st.dblPhase -= 1.0f;
                st.dblL[static_cast<size_t>(st.dblWritePos)] = inL;
                st.dblR[static_cast<size_t>(st.dblWritePos)] = inR;
                float modDelay = 120.0f + (80.0f * blk.param2) * std::sin (juce::MathConstants<float>::twoPi * st.dblPhase);
                int rPos = (st.dblWritePos - static_cast<int>(modDelay) + DspState::kDoublerMax) % DspState::kDoublerMax;
                wetL = st.dblL[static_cast<size_t>(rPos)];
                wetR = st.dblR[static_cast<size_t>(rPos)];
                st.dblWritePos = (st.dblWritePos + 1) % DspState::kDoublerMax;
            }
            break;
        }

        case EffectType::Delay:
        {
            float beats = (blk.param1 < 0.25f) ? 0.25f : (blk.param1 < 0.5f) ? 0.5f : (blk.param1 < 0.75f) ? 0.75f : 1.0f;
            int delaySamples = juce::jlimit (64, DspState::kDelayMax - 1, static_cast<int>(samplesPerBeat * beats));
            int readPos = (st.delayWritePos - delaySamples + DspState::kDelayMax) % DspState::kDelayMax;
            float dL = st.delayL[static_cast<size_t>(readPos)];
            float dR = st.delayR[static_cast<size_t>(readPos)];
            float fb = juce::jlimit (0.0f, 0.85f, blk.param2 * 0.82f);

            if (blk.mode == 2) // Ping-Pong
            {
                st.delayL[static_cast<size_t>(st.delayWritePos)] = inL + dR * fb;
                st.delayR[static_cast<size_t>(st.delayWritePos)] = inR * 0.25f + dL * fb;
            }
            else
            {
                st.delayL[static_cast<size_t>(st.delayWritePos)] = inL + dL * fb;
                st.delayR[static_cast<size_t>(st.delayWritePos)] = inR + dR * fb;
            }
            st.delayWritePos = (st.delayWritePos + 1) % DspState::kDelayMax;

            float duck = 1.0f;
            if (blk.mode == 1) // Auto-ducking
            {
                float dryLvl = 0.5f * (std::abs (inL) + std::abs (inR));
                st.duckEnv = 0.995f * st.duckEnv + 0.005f * dryLvl;
                duck = juce::jlimit (0.15f, 1.0f, 1.0f - st.duckEnv * 4.5f);
            }
            wetL = inL + dL * duck;
            wetR = inR + dR * duck;
            break;
        }

        case EffectType::Reverb:
        {
            juce::Reverb::Parameters rp;
            rp.roomSize   = juce::jlimit (0.1f, 0.98f, blk.param1);
            rp.damping    = juce::jlimit (0.05f, 0.95f, blk.param2);
            rp.wetLevel   = 0.85f;
            rp.dryLevel   = 0.0f;
            rp.width      = 1.0f;
            rp.freezeMode = (blk.mode == 2) ? 1.0f : 0.0f;
            st.reverb.setParameters (rp);

            float rL = inL, rR = inR;
            st.reverb.processStereo (&rL, &rR, 1);

            float duck = 1.0f;
            if (blk.mode == 1)
            {
                float dryLvl = 0.5f * (std::abs (inL) + std::abs (inR));
                st.duckEnv = 0.995f * st.duckEnv + 0.005f * dryLvl;
                duck = juce::jlimit (0.15f, 1.0f, 1.0f - st.duckEnv * 4.0f);
            }
            wetL = inL + rL * duck;
            wetR = inR + rR * duck;
            break;
        }

        case EffectType::Pan:
        {
            float panPos = 0.0f; // -1 (L) to +1 (R)
            if (blk.mode == 0) // Auto-pan
            {
                float hz = (safeBpm / 60.0f) * (0.25f + blk.param1 * 3.75f);
                st.panPhase += hz / sr;
                if (st.panPhase >= 1.0f) st.panPhase -= 1.0f;
                panPos = std::sin (juce::MathConstants<float>::twoPi * st.panPhase) * blk.param2;
            }
            else if (blk.mode == 1) // Static pan
            {
                panPos = (blk.param1 * 2.0f - 1.0f) * blk.param2;
            }
            else // L->R sweep across block
            {
                panPos = (localProgress * 2.0f - 1.0f) * blk.param2;
            }
            float angle = (panPos + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
            wetL = inL * std::cos (angle) * 1.414f;
            wetR = inR * std::sin (angle) * 1.414f;
            break;
        }

        case EffectType::Filter:
        {
            auto fType = (blk.mode == 0) ? juce::dsp::StateVariableTPTFilterType::lowpass
                       : (blk.mode == 1) ? juce::dsp::StateVariableTPTFilterType::highpass
                                         : juce::dsp::StateVariableTPTFilterType::bandpass;
            st.svfL.setType (fType);
            st.svfR.setType (fType);
            float cutoff = 80.0f * std::pow (160.0f, juce::jlimit (0.0f, 1.0f, blk.param1));
            float reso   = 0.707f + blk.param2 * 6.5f;
            st.svfL.setCutoffFrequency (juce::jlimit (40.0f, 18000.0f, cutoff));
            st.svfR.setCutoffFrequency (juce::jlimit (40.0f, 18000.0f, cutoff));
            st.svfL.setResonance (reso);
            st.svfR.setResonance (reso);
            wetL = st.svfL.processSample (0, inL);
            wetR = st.svfR.processSample (0, inR);
            break;
        }

        case EffectType::Phone:
        {
            float hp = (blk.mode == 0) ? 380.0f : (blk.mode == 1) ? 550.0f : 700.0f;
            float lp = 2200.0f + blk.param2 * 2400.0f;
            st.phoneHpL.setCutoffFrequency (hp);
            st.phoneHpR.setCutoffFrequency (hp);
            st.phoneLpL.setCutoffFrequency (lp);
            st.phoneLpR.setCutoffFrequency (lp);

            float pL = st.phoneLpL.processSample (0, st.phoneHpL.processSample (0, inL));
            float pR = st.phoneLpR.processSample (0, st.phoneHpR.processSample (0, inR));
            float drive = 1.5f + blk.param1 * 8.0f;
            wetL = std::tanh (pL * drive) * 0.85f;
            wetR = std::tanh (pR * drive) * 0.85f;
            break;
        }

        case EffectType::Crush:
        {
            float bits = 16.0f - blk.param1 * 13.0f; // 16..3 bits
            float steps = std::pow (2.0f, bits);
            int downsample = 1 + static_cast<int>(blk.param2 * 24.0f);
            if (++st.crushCounter >= downsample)
            {
                st.crushCounter = 0;
                st.crushHoldL = std::round (inL * steps) / steps;
                st.crushHoldR = std::round (inR * steps) / steps;
            }
            wetL = st.crushHoldL;
            wetR = st.crushHoldR;
            break;
        }

        case EffectType::Pitch:
        {
            float range = (blk.mode == 0) ? 12.0f : (blk.mode == 1) ? 24.0f : 12.0f;
            float semi = (blk.param1 * 2.0f - 1.0f) * range + (blk.param2 - 0.5f) * 1.0f;
            if (blk.mode == 2) semi = (blk.param1 >= 0.5f) ? 12.0f : -12.0f;
            wetL = st.pitchL.processSample (inL, semi);
            wetR = st.pitchR.processSample (inR, semi);
            break;
        }

        case EffectType::Gate:
        {
            float div = (blk.mode == 0) ? 4.0f : (blk.mode == 1) ? 2.0f : 8.0f;
            float hz = (safeBpm / 60.0f) * div * (0.5f + blk.param1);
            st.panPhase += hz / sr;
            if (st.panPhase >= 1.0f) st.panPhase -= 1.0f;
            float duty = juce::jlimit (0.15f, 0.9f, 0.2f + blk.param2 * 0.7f);
            float target = (st.panPhase < duty) ? 1.0f : 0.0f;
            st.gateEnv += (target - st.gateEnv) * 0.08f;
            wetL = inL * st.gateEnv;
            wetR = inR * st.gateEnv;
            break;
        }

        case EffectType::Doubler:
        {
            st.dblL[static_cast<size_t>(st.dblWritePos)] = inL;
            st.dblR[static_cast<size_t>(st.dblWritePos)] = inR;
            st.dblPhase += (0.6f + blk.param2 * 2.4f) / sr;
            if (st.dblPhase >= 1.0f) st.dblPhase -= 1.0f;

            float baseDelayMs = 8.0f + blk.param1 * 24.0f;
            float mod = std::sin (juce::MathConstants<float>::twoPi * st.dblPhase) * (1.0f + blk.param2 * 4.5f);
            int dL = juce::jlimit (8, DspState::kDoublerMax - 2, static_cast<int>((baseDelayMs + mod) * 0.001f * sr));
            int dR = juce::jlimit (8, DspState::kDoublerMax - 2, static_cast<int>((baseDelayMs * 1.28f - mod) * 0.001f * sr));

            int rL = (st.dblWritePos - dL + DspState::kDoublerMax) % DspState::kDoublerMax;
            int rR = (st.dblWritePos - dR + DspState::kDoublerMax) % DspState::kDoublerMax;
            st.dblWritePos = (st.dblWritePos + 1) % DspState::kDoublerMax;

            wetL = 0.65f * inL + 0.65f * st.dblL[static_cast<size_t>(rL)];
            wetR = 0.65f * inR + 0.65f * st.dblR[static_cast<size_t>(rR)];
            break;
        }

        case EffectType::Harmony:
        {
            int numVoices = (blk.param1 < 0.33f) ? 1 : (blk.param1 < 0.66f) ? 2 : 3;
            // Scale-aware musical intervals (Minor / Major / Pentatonic)
            float third = (blk.mode == 0) ? 3.0f : (blk.mode == 1) ? 4.0f : 3.0f;
            float fifth = 7.0f;
            float high  = (blk.param2 < 0.33f) ? -12.0f : (blk.param2 < 0.66f) ? 12.0f : (blk.mode == 0 ? 10.0f : 11.0f);

            float intervals[3] = { third, fifth, high };
            float panL[3] = { 0.85f, 0.35f, 0.65f };
            float panR[3] = { 0.35f, 0.85f, 0.65f };

            float sumL = 0.0f, sumR = 0.0f;
            for (int v = 0; v < numVoices; ++v)
            {
                float vL = st.harmL[static_cast<size_t>(v)].processSample (inL, intervals[v]);
                float vR = st.harmR[static_cast<size_t>(v)].processSample (inR, intervals[v]);
                sumL += vL * panL[v];
                sumR += vR * panR[v];
            }
            float norm = 1.0f / static_cast<float>(numVoices);
            wetL = inL * 0.55f + sumL * norm * 0.85f;
            wetR = inR * 0.55f + sumR * norm * 0.85f;
            break;
        }

        default:
            break;
    }

    float blkGain = juce::Decibels::decibelsToGain (blk.levelDb);
    float m = juce::jlimit (0.0f, 1.0f, blk.mix);
    outL = (inL * (1.0f - m) + wetL * m) * blkGain;
    outR = (inR * (1.0f - m) + wetR * m) * blkGain;
}

void CyberPainterEngine::processBlock (juce::AudioBuffer<float>& buffer,
                                       double hostBpm,
                                       float inputGainDb,
                                       float outputGainDb,
                                       float smoothMs,
                                       bool originalBypass)
{
    const int numSamples = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();
    if (numSamples <= 0 || numCh <= 0)
        return;

    smoothInGain.setTargetValue (juce::Decibels::decibelsToGain (inputGainDb));
    smoothOutGain.setTargetValue (juce::Decibels::decibelsToGain (outputGainDb));

    float* chL = buffer.getWritePointer (0);
    float* chR = (numCh > 1) ? buffer.getWritePointer (1) : chL;

    // Input gain & metering
    float inPkL = 0.0f, inPkR = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        float g = smoothInGain.getNextValue();
        chL[i] *= g;
        if (numCh > 1) chR[i] *= g;
        inPkL = juce::jmax (inPkL, std::abs (chL[i]));
        inPkR = juce::jmax (inPkR, std::abs (chR[i]));
    }
    inputPeakL.store (inPkL);
    inputPeakR.store (inPkR);

    auto mode = getTransportMode();

    // Snapshot blocks & volume nodes quickly
    std::vector<EffectBlock> localBlocks;
    std::vector<VolumeNode> localVolNodes;
    EffectBlock liveBlock;
    {
        const juce::ScopedTryLock tl (dataLock);
        if (tl.isLocked())
        {
            localBlocks = blocks;
            localVolNodes = volumeNodes;
            liveBlock = defaultEffectParams[static_cast<size_t>(getLiveEffectType())];
        }
    }

    if (mode == TransportMode::Capture)
    {
        int wPos = captureWritePos.load();
        float* capL = captureBuffer.getWritePointer (0);
        float* capR = captureBuffer.getWritePointer (1);

        for (int i = 0; i < numSamples; ++i)
        {
            if (wPos < maxSamplesCapacity)
            {
                capL[wPos] = chL[i];
                capR[wPos] = chR[i];
                ++wPos;
            }
            else
            {
                transportMode.store (static_cast<int>(TransportMode::Idle));
                break;
            }
        }
        captureWritePos.store (wPos);
        capturedLength.store (wPos);
        playheadSample.store (wPos);
        playheadNorm.store (1.0f);
    }
    else if (mode == TransportMode::Play)
    {
        int capLen = capturedLength.load();
        if (capLen > 0)
        {
            int pPos = playheadSample.load();
            const float* capL = captureBuffer.getReadPointer (0);
            const float* capR = captureBuffer.getReadPointer (1);
            const float fadeSamples = juce::jmax (16.0f, smoothMs * 0.001f * static_cast<float>(currentSampleRate));

            for (int i = 0; i < numSamples; ++i)
            {
                if (pPos >= capLen)
                {
                    pPos = 0;
                    realtimeDsp.tapeActive = false;
                }

                float dryL = capL[pPos];
                float dryR = capR[pPos];
                float normT = static_cast<float>(pPos) / static_cast<float>(capLen);

                float outL = dryL;
                float outR = dryR;

                if (! originalBypass)
                {
                    // Find active painted block (top-most if overlapping)
                    const EffectBlock* activeBlk = nullptr;
                    for (auto it = localBlocks.rbegin(); it != localBlocks.rend(); ++it)
                    {
                        if (normT >= it->startNorm && normT <= it->endNorm)
                        {
                            activeBlk = &(*it);
                            break;
                        }
                    }

                    if (activeBlk != nullptr)
                    {
                        float span = juce::jmax (1e-5f, activeBlk->endNorm - activeBlk->startNorm);
                        float localProg = (normT - activeBlk->startNorm) / span;
                        float fxL = dryL, fxR = dryR;
                        processSingleSampleWithEffect (dryL, dryR, fxL, fxR, *activeBlk, localProg,
                                                       pPos, capLen, hostBpm, realtimeDsp, captureBuffer, true);

                        // Edge crossfade smoothing
                        float distStart = (normT - activeBlk->startNorm) * static_cast<float>(capLen);
                        float distEnd   = (activeBlk->endNorm - normT) * static_cast<float>(capLen);
                        float edgeEnv = juce::jmin (1.0f, juce::jmin (distStart, distEnd) / fadeSamples);
                        edgeEnv = juce::jlimit (0.0f, 1.0f, edgeEnv);

                        outL = dryL * (1.0f - edgeEnv) + fxL * edgeEnv;
                        outR = dryR * (1.0f - edgeEnv) + fxR * edgeEnv;
                    }
                    else
                    {
                        realtimeDsp.tapeActive = false;
                    }

                    // Apply drawable volume automation curve
                    float volDb = evaluateVolumeDb (localVolNodes, normT);
                    smoothVolAuto.setTargetValue (juce::Decibels::decibelsToGain (volDb));
                    float volGain = smoothVolAuto.getNextValue();
                    outL *= volGain;
                    outR *= volGain;
                }

                chL[i] = outL;
                if (numCh > 1) chR[i] = outR;
                ++pPos;
            }

            playheadSample.store (pPos);
            playheadNorm.store (static_cast<float>(pPos) / static_cast<float>(capLen));
        }
    }
    else if (mode == TransportMode::Live && ! originalBypass)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            float outL = chL[i], outR = chR[i];
            processSingleSampleWithEffect (chL[i], chR[i], outL, outR, liveBlock, 0.5f,
                                           0, 0, hostBpm, realtimeDsp, captureBuffer, false);
            chL[i] = outL;
            if (numCh > 1) chR[i] = outR;
        }
    }

    // Output gain, safety soft-clipper & metering
    float outPkL = 0.0f, outPkR = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        float g = smoothOutGain.getNextValue();
        chL[i] = softClip (chL[i] * g);
        if (numCh > 1) chR[i] = softClip (chR[i] * g);
        outPkL = juce::jmax (outPkL, std::abs (chL[i]));
        outPkR = juce::jmax (outPkR, std::abs (chR[i]));
    }
    outputPeakL.store (outPkL);
    outputPeakR.store (outPkR);
}

juce::File CyberPainterEngine::renderToTempWav (bool fxOnly, float smoothMs, double hostBpm, float outputGainDb)
{
    int capLen = capturedLength.load();
    if (capLen <= 0)
        return {};

    auto localBlocks = getBlocksSnapshot();
    auto localVolNodes = getVolumeNodesSnapshot();

    juce::AudioBuffer<float> rendered (2, capLen);
    rendered.clear();

    DspState offlineDsp;
    offlineDsp.prepare (currentSampleRate, 512);

    const float* capL = captureBuffer.getReadPointer (0);
    const float* capR = captureBuffer.getReadPointer (1);
    float* outBufL = rendered.getWritePointer (0);
    float* outBufR = rendered.getWritePointer (1);

    const float fadeSamples = juce::jmax (16.0f, smoothMs * 0.001f * static_cast<float>(currentSampleRate));
    const float outGain = juce::Decibels::decibelsToGain (outputGainDb);

    for (int pPos = 0; pPos < capLen; ++pPos)
    {
        float dryL = capL[pPos];
        float dryR = capR[pPos];
        float normT = static_cast<float>(pPos) / static_cast<float>(capLen);

        float procL = dryL;
        float procR = dryR;

        const EffectBlock* activeBlk = nullptr;
        for (auto it = localBlocks.rbegin(); it != localBlocks.rend(); ++it)
        {
            if (normT >= it->startNorm && normT <= it->endNorm)
            {
                activeBlk = &(*it);
                break;
            }
        }

        if (activeBlk != nullptr)
        {
            float span = juce::jmax (1e-5f, activeBlk->endNorm - activeBlk->startNorm);
            float localProg = (normT - activeBlk->startNorm) / span;
            float fxL = dryL, fxR = dryR;
            processSingleSampleWithEffect (dryL, dryR, fxL, fxR, *activeBlk, localProg,
                                           pPos, capLen, hostBpm, offlineDsp, captureBuffer, true);

            float distStart = (normT - activeBlk->startNorm) * static_cast<float>(capLen);
            float distEnd   = (activeBlk->endNorm - normT) * static_cast<float>(capLen);
            float edgeEnv = juce::jlimit (0.0f, 1.0f, juce::jmin (distStart, distEnd) / fadeSamples);

            procL = dryL * (1.0f - edgeEnv) + fxL * edgeEnv;
            procR = dryR * (1.0f - edgeEnv) + fxR * edgeEnv;
        }
        else
        {
            offlineDsp.tapeActive = false;
        }

        float volGain = juce::Decibels::decibelsToGain (evaluateVolumeDb (localVolNodes, normT));
        procL *= volGain;
        procR *= volGain;

        if (fxOnly)
        {
            outBufL[pPos] = softClip ((procL - dryL) * outGain);
            outBufR[pPos] = softClip ((procR - dryR) * outGain);
        }
        else
        {
            outBufL[pPos] = softClip (procL * outGain);
            outBufR[pPos] = softClip (procR * outGain);
        }
    }

    auto tempDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("CyberPainterExports");
    tempDir.createDirectory();
    juce::String suffix = fxOnly ? "_FX_ONLY_" : "_MIX_";
    juce::File wavFile = tempDir.getChildFile ("CyberPainter" + suffix + juce::String (juce::Time::currentTimeMillis()) + ".wav");

    juce::WavAudioFormat wavFormat;
    if (auto outStream = std::unique_ptr<juce::FileOutputStream> (wavFile.createOutputStream()))
    {
        if (auto writer = std::unique_ptr<juce::AudioFormatWriter> (
                wavFormat.createWriterFor (outStream.get(), currentSampleRate, 2, 32, {}, 0)))
        {
            outStream.release();
            writer->writeFromAudioSampleBuffer (rendered, 0, capLen);
            return wavFile;
        }
    }
    return {};
}

juce::ValueTree CyberPainterEngine::saveTimelineState() const
{
    const juce::ScopedLock sl (dataLock);
    juce::ValueTree root ("CyberPainterTimeline");
    root.setProperty ("liveEffect", liveEffectType.load(), nullptr);

    juce::ValueTree blocksTree ("Blocks");
    for (const auto& b : blocks)
    {
        juce::ValueTree bt ("Block");
        bt.setProperty ("id", b.id, nullptr);
        bt.setProperty ("type", static_cast<int>(b.type), nullptr);
        bt.setProperty ("start", b.startNorm, nullptr);
        bt.setProperty ("end", b.endNorm, nullptr);
        bt.setProperty ("p1", b.param1, nullptr);
        bt.setProperty ("p2", b.param2, nullptr);
        bt.setProperty ("mix", b.mix, nullptr);
        bt.setProperty ("lvl", b.levelDb, nullptr);
        bt.setProperty ("mode", b.mode, nullptr);
        bt.setProperty ("key", b.keyRoot, nullptr);
        blocksTree.addChild (bt, -1, nullptr);
    }
    root.addChild (blocksTree, -1, nullptr);

    juce::ValueTree volTree ("VolumeNodes");
    for (const auto& n : volumeNodes)
    {
        juce::ValueTree nt ("Node");
        nt.setProperty ("t", n.timeNorm, nullptr);
        nt.setProperty ("db", n.gainDb, nullptr);
        volTree.addChild (nt, -1, nullptr);
    }
    root.addChild (volTree, -1, nullptr);
    return root;
}

void CyberPainterEngine::loadTimelineState (const juce::ValueTree& state)
{
    if (! state.isValid() || ! state.hasType ("CyberPainterTimeline"))
        return;

    const juce::ScopedLock sl (dataLock);
    liveEffectType.store (juce::jlimit (0, kNumEffects - 1, static_cast<int>(state.getProperty ("liveEffect", 0))));

    blocks.clear();
    int maxId = 0;
    if (auto blocksTree = state.getChildWithName ("Blocks"); blocksTree.isValid())
    {
        for (int i = 0; i < blocksTree.getNumChildren(); ++i)
        {
            auto bt = blocksTree.getChild (i);
            EffectBlock b;
            b.id        = static_cast<int>(bt.getProperty ("id", i + 1));
            b.type      = static_cast<EffectType>(juce::jlimit (0, kNumEffects - 1, static_cast<int>(bt.getProperty ("type", 0))));
            b.startNorm = static_cast<float>(bt.getProperty ("start", 0.0f));
            b.endNorm   = static_cast<float>(bt.getProperty ("end", 0.25f));
            b.param1    = static_cast<float>(bt.getProperty ("p1", 0.5f));
            b.param2    = static_cast<float>(bt.getProperty ("p2", 0.5f));
            b.mix       = static_cast<float>(bt.getProperty ("mix", 1.0f));
            b.levelDb   = static_cast<float>(bt.getProperty ("lvl", 0.0f));
            b.mode      = static_cast<int>(bt.getProperty ("mode", 0));
            b.keyRoot   = static_cast<int>(bt.getProperty ("key", 0));
            blocks.push_back (b);
            if (b.id > maxId) maxId = b.id;
        }
    }
    nextBlockId = maxId + 1;
    selectedBlockId.store (blocks.empty() ? -1 : blocks.back().id);

    volumeNodes.clear();
    if (auto volTree = state.getChildWithName ("VolumeNodes"); volTree.isValid())
    {
        for (int i = 0; i < volTree.getNumChildren(); ++i)
        {
            auto nt = volTree.getChild (i);
            VolumeNode n;
            n.timeNorm = juce::jlimit (0.0f, 1.0f, static_cast<float>(nt.getProperty ("t", 0.0f)));
            n.gainDb   = juce::jlimit (-24.0f, 12.0f, static_cast<float>(nt.getProperty ("db", 0.0f)));
            volumeNodes.push_back (n);
        }
    }
    if (volumeNodes.empty())
    {
        volumeNodes.push_back ({ 0.0f, 0.0f });
        volumeNodes.push_back ({ 1.0f, 0.0f });
    }
}

} // namespace cyber
