/*
  ==============================================================================
    Don-Key Sampler — Hybrid Dual-Layer Sound Design Sampler
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <array>
#include <cstddef>

namespace donkey::dsp
{

/** Waveform shapes available for LFO 1 and LFO 2. */
enum class LfoShape : int
{
    Sine     = 0,
    Triangle = 1,
    Saw      = 2,
    Square   = 3,
    Random   = 4 ///< Sample & Hold
};

/** Selectable modulation targets for the Mod ADSR, LFOs, Envelope Follower and Macros. */
enum class ModTarget : int
{
    None             = 0,
    FilterCutoff     = 1, ///< Logarithmic octaves (-4..+4 oct)
    GranularPosition = 2, ///< Position offset (-0.5..+0.5)
    GranularGrainSize = 3, ///< Size offset (-200..+200 ms)
    GranularDensity  = 4, ///< Density offset (-50..+50 gr/s)
    GranularJitter   = 5, ///< Jitter offset (-0.5..+0.5)
    LayerAPitch      = 6, ///< Pitch offset (-12..+12 st)
    SaturationDrive  = 7, ///< Drive offset (-0.5..+0.5)
    Count            = 8
};

struct LfoParams
{
    LfoShape shape   = LfoShape::Sine;
    float rateHz     = 1.0f;
    float amount     = 0.0f; ///< -1..+1
    ModTarget target = ModTarget::None;
};

struct ModSourceConfig
{
    // ADSR 2 (Mod Envelope)
    float modEnvAttackMs  = 20.0f;
    float modEnvDecayMs   = 300.0f;
    float modEnvSustain   = 0.5f;
    float modEnvReleaseMs = 400.0f;
    float modEnvAmount    = 0.0f; ///< -1..+1
    ModTarget modEnvTarget = ModTarget::None;

    // 2 LFOs
    std::array<LfoParams, 2> lfos;

    // Envelope Follower
    float envFollowAttackMs  = 10.0f;
    float envFollowReleaseMs = 120.0f;
    float envFollowAmount    = 0.0f; ///< -1..+1
    ModTarget envFollowTarget = ModTarget::None;

    // 4 Assignable Macros
    struct MacroSlot
    {
        float value      = 0.0f; ///< 0..1
        float amount     = 0.0f; ///< -1..+1
        ModTarget target = ModTarget::None;
    };
    std::array<MacroSlot, 4> macros;
};

/**
 * Aggregated bipolar/scaled modulation offsets produced once per audio block
 * and applied to the synthesis engines, filter and master FX.
 */
struct ModulationOffsets
{
    float filterCutoffOctaves = 0.0f;
    float granularPosition    = 0.0f;
    float granularGrainSizeMs = 0.0f;
    float granularDensityHz   = 0.0f;
    float granularJitter      = 0.0f;
    float layerAPitchSt       = 0.0f;
    float saturationDrive     = 0.0f;
};

/**
 * Real-time modulation hub containing:
 * - ADSR 2 (Modulation Envelope)
 * - 2 LFOs (Sine, Triangle, Saw, Square, Random S&H)
 * - 1 Envelope Follower (tracks audio energy)
 * - 4 assignable Macro controls
 */
class ModulationMatrix
{
public:
    ModulationMatrix() = default;

    void prepare (double sampleRate);
    void reset() noexcept;

    void noteOn() noexcept;
    void noteOff() noexcept;

    /** Feeds the Envelope Follower with the audio buffer from the previous/current block. */
    void analyzeAudio (const juce::AudioBuffer<float>& buffer,
                       float attackMs,
                       float releaseMs) noexcept;

    /** Advances Mod ADSR and LFOs by `numSamples` and returns combined offsets. */
    ModulationOffsets advance (int numSamples, const ModSourceConfig& cfg) noexcept;

    float getModEnvValue() const noexcept      { return lastModEnv; }
    float getEnvFollowerValue() const noexcept { return envFollower; }
    float getLfoValue (std::size_t idx) const noexcept { return idx < 2 ? lastLfo[idx] : 0.0f; }

private:
    float tickLfo (std::size_t idx, const LfoParams& lfo, int numSamples) noexcept;
    static void accumulateTarget (ModulationOffsets& out, ModTarget target, float value) noexcept;

    double hostSampleRate = 44100.0;

    juce::ADSR modEnv;
    int heldNotes = 0;

    std::array<double, 2> lfoPhase { 0.0, 0.0 };
    std::array<float, 2> lfoHold   { 0.0f, 0.0f };
    std::array<float, 2> lastLfo   { 0.0f, 0.0f };
    float lastModEnv               = 0.0f;
    float envFollower              = 0.0f;

    juce::Random rng { 0x1A2B3C4D };
};

} // namespace donkey::dsp
