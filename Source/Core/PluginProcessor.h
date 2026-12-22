/*
  ==============================================================================
    Don-Key Sampler — Hybrid Dual-Layer Sound Design Sampler
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#pragma once

#include "Core/ParameterLayout.h"
#include "Core/SampleManager.h"
#include "DSP/EngineTypes.h"
#include "DSP/GranularEngine.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>

namespace donkey
{

class DonKeySamplerAudioProcessor final : public juce::AudioProcessor
{
public:
    DonKeySamplerAudioProcessor();
    ~DonKeySamplerAudioProcessor() override;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    //==========================================================================
    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    //==========================================================================
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    //==========================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    juce::AudioProcessorValueTreeState& getAPVTS() noexcept             { return apvts; }
    const juce::AudioProcessorValueTreeState& getAPVTS() const noexcept { return apvts; }

    core::SampleManager& getSampleManager() noexcept             { return sampleManager; }
    const core::SampleManager& getSampleManager() const noexcept { return sampleManager; }

    /** On-screen keyboard state (merged into the incoming MIDI in processBlock). */
    juce::MidiKeyboardState& getKeyboardState() noexcept { return keyboardState; }

    /** Lock-free grain snapshot for the waveform/grain visualizer. */
    const dsp::GrainTelemetry& getGrainTelemetry() const noexcept { return grainTelemetry; }

    /** Lock-free cached atomic parameter pointers for real-time DSP access. */
    struct AtomicParameterRefs
    {
        // Layer A (Granular)
        std::atomic<float>* layerAEnabled   = nullptr;
        std::atomic<float>* layerAPosition  = nullptr;
        std::atomic<float>* layerAGrainSize = nullptr;
        std::atomic<float>* layerADensity   = nullptr;
        std::atomic<float>* layerAJitter    = nullptr;
        std::atomic<float>* layerAPitch     = nullptr;
        std::atomic<float>* layerAPan       = nullptr;
        std::atomic<float>* layerALevel     = nullptr;

        // Layer B (Classic / Attack)
        std::atomic<float>* layerBEnabled   = nullptr;
        std::atomic<float>* layerBStart     = nullptr;
        std::atomic<float>* layerBEnd       = nullptr;
        std::atomic<float>* layerBLoop      = nullptr;
        std::atomic<float>* layerBPitch     = nullptr;
        std::atomic<float>* layerBRepitch   = nullptr;
        std::atomic<float>* layerBPan       = nullptr;
        std::atomic<float>* layerBLevel     = nullptr;

        // Amp Envelope (ADSR 1)
        std::atomic<float>* ampAttack       = nullptr;
        std::atomic<float>* ampDecay        = nullptr;
        std::atomic<float>* ampSustain      = nullptr;
        std::atomic<float>* ampRelease      = nullptr;

        // Global
        std::atomic<float>* masterLevel     = nullptr;
        std::atomic<float>* learningMode    = nullptr;
    };

    const AtomicParameterRefs& getAtomicParams() const noexcept { return paramRefs; }

private:
    void bindAtomicParameterPointers();
    dsp::GranularParams readGranularParams() const noexcept;
    void handleMidiEvent (const juce::MidiMessage& message) noexcept;

    juce::AudioProcessorValueTreeState apvts;
    AtomicParameterRefs paramRefs;
    core::SampleManager sampleManager;
    dsp::EngineSpec currentSpec;

    dsp::GranularEngine granularEngine;
    dsp::GrainTelemetry grainTelemetry;
    juce::AudioBuffer<float> layerABuffer;
    juce::SmoothedValue<float> layerAGain { 0.0f };
    juce::SmoothedValue<float> masterGain { 1.0f };
    juce::MidiKeyboardState keyboardState;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DonKeySamplerAudioProcessor)
};

} // namespace donkey
