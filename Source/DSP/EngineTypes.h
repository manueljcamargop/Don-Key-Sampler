/*
  ==============================================================================
    Don-Key Sampler — Hybrid Dual-Layer Sound Design Sampler
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#pragma once

#include <cstddef>
#include <cstdint>

namespace donkey::dsp
{

/** Identifies the two parallel sound generation layers before the master filter/FX chain. */
enum class LayerID : std::size_t
{
    GranularA = 0, ///< Layer A: Asynchronous/synchronous granular synthesis engine (Phase 2).
    ClassicB  = 1, ///< Layer B: Traditional attack/loop sampler with classic repitch mode (Phase 3).
    Count     = 2
};

/** Processing specs passed down to DSP modules during prepareToPlay(). */
struct EngineSpec
{
    double sampleRate       = 44100.0;
    std::uint32_t blockSize = 512;
    std::uint32_t channels  = 2;
};

} // namespace donkey::dsp
