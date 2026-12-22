/*
  ==============================================================================
    Don-Key Sampler — Hybrid Dual-Layer Sound Design Sampler
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#include "DSP/ModulationMatrix.h"

#include <algorithm>
#include <cmath>

namespace donkey::dsp
{

void ModulationMatrix::prepare (double sampleRate)
{
    hostSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    modEnv.setSampleRate (hostSampleRate);
    reset();
}

void ModulationMatrix::reset() noexcept
{
    modEnv.reset();
    heldNotes   = 0;
    lfoPhase    = { 0.0, 0.0 };
    lfoHold     = { 0.0f, 0.0f };
    lastLfo     = { 0.0f, 0.0f };
    lastModEnv  = 0.0f;
    envFollower = 0.0f;
}

void ModulationMatrix::noteOn() noexcept
{
    ++heldNotes;
    modEnv.noteOn();
}

void ModulationMatrix::noteOff() noexcept
{
    if (heldNotes > 0)
        --heldNotes;

    if (heldNotes == 0)
        modEnv.noteOff();
}

void ModulationMatrix::analyzeAudio (const juce::AudioBuffer<float>& buffer,
                                     float attackMs,
                                     float releaseMs) noexcept
{
    const int numSamples  = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0)
        return;

    const float atkCoeff = std::exp (-1.0f / std::max (1.0f, attackMs * 0.001f * static_cast<float> (hostSampleRate)));
    const float relCoeff = std::exp (-1.0f / std::max (1.0f, releaseMs * 0.001f * static_cast<float> (hostSampleRate)));

    const float* chL = buffer.getReadPointer (0);
    const float* chR = numChannels > 1 ? buffer.getReadPointer (1) : nullptr;

    float env = envFollower;
    for (int i = 0; i < numSamples; ++i)
    {
        const float absL = std::abs (chL[i]);
        const float absR = chR != nullptr ? std::abs (chR[i]) : absL;
        const float peak = std::max (absL, absR);
        const float coeff = peak > env ? atkCoeff : relCoeff;
        env = coeff * env + (1.0f - coeff) * peak;
    }

    envFollower = juce::jlimit (0.0f, 1.0f, env);
}

float ModulationMatrix::tickLfo (std::size_t idx, const LfoParams& lfo, int numSamples) noexcept
{
    const double rate  = juce::jlimit (0.05, 25.0, static_cast<double> (lfo.rateHz));
    const double delta = (rate * static_cast<double> (std::max (0, numSamples))) / hostSampleRate;

    double phase = lfoPhase[idx] + delta;
    if (phase >= 1.0)
    {
        phase = std::fmod (phase, 1.0);
        if (lfo.shape == LfoShape::Random)
            lfoHold[idx] = rng.nextFloat() * 2.0f - 1.0f;
    }
    lfoPhase[idx] = phase;

    float out = 0.0f;
    switch (lfo.shape)
    {
        case LfoShape::Sine:
            out = static_cast<float> (std::sin (juce::MathConstants<double>::twoPi * phase));
            break;
        case LfoShape::Triangle:
            out = static_cast<float> (phase < 0.5 ? (4.0 * phase - 1.0) : (3.0 - 4.0 * phase));
            break;
        case LfoShape::Saw:
            out = static_cast<float> (2.0 * phase - 1.0);
            break;
        case LfoShape::Square:
            out = phase < 0.5 ? 1.0f : -1.0f;
            break;
        case LfoShape::Random:
            out = lfoHold[idx];
            break;
    }

    lastLfo[idx] = out;
    return out;
}

void ModulationMatrix::accumulateTarget (ModulationOffsets& out, ModTarget target, float value) noexcept
{
    switch (target)
    {
        case ModTarget::FilterCutoff:
            out.filterCutoffOctaves += value * 4.0f;
            break;
        case ModTarget::GranularPosition:
            out.granularPosition += value * 0.5f;
            break;
        case ModTarget::GranularGrainSize:
            out.granularGrainSizeMs += value * 200.0f;
            break;
        case ModTarget::GranularDensity:
            out.granularDensityHz += value * 50.0f;
            break;
        case ModTarget::GranularJitter:
            out.granularJitter += value * 0.5f;
            break;
        case ModTarget::LayerAPitch:
            out.layerAPitchSt += value * 12.0f;
            break;
        case ModTarget::SaturationDrive:
            out.saturationDrive += value * 0.5f;
            break;
        case ModTarget::None:
        case ModTarget::Count:
        default:
            break;
    }
}

ModulationOffsets ModulationMatrix::advance (int numSamples, const ModSourceConfig& cfg) noexcept
{
    ModulationOffsets out;

    const juce::ADSR::Parameters adsr { std::max (0.0f, cfg.modEnvAttackMs) * 0.001f,
                                        std::max (0.0f, cfg.modEnvDecayMs) * 0.001f,
                                        juce::jlimit (0.0f, 1.0f, cfg.modEnvSustain),
                                        std::max (0.0f, cfg.modEnvReleaseMs) * 0.001f };
    modEnv.setParameters (adsr);

    float envVal = lastModEnv;
    for (int i = 0; i < numSamples; ++i)
        envVal = modEnv.getNextSample();
    lastModEnv = envVal;

    // 1) Mod ADSR (0..1)
    if (cfg.modEnvTarget != ModTarget::None)
        accumulateTarget (out, cfg.modEnvTarget, envVal * cfg.modEnvAmount);

    // 2) LFO 1 & LFO 2 (-1..+1)
    for (std::size_t i = 0; i < 2; ++i)
    {
        const float lfoVal = tickLfo (i, cfg.lfos[i], numSamples);
        if (cfg.lfos[i].target != ModTarget::None)
            accumulateTarget (out, cfg.lfos[i].target, lfoVal * cfg.lfos[i].amount);
    }

    // 3) Envelope Follower (0..1)
    if (cfg.envFollowTarget != ModTarget::None)
        accumulateTarget (out, cfg.envFollowTarget, envFollower * cfg.envFollowAmount);

    // 4) 4 Assignable Macros (0..1)
    for (const auto& macro : cfg.macros)
    {
        if (macro.target != ModTarget::None)
            accumulateTarget (out, macro.target, macro.value * macro.amount);
    }

    return out;
}

} // namespace donkey::dsp
