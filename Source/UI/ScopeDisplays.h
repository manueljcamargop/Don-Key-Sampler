/*
  ==============================================================================
    Don-Key Sampler — Hybrid Dual-Layer Sound Design Sampler
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <atomic>

namespace donkey::ui
{

/**
 * Recessed studio scope drawing an ADSR envelope curve in real time from raw
 * APVTS atomics (Attack ms, Decay ms, Sustain %, Release ms).
 */
class AdsrScopeComponent final : public juce::Component,
                                 private juce::Timer
{
public:
    AdsrScopeComponent (const std::atomic<float>* attackMs,
                        const std::atomic<float>* decayMs,
                        const std::atomic<float>* sustainPct,
                        const std::atomic<float>* releaseMs,
                        juce::Colour accentColour);

    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;

    const std::atomic<float>* atk;
    const std::atomic<float>* dec;
    const std::atomic<float>* sus;
    const std::atomic<float>* rel;
    juce::Colour accent;

    float lastA = -1.0f, lastD = -1.0f, lastS = -1.0f, lastR = -1.0f;
};

//==============================================================================
/**
 * Recessed studio scope drawing the approximate magnitude response (20 Hz..20 kHz)
 * for Off, Low-Pass, High-Pass, Comb and Formant (with active vowel morph label).
 */
class FilterResponseScopeComponent final : public juce::Component,
                                           private juce::Timer
{
public:
    FilterResponseScopeComponent (const std::atomic<float>* modeParam,
                                  const std::atomic<float>* cutoffHz,
                                  const std::atomic<float>* resonancePct,
                                  juce::Colour accentColour);

    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;

    const std::atomic<float>* mode;
    const std::atomic<float>* cutoff;
    const std::atomic<float>* resonance;
    juce::Colour accent;

    float lastMode = -1.0f, lastCutoff = -1.0f, lastRes = -1.0f;
};

//==============================================================================
/**
 * Recessed studio scope drawing LFO waveform shape (Sine / Triangle / Saw / Square / Random)
 * with a live animated phase indicator dot moving at the LFO rate.
 */
class LfoWaveScopeComponent final : public juce::Component,
                                    private juce::Timer
{
public:
    LfoWaveScopeComponent (const std::atomic<float>* shapeParam,
                           const std::atomic<float>* rateHz,
                           juce::Colour accentColour);

    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;

    const std::atomic<float>* shape;
    const std::atomic<float>* rate;
    juce::Colour accent;

    float phase = 0.0f;
};

} // namespace donkey::ui
