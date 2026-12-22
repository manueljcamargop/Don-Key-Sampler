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

/** Available filter topologies for the sound-design filter stage. */
enum class FilterMode : int
{
    Off      = 0,
    LowPass  = 1,
    HighPass = 2,
    Comb     = 3,
    Formant  = 4
};

struct FilterParams
{
    FilterMode mode = FilterMode::Off;
    float cutoffHz  = 12000.0f; ///< 20..20000 Hz
    float resonance = 0.15f;    ///< 0..1
};

/**
 * Multi-mode stereo filter stage supporting:
 * - Low-Pass & High-Pass (zero-delay feedback SVF, stable under fast modulation)
 * - Comb (interpolated feedback delay line: f = 1 / delayTime)
 * - Formant (3 parallel bandpass filters morphing across vowels A-E-I-O-U)
 */
class FilterModule
{
public:
    FilterModule() = default;

    void prepare (double sampleRate, int maxBlockSize);
    void reset() noexcept;

    /** Processes stereo/mono buffer in-place. Real-time safe. */
    void process (juce::AudioBuffer<float>& buffer, const FilterParams& params) noexcept;

private:
    static constexpr int kNumFormantBands = 3;

    double hostSampleRate = 44100.0;

    // SVF for LP / HP modes
    juce::dsp::StateVariableTPTFilter<float> svfFilter;

    // Parallel bandpass SVFs for Formant mode
    std::array<juce::dsp::StateVariableTPTFilter<float>, kNumFormantBands> formantFilters;

    // Feedback comb delay line (stereo)
    std::vector<float> combBufL;
    std::vector<float> combBufR;
    int combWritePos = 0;

    // Per-block smoothing
    juce::SmoothedValue<float> smoothedCutoff;
    juce::SmoothedValue<float> smoothedRes;

    FilterMode lastMode = FilterMode::Off;
};

} // namespace donkey::dsp
