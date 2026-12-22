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
// Filter Stage (Phase 3: Off / LP / HP / Comb / Formant)
inline constexpr const char* filterMode      = "filter_mode";
inline constexpr const char* filterCutoff    = "filter_cutoff";
inline constexpr const char* filterResonance = "filter_resonance";

//==============================================================================
// Modulation Envelope (ADSR 2 — Mod)
inline constexpr const char* modAttack       = "modEnv_attack";
inline constexpr const char* modDecay        = "modEnv_decay";
inline constexpr const char* modSustain      = "modEnv_sustain";
inline constexpr const char* modRelease      = "modEnv_release";
inline constexpr const char* modTarget       = "modEnv_target";
inline constexpr const char* modAmount       = "modEnv_amount";

//==============================================================================
// LFO 1 & LFO 2
inline constexpr const char* lfo1Shape       = "lfo1_shape";
inline constexpr const char* lfo1Rate        = "lfo1_rate";
inline constexpr const char* lfo1Target      = "lfo1_target";
inline constexpr const char* lfo1Amount      = "lfo1_amount";

inline constexpr const char* lfo2Shape       = "lfo2_shape";
inline constexpr const char* lfo2Rate        = "lfo2_rate";
inline constexpr const char* lfo2Target      = "lfo2_target";
inline constexpr const char* lfo2Amount      = "lfo2_amount";

//==============================================================================
// Envelope Follower
inline constexpr const char* envFollowAttack  = "envFollow_attack";
inline constexpr const char* envFollowRelease = "envFollow_release";
inline constexpr const char* envFollowTarget  = "envFollow_target";
inline constexpr const char* envFollowAmount  = "envFollow_amount";

//==============================================================================
// 4 Assignable Macros
inline constexpr const char* macro1Value     = "macro1_value";
inline constexpr const char* macro1Target    = "macro1_target";
inline constexpr const char* macro1Amount    = "macro1_amount";

inline constexpr const char* macro2Value     = "macro2_value";
inline constexpr const char* macro2Target    = "macro2_target";
inline constexpr const char* macro2Amount    = "macro2_amount";

inline constexpr const char* macro3Value     = "macro3_value";
inline constexpr const char* macro3Target    = "macro3_target";
inline constexpr const char* macro3Amount    = "macro3_amount";

inline constexpr const char* macro4Value     = "macro4_value";
inline constexpr const char* macro4Target    = "macro4_target";
inline constexpr const char* macro4Amount    = "macro4_amount";

//==============================================================================
// Master FX Chain (Saturation, Pitch Shifter, Metallic Delay, Freeze Reverb)
inline constexpr const char* fxSatDrive      = "fx_sat_drive";
inline constexpr const char* fxSatMix        = "fx_sat_mix";
inline constexpr const char* fxPitchSemi     = "fx_pitch_semitones";
inline constexpr const char* fxPitchMix      = "fx_pitch_mix";
inline constexpr const char* fxDelayTime     = "fx_delay_time";
inline constexpr const char* fxDelayFeedback = "fx_delay_feedback";
inline constexpr const char* fxDelayMix      = "fx_delay_mix";
inline constexpr const char* fxReverbSize    = "fx_reverb_size";
inline constexpr const char* fxReverbDamping = "fx_reverb_damping";
inline constexpr const char* fxReverbMix     = "fx_reverb_mix";
inline constexpr const char* fxReverbFreeze  = "fx_reverb_freeze";

//==============================================================================
// Global / Pedagogical Controls
inline constexpr const char* masterLevel     = "master_level";
inline constexpr const char* learningMode    = "ui_learningMode";

/** Builds the complete APVTS parameter layout (66 parameters). */
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

/** Returns a concise acoustic/DSP pedagogical explanation in Spanish for a given parameter ID. */
juce::String getPedagogicalTooltip (const juce::String& parameterID);

/** Shared choice label lists for UI combo boxes and APVTS parameters. */
juce::StringArray getFilterModeChoices();
juce::StringArray getLfoShapeChoices();
juce::StringArray getModTargetChoices();

} // namespace donkey::params
