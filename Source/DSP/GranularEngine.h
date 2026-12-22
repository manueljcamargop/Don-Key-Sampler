/*
  ==============================================================================
    Don-Key Sampler — Hybrid Dual-Layer Sound Design Sampler
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#pragma once

#include "DSP/EngineTypes.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <array>
#include <atomic>
#include <cstdint>

namespace donkey::dsp
{

/** Snapshot of the granular parameters, read once per audio block from the APVTS. */
struct GranularParams
{
    float positionNorm   = 0.25f;  ///< 0..1 — where grains are born inside the sample.
    float grainSizeMs    = 80.0f;  ///< Duration of each grain (5..500 ms).
    float densityHz      = 20.0f;  ///< Grains emitted per second, per voice.
    float jitterNorm     = 0.10f;  ///< 0..1 — random scatter of position, timing and stereo.
    float pitchSemitones = 0.0f;   ///< Transposition inside each grain (time-independent).
    float pan            = 0.0f;   ///< -1 (L) .. +1 (R).

    // Amplitude envelope (ADSR 1) applied to every voice of the cloud.
    float attackMs  = 15.0f;
    float decayMs   = 250.0f;
    float sustain   = 0.8f;        ///< 0..1
    float releaseMs = 600.0f;
};

/**
 * Pre-computed Hann window: w(n) = 0.5 - 0.5 cos(2πn/N).
 * Pedagogical note: the Hann shape fades every grain in and out smoothly, so the
 * hard edges of the cut never produce clicks (spectral splatter).
 */
class HannWindowTable
{
public:
    static constexpr int kSize = 2048;

    HannWindowTable();

    /** phase in 0..1 → window gain 0..1 (linear interpolation between table points). */
    float lookup (float phase) const noexcept;

private:
    std::array<float, static_cast<std::size_t> (kSize + 1)> table {};
};

/**
 * Lock-free telemetry written by the audio thread after every block and read by
 * the UI at ~30 Hz to draw the grains moving over the waveform.
 * Relaxed per-grain atomics + a release/acquire counter: the UI may see a grain
 * from the previous block, which is visually irrelevant and never unsafe.
 */
struct GrainTelemetry
{
    static constexpr int kMaxGrains = 256;

    std::array<std::atomic<float>, kMaxGrains> positionNorm {};
    std::array<std::atomic<float>, kMaxGrains> amplitude {};
    std::array<std::atomic<float>, kMaxGrains> pan {};
    std::atomic<int> numActiveGrains { 0 };
    std::atomic<int> numActiveVoices { 0 };
    std::atomic<int> droppedGrains   { 0 };
};

/**
 * Layer A — Polyphonic asynchronous granular engine.
 *
 * - Up to 8 MIDI voices, each with its own ADSR and grain scheduler.
 * - A shared, pre-allocated pool of 256 grains (no allocations on the audio thread).
 * - Each grain reads the source with 4-point Hermite interpolation at its own speed
 *   (pitch ratio), so pitch is independent of the global Position (time).
 * - Stereo placement with a constant-power (-3 dB) pan law.
 */
class GranularEngine
{
public:
    static constexpr int kMaxGrains = GrainTelemetry::kMaxGrains;
    static constexpr int kMaxVoices = 8;
    static constexpr int kRootNote  = 60; ///< C3/C4 (MIDI 60) plays the sample at its original pitch.

    GranularEngine() = default;

    /** Allocates everything needed. Call from prepareToPlay(), never from the audio thread. */
    void prepare (double sampleRate, int maxBlockSize);
    void reset() noexcept;

    void setParameters (const GranularParams& newParams) noexcept;

    void noteOn (int midiNote, float velocity) noexcept;
    void noteOff (int midiNote) noexcept;
    void allNotesOff() noexcept;

    /**
     * ADDS the granular cloud into `output` (2 channels expected) for the range
     * [startSample, startSample + numSamples). Real-time safe.
     */
    void render (juce::AudioBuffer<float>& output,
                 int startSample,
                 int numSamples,
                 const juce::AudioBuffer<float>* source,
                 double sourceSampleRate) noexcept;

    /** Copies the active grain state into the lock-free telemetry for the UI. */
    void publishTelemetry (GrainTelemetry& telemetry) const noexcept;

    int getNumActiveGrains() const noexcept { return numActiveGrains; }
    int getNumActiveVoices() const noexcept { return numActiveVoices; }
    int getDroppedGrainCount() const noexcept { return droppedGrains; }

private:
    struct Voice
    {
        int note                     = -1;
        float velocity               = 0.0f;
        float lastEnvelope           = 0.0f;
        double samplesUntilNextGrain = 0.0;
        std::uint64_t startOrder     = 0;
        juce::ADSR envelope;
    };

    struct Grain
    {
        bool active      = false;
        int voice        = 0;
        int sourceLength = 0;
        int length       = 0;  ///< Grain duration in host samples.
        int age          = 0;
        int startDelay   = 0;  ///< Sample offset inside the current chunk where it starts.
        double readPos   = 0.0;
        double increment = 1.0;
        float gainL      = 0.0f;
        float gainR      = 0.0f;
        float panValue   = 0.0f;
    };

    void renderChunk (juce::AudioBuffer<float>& output,
                      int startSample,
                      int numSamples,
                      const juce::AudioBuffer<float>* source,
                      double sourceSampleRate) noexcept;

    void spawnGrain (int voiceIndex, int startDelay, int sourceLength, double sourceSampleRate) noexcept;
    double nextGrainInterval() noexcept;
    float bipolarRandom() noexcept;
    void applyEnvelopeParameters() noexcept;

    std::array<Voice, kMaxVoices> voices;
    std::array<Grain, kMaxGrains> grains;
    juce::AudioBuffer<float> envelopeBuffer; ///< kMaxVoices x maxBlock, per-sample voice envelopes.

    HannWindowTable window;
    juce::Random random { 0x0D0E4B };
    GranularParams params;

    double hostSampleRate   = 44100.0;
    int maxBlock            = 512;
    std::uint64_t noteClock = 0;
    int numActiveGrains     = 0;
    int numActiveVoices     = 0;
    int droppedGrains       = 0;
};

} // namespace donkey::dsp
