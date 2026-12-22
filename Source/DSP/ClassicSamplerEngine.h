/*
  ==============================================================================
    Don-Key Sampler — Hybrid Dual-Layer Sound Design Sampler
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>
#include <cstdint>

namespace donkey::dsp
{

/** Snapshot of Layer B (Classic / Attack Sampler) parameters for one audio block. */
struct ClassicSamplerParams
{
    float startNorm      = 0.0f;  ///< 0..1
    float endNorm        = 1.0f;  ///< 0..1
    bool loop            = false;
    float pitchSemitones = 0.0f;  ///< -24..+24 st
    bool classicRepitch  = true;  ///< true: tape-style speed change; false: keep original duration
    float pan            = 0.0f;  ///< -1 (L) .. +1 (R)

    // Shared Amp ADSR (ADSR 1)
    float attackMs  = 15.0f;
    float decayMs   = 250.0f;
    float sustain   = 0.8f;
    float releaseMs = 600.0f;
};

/** Lock-free telemetry for drawing Layer B's playhead in the UI. */
struct ClassicTelemetry
{
    std::atomic<float> playheadNorm   { 0.0f };
    std::atomic<int> numActiveVoices  { 0 };
};

/**
 * Layer B — Polyphonic classic / attack sampler.
 *
 * - Up to 8 MIDI voices with Hermite interpolation and constant-power stereo panning.
 * - Start / End window with optional Loop playback.
 * - Classic Repitch ON: pitch shifts via playback speed (tape/hardware sampler).
 * - Classic Repitch OFF: reads the buffer at its original speed (preserving duration)
 *   and applies a lightweight dual-tap Hann pitch shifter per voice.
 */
class ClassicSamplerEngine
{
public:
    static constexpr int kMaxVoices = 8;
    static constexpr int kRootNote  = 60;

    ClassicSamplerEngine() = default;

    void prepare (double sampleRate, int maxBlockSize);
    void reset() noexcept;

    void setParameters (const ClassicSamplerParams& newParams) noexcept;

    void noteOn (int midiNote, float velocity) noexcept;
    void noteOff (int midiNote) noexcept;
    void allNotesOff() noexcept;

    /**
     * ADDS Layer B audio into `output` (stereo or mono) for [startSample, startSample + numSamples).
     * Real-time safe (no locks, no allocations).
     */
    void render (juce::AudioBuffer<float>& output,
                 int startSample,
                 int numSamples,
                 const juce::AudioBuffer<float>* source,
                 double sourceSampleRate) noexcept;

    void publishTelemetry (ClassicTelemetry& telemetry) const noexcept;

    int getNumActiveVoices() const noexcept { return numActiveVoices; }

private:
    static constexpr int kShifterBufSize = 2048; // ~42 ms window @ 48 kHz (power of 2)
    static constexpr int kShifterMask    = kShifterBufSize - 1;

    struct Voice
    {
        bool playing             = false;
        int note                 = -1;
        int sourceLength         = 0;
        float velocity           = 0.0f;
        double readPos           = 0.0;
        std::uint64_t startOrder = 0;
        juce::ADSR envelope;

        // Lightweight time-preserving pitch shifter (used when classicRepitch == false)
        std::array<float, kShifterBufSize> shiftL {};
        std::array<float, kShifterBufSize> shiftR {};
        int shiftWritePos = 0;
        double shiftPhase = 0.0;

        void clearShifter() noexcept
        {
            shiftL.fill (0.0f);
            shiftR.fill (0.0f);
            shiftWritePos = 0;
            shiftPhase    = 0.0;
        }
    };

    void renderChunk (juce::AudioBuffer<float>& output,
                      int startSample,
                      int numSamples,
                      const juce::AudioBuffer<float>* source,
                      double sourceSampleRate) noexcept;

    void applyEnvelopeParameters() noexcept;

    std::array<Voice, kMaxVoices> voices;
    ClassicSamplerParams params;

    double hostSampleRate   = 44100.0;
    int maxBlock            = 512;
    std::uint64_t noteClock = 0;
    int numActiveVoices     = 0;
    float lastPlayheadNorm  = 0.0f;
};

} // namespace donkey::dsp
