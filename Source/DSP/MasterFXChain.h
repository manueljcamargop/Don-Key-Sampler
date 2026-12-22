/*
  ==============================================================================
    Don-Key Sampler — Hybrid Dual-Layer Sound Design Sampler
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <array>
#include <vector>

namespace donkey::dsp
{

struct MasterFXParams
{
    // Saturation
    float satDrive = 0.0f; ///< 0..1
    float satMix   = 0.0f; ///< 0..1

    // Pitch Shifter
    float pitchSemitones = 0.0f; ///< -12..+12 st
    float pitchMix       = 0.0f; ///< 0..1

    // Short Metallic Delay (resonator/comb-like echo)
    float delayTimeMs   = 18.0f; ///< 1..60 ms
    float delayFeedback = 0.35f; ///< 0..0.92
    float delayMix      = 0.0f;  ///< 0..1

    // Reverb with Freeze
    float reverbSize    = 0.55f; ///< 0..1
    float reverbDamping = 0.45f; ///< 0..1
    float reverbMix     = 0.0f;  ///< 0..1
    bool reverbFreeze   = false;
};

/**
 * Master FX chain in strict sound-design order:
 * 1) Saturation (soft-clipping tanh with gain compensation)
 * 2) Pitch Shifter (dual-tap Hann-windowed stereo delay shifter)
 * 3) Short Metallic Delay (interpolated stereo feedback delay 1..60 ms)
 * 4) Reverb with Freeze (juce::dsp::Reverb)
 */
class MasterFXChain
{
public:
    MasterFXChain() = default;

    void prepare (double sampleRate, int maxBlockSize);
    void reset() noexcept;

    /** Processes stereo/mono buffer in-place. Real-time safe. */
    void process (juce::AudioBuffer<float>& buffer, const MasterFXParams& params) noexcept;

private:
    static constexpr int kShiftBufSize = 2048;
    static constexpr int kShiftMask    = kShiftBufSize - 1;

    void processSaturation (juce::AudioBuffer<float>& buffer, float drive, float mix) noexcept;
    void processPitchShifter (juce::AudioBuffer<float>& buffer, float semitones, float mix) noexcept;
    void processMetallicDelay (juce::AudioBuffer<float>& buffer, float timeMs, float feedback, float mix) noexcept;
    void processReverb (juce::AudioBuffer<float>& buffer, float size, float damping, float mix, bool freeze) noexcept;

    double hostSampleRate = 44100.0;

    // Pitch shifter state
    std::array<float, kShiftBufSize> shiftL {};
    std::array<float, kShiftBufSize> shiftR {};
    int shiftWritePos = 0;
    double shiftPhase = 0.0;

    // Short metallic delay line
    std::vector<float> delayL;
    std::vector<float> delayR;
    int delayWritePos = 0;
    juce::SmoothedValue<float> smoothedDelayMs;

    // Reverb
    juce::dsp::Reverb reverb;
    juce::dsp::Reverb::Parameters reverbParams;
};

} // namespace donkey::dsp
