/*
  ==============================================================================
    Don-Key Sampler — Hybrid Dual-Layer Sound Design Sampler
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace donkey::params
{

//==============================================================================
// Layer A — Granular Engine Parameters
inline constexpr const char* layerAEnabled   = "layerA_enabled";
inline constexpr const char* layerAPosition  = "layerA_position";
inline constexpr const char* layerAGrainSize = "layerA_grainSize";
inline constexpr const char* layerADensity   = "layerA_density";
inline constexpr const char* layerAJitter    = "layerA_jitter";
inline constexpr const char* layerAPitch     = "layerA_pitch";
inline constexpr const char* layerAPan       = "layerA_pan";
inline constexpr const char* layerALevel     = "layerA_level";

//==============================================================================
// Layer B — Classic / Attack Sampler Parameters
inline constexpr const char* layerBEnabled   = "layerB_enabled";
inline constexpr const char* layerBStart     = "layerB_start";
inline constexpr const char* layerBEnd       = "layerB_end";
inline constexpr const char* layerBLoop      = "layerB_loop";
inline constexpr const char* layerBPitch     = "layerB_pitch";
inline constexpr const char* layerBRepitch   = "layerB_repitch";
inline constexpr const char* layerBPan       = "layerB_pan";
inline constexpr const char* layerBLevel     = "layerB_level";

//==============================================================================
// Amplitude Envelope (ADSR 1 — Amp)
inline constexpr const char* ampAttack       = "ampEnv_attack";
inline constexpr const char* ampDecay        = "ampEnv_decay";
inline constexpr const char* ampSustain      = "ampEnv_sustain";
inline constexpr const char* ampRelease      = "ampEnv_release";

//==============================================================================
// Global / Pedagogical Controls (Phase 1 Foundation)
inline constexpr const char* masterLevel     = "master_level";
inline constexpr const char* learningMode    = "ui_learningMode";

/** Builds the complete APVTS parameter layout for Phase 1 (Layer A + Layer B + Master). */
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

/** Returns a concise acoustic/DSP pedagogical explanation in Spanish for a given parameter ID. */
juce::String getPedagogicalTooltip (const juce::String& parameterID);

} // namespace donkey::params
