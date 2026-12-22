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
#include "DSP/ClassicSamplerEngine.h"
#include "DSP/EngineTypes.h"
#include "DSP/FilterModule.h"
#include "DSP/GranularEngine.h"
#include "DSP/MasterFXChain.h"
#include "DSP/ModulationMatrix.h"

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

    /** Lock-free telemetry snapshots for the UI visualizers. */
    const dsp::GrainTelemetry& getGrainTelemetry() const noexcept     { return grainTelemetry; }
    const dsp::ClassicTelemetry& getClassicTelemetry() const noexcept { return classicTelemetry; }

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

        // Filter
        std::atomic<float>* filterMode      = nullptr;
        std::atomic<float>* filterCutoff    = nullptr;
        std::atomic<float>* filterResonance = nullptr;

        // Mod Envelope (ADSR 2)
        std::atomic<float>* modAttack       = nullptr;
        std::atomic<float>* modDecay        = nullptr;
        std::atomic<float>* modSustain      = nullptr;
        std::atomic<float>* modRelease      = nullptr;
        std::atomic<float>* modTarget       = nullptr;
        std::atomic<float>* modAmount       = nullptr;

        // LFOs
        std::atomic<float>* lfo1Shape       = nullptr;
        std::atomic<float>* lfo1Rate        = nullptr;
        std::atomic<float>* lfo1Target      = nullptr;
        std::atomic<float>* lfo1Amount      = nullptr;
        std::atomic<float>* lfo2Shape       = nullptr;
        std::atomic<float>* lfo2Rate        = nullptr;
        std::atomic<float>* lfo2Target      = nullptr;
        std::atomic<float>* lfo2Amount      = nullptr;

        // Envelope Follower
        std::atomic<float>* envFollowAttack  = nullptr;
        std::atomic<float>* envFollowRelease = nullptr;
        std::atomic<float>* envFollowTarget  = nullptr;
        std::atomic<float>* envFollowAmount  = nullptr;

        // 4 Macros
        std::atomic<float>* macro1Value     = nullptr;
        std::atomic<float>* macro1Target    = nullptr;
        std::atomic<float>* macro1Amount    = nullptr;
        std::atomic<float>* macro2Value     = nullptr;
        std::atomic<float>* macro2Target    = nullptr;
        std::atomic<float>* macro2Amount    = nullptr;
        std::atomic<float>* macro3Value     = nullptr;
        std::atomic<float>* macro3Target    = nullptr;
        std::atomic<float>* macro3Amount    = nullptr;
        std::atomic<float>* macro4Value     = nullptr;
        std::atomic<float>* macro4Target    = nullptr;
        std::atomic<float>* macro4Amount    = nullptr;

        // Master FX
        std::atomic<float>* fxSatDrive      = nullptr;
        std::atomic<float>* fxSatMix        = nullptr;
        std::atomic<float>* fxPitchSemi     = nullptr;
        std::atomic<float>* fxPitchMix      = nullptr;
        std::atomic<float>* fxDelayTime     = nullptr;
        std::atomic<float>* fxDelayFeedback = nullptr;
        std::atomic<float>* fxDelayMix      = nullptr;
        std::atomic<float>* fxReverbSize    = nullptr;
        std::atomic<float>* fxReverbDamping = nullptr;
        std::atomic<float>* fxReverbMix     = nullptr;
        std::atomic<float>* fxReverbFreeze  = nullptr;

        // Global
        std::atomic<float>* masterLevel     = nullptr;
        std::atomic<float>* learningMode    = nullptr;
    };

    const AtomicParameterRefs& getAtomicParams() const noexcept { return paramRefs; }

private:
    void bindAtomicParameterPointers();
    dsp::ModSourceConfig readModConfig() const noexcept;
    dsp::GranularParams readGranularParams (const dsp::ModulationOffsets& mod) const noexcept;
    dsp::ClassicSamplerParams readClassicParams() const noexcept;
    dsp::FilterParams readFilterParams (const dsp::ModulationOffsets& mod) const noexcept;
    dsp::MasterFXParams readMasterFXParams (const dsp::ModulationOffsets& mod) const noexcept;
    void handleMidiEvent (const juce::MidiMessage& message) noexcept;

    juce::AudioProcessorValueTreeState apvts;
    AtomicParameterRefs paramRefs;
    core::SampleManager sampleManager;
    dsp::EngineSpec currentSpec;

    dsp::GranularEngine granularEngine;
    dsp::ClassicSamplerEngine classicEngine;
    dsp::FilterModule filterModule;
    dsp::ModulationMatrix modMatrix;
    dsp::MasterFXChain masterFX;

    dsp::GrainTelemetry grainTelemetry;
    dsp::ClassicTelemetry classicTelemetry;

    juce::AudioBuffer<float> layerABuffer;
    juce::AudioBuffer<float> layerBBuffer;
    juce::AudioBuffer<float> mixBuffer;

    juce::SmoothedValue<float> layerAGain { 0.0f };
    juce::SmoothedValue<float> layerBGain { 0.0f };
    juce::SmoothedValue<float> masterGain { 1.0f };
    juce::MidiKeyboardState keyboardState;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DonKeySamplerAudioProcessor)
};

} // namespace donkey
