#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_data_structures/juce_data_structures.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_graphics/juce_graphics.h>
#include <array>
#include <atomic>
#include <vector>

namespace cyber
{

enum class EffectType : int
{
    Swell = 0,
    Stutter,
    Reverse,
    Tape,
    Delay,
    Reverb,
    Pan,
    Filter,
    Phone,
    Crush,
    Pitch,
    Gate,
    Doubler,
    Harmony,
    Count
};

static constexpr int kNumEffects = static_cast<int>(EffectType::Count);

struct EffectDescriptor
{
    EffectType type;
    const char* name;
    const char* subtitle;
    uint32_t colourHex;
    const char* param1Name;
    const char* param2Name;
    const char* modeLabel;
    const char* modeOptionA;
    const char* modeOptionB;
    const char* modeOptionC;
};

const EffectDescriptor& getEffectDescriptor (EffectType t);
juce::Colour getEffectColour (EffectType t);

struct EffectBlock
{
    int id = 0;
    EffectType type = EffectType::Tape;
    float startNorm = 0.0f;   // 0..1 relative to captured length
    float endNorm   = 0.25f;  // 0..1 relative to captured length
    float param1    = 0.5f;   // 0..1 contextual
    float param2    = 0.5f;   // 0..1 contextual
    float mix       = 1.0f;   // 0..1 wet/dry
    float levelDb   = 0.0f;   // -18..+12 dB
    int   mode      = 0;      // contextual mode (e.g., Stop/Start, LP/HP/BP, Scale)
    int   keyRoot   = 0;      // 0..11 (C..B) for Harmony
};

struct VolumeNode
{
    float timeNorm = 0.0f;    // 0..1
    float gainDb   = 0.0f;    // -24..+12 dB
};

enum class TransportMode : int
{
    Idle = 0,
    Capture,
    Play,
    Live
};

// Lightweight Hann-windowed dual-tap pitch shifter
class SimplePitchShifter
{
public:
    void prepare (double sr);
    void reset();
    float processSample (float input, float semitones);

private:
    static constexpr int kBufSize = 8192;
    static constexpr int kBufMask = kBufSize - 1;
    std::array<float, kBufSize> buffer {};
    int writePos = 0;
    float phase = 0.0f;
    double sampleRate = 44100.0;
};

class CyberPainterEngine
{
public:
    static constexpr int kMaxCaptureSeconds = 30;

    CyberPainterEngine();

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    void processBlock (juce::AudioBuffer<float>& buffer,
                       double hostBpm,
                       float inputGainDb,
                       float outputGainDb,
                       float smoothMs,
                       bool originalBypass);

    // Transport controls
    void setTransportMode (TransportMode mode);
    TransportMode getTransportMode() const { return static_cast<TransportMode>(transportMode.load()); }
    void startNewTake();
    void setPlayheadNorm (float norm);
    float getPlayheadNorm() const { return playheadNorm.load(); }

    // Capture info
    int getCapturedLengthSamples() const { return capturedLength.load(); }
    double getSampleRate() const { return currentSampleRate; }
    float getCapturedSeconds() const;
    void copyWaveformOverview (std::vector<float>& minL, std::vector<float>& maxL,
                               std::vector<float>& minR, std::vector<float>& maxR,
                               int numPoints) const;

    // Region / Block management (thread-safe)
    int addBlock (const EffectBlock& block);
    void updateBlock (const EffectBlock& block);
    void removeBlock (int blockId);
    void clearAllBlocks();
    std::vector<EffectBlock> getBlocksSnapshot() const;
    bool getBlockById (int blockId, EffectBlock& outBlock) const;
    int getCountForEffect (EffectType type) const;

    // Volume automation nodes (thread-safe)
    std::vector<VolumeNode> getVolumeNodesSnapshot() const;
    void setVolumeNodes (const std::vector<VolumeNode>& nodes);
    void resetVolumeNodes();
    static float evaluateVolumeDb (const std::vector<VolumeNode>& nodes, float timeNorm);

    // Live / Default parameters per effect type
    void setLiveEffectType (EffectType type);
    EffectType getLiveEffectType() const { return static_cast<EffectType>(liveEffectType.load()); }
    void setDefaultParamsForEffect (EffectType type, const EffectBlock& params);
    EffectBlock getDefaultParamsForEffect (EffectType type) const;

    // Offline render to WAV for Drag to DAW / Drag FX Only
    juce::File renderToTempWav (bool fxOnly, float smoothMs, double hostBpm, float outputGainDb);

    // Serialization for DAW state & presets
    juce::ValueTree saveTimelineState() const;
    void loadTimelineState (const juce::ValueTree& state);

    // Meters (lock-free atomics)
    std::atomic<float> inputPeakL  { 0.0f };
    std::atomic<float> inputPeakR  { 0.0f };
    std::atomic<float> outputPeakL { 0.0f };
    std::atomic<float> outputPeakR { 0.0f };
    std::atomic<int>   selectedBlockId { -1 };

private:
    struct DspState
    {
        // Delay line (stereo)
        static constexpr int kDelayMax = 192000;
        std::vector<float> delayL, delayR;
        int delayWritePos = 0;

        // Doubler line
        static constexpr int kDoublerMax = 8192;
        std::vector<float> dblL, dblR;
        int dblWritePos = 0;
        float dblPhase = 0.0f;

        // Reverb
        juce::Reverb reverb;

        // Filter & Phone
        juce::dsp::StateVariableTPTFilter<float> svfL, svfR;
        juce::dsp::StateVariableTPTFilter<float> phoneHpL, phoneHpR;
        juce::dsp::StateVariableTPTFilter<float> phoneLpL, phoneLpR;

        // Crush state
        float crushHoldL = 0.0f, crushHoldR = 0.0f;
        int crushCounter = 0;

        // Pitch & Harmony (3 stereo voices)
        SimplePitchShifter pitchL, pitchR;
        std::array<SimplePitchShifter, 3> harmL, harmR;

        // LFO & Envelope followers
        float panPhase = 0.0f;
        float gateEnv = 1.0f;
        float duckEnv = 0.0f;
        double tapeReadPos = 0.0;
        bool tapeActive = false;
        int lastTapeBlockId = -1;

        void prepare (double sr, int maxBlock);
        void reset();
    };

    void processSingleSampleWithEffect (float inL, float inR,
                                        float& outL, float& outR,
                                        const EffectBlock& blk,
                                        float localProgress,
                                        int playPosSample,
                                        int capLen,
                                        double bpm,
                                        DspState& state,
                                        const juce::AudioBuffer<float>& sourceBuf,
                                        bool isBufferPlayback);

    static float readInterpolated (const juce::AudioBuffer<float>& buf, int ch, double pos, int maxLen);
    static float softClip (float x);

    double currentSampleRate = 44100.0;
    int maxSamplesCapacity = 44100 * kMaxCaptureSeconds;

    juce::AudioBuffer<float> captureBuffer;
    std::atomic<int> capturedLength { 0 };
    std::atomic<int> captureWritePos { 0 };
    std::atomic<int> playheadSample { 0 };
    std::atomic<float> playheadNorm { 0.0f };
    std::atomic<int> transportMode { static_cast<int>(TransportMode::Idle) };
    std::atomic<int> liveEffectType { static_cast<int>(EffectType::Harmony) };

    mutable juce::CriticalSection dataLock;
    std::vector<EffectBlock> blocks;
    std::vector<VolumeNode> volumeNodes;
    std::array<EffectBlock, kNumEffects> defaultEffectParams;
    int nextBlockId = 1;

    DspState realtimeDsp;
    juce::SmoothedValue<float> smoothInGain;
    juce::SmoothedValue<float> smoothOutGain;
    juce::SmoothedValue<float> smoothVolAuto;
};

} // namespace cyber
