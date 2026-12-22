/*
  ==============================================================================
    Don-Key Sampler — Hybrid Dual-Layer Sound Design Sampler
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#pragma once

#include "Core/PluginProcessor.h"
#include "Core/SampleManager.h"
#include "DSP/ClassicSamplerEngine.h"
#include "DSP/GranularEngine.h"
#include "UI/DonKeyLookAndFeel.h"
#include "UI/ScopeDisplays.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <atomic>
#include <memory>
#include <utility>
#include <vector>

namespace donkey::ui
{

/**
 * Scope-style drag-and-drop waveform loader card for Layer A (Granular) or Layer B (Classic).
 * - Layer A: draws Position playhead, Jitter scatter zone, and live grain particles.
 * - Layer B: draws shaded Start/End playback window and live Classic playhead.
 */
class SampleDropZoneComponent final : public juce::Component,
                                      public juce::FileDragAndDropTarget,
                                      private juce::Timer
{
public:
    SampleDropZoneComponent (core::SampleManager& manager,
                             dsp::LayerID targetLayer,
                             juce::String layerBadgeText,
                             juce::Colour accentColour);

    void refreshSnapshot();
    void setErrorText (const juce::String& errorText);

    void attachGranularTelemetry (const dsp::GrainTelemetry* telemetry,
                                  const std::atomic<float>* positionPercent,
                                  const std::atomic<float>* jitterPercent);

    void attachClassicTelemetry (const dsp::ClassicTelemetry* telemetry,
                                 const std::atomic<float>* startPercent,
                                 const std::atomic<float>* endPercent);

    void paint (juce::Graphics& g) override;
    void resized() override;

    // FileDragAndDropTarget
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray& files, int x, int y) override;
    void fileDragExit (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

private:
    void timerCallback() override;
    void openFileChooser();
    void rebuildWaveformCache();
    void paintGranularOverlay (juce::Graphics& g) const;
    void paintClassicOverlay (juce::Graphics& g) const;

    core::SampleManager& sampleManager;
    dsp::LayerID layer;
    juce::String badge;
    juce::Colour accent;

    std::shared_ptr<const core::SampleData> currentSample;
    juce::String lastError;
    bool isDragHovering = false;

    juce::Rectangle<int> waveArea;
    juce::Rectangle<int> infoArea;
    std::vector<std::pair<float, float>> waveformCache;

    // Layer A telemetry
    const dsp::GrainTelemetry* grainTelemetry = nullptr;
    const std::atomic<float>* positionParam   = nullptr;
    const std::atomic<float>* jitterParam     = nullptr;

    // Layer B telemetry
    const dsp::ClassicTelemetry* classicTelemetry = nullptr;
    const std::atomic<float>* startParam          = nullptr;
    const std::atomic<float>* endParam            = nullptr;

    juce::TextButton loadButton { "Cargar..." };
    std::unique_ptr<juce::FileChooser> activeChooser;
};

//==============================================================================
/**
 * Phase 4 "Estudio / Hardware Don-Key" Editor:
 * - Top bar: Don-Key logo + 4 big assignable Macros + Learning Mode + Master Level.
 * - Strict left-to-right flow: [1] Fuentes (A+B) → [2] Filtros & Modulación → [3] FX Master → Salida.
 * - Bottom strip: on-screen MIDI keyboard + pedagogical signal-flow footer.
 */
class DonKeySamplerAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                                private core::SampleManager::Listener,
                                                private juce::AudioProcessorValueTreeState::Listener
{
public:
    explicit DonKeySamplerAudioProcessorEditor (DonKeySamplerAudioProcessor&);
    ~DonKeySamplerAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment   = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment   = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    struct LabeledKnob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<SliderAttachment> attachment;
    };

    struct LabeledCombo
    {
        juce::ComboBox box;
        std::unique_ptr<ComboBoxAttachment> attachment;
    };

    void configureKnob (LabeledKnob& knob,
                        const juce::String& paramID,
                        const juce::String& titleText,
                        juce::Colour accentColour,
                        int textBoxWidth = 64);

    void configureToggle (juce::ToggleButton& button,
                          std::unique_ptr<ButtonAttachment>& attachment,
                          const juce::String& paramID,
                          const juce::String& buttonText,
                          juce::Colour ledColour);

    void configureCombo (LabeledCombo& combo,
                         const juce::String& paramID,
                         const juce::StringArray& items);

    void updateLearningModeState (bool enabled);

    // SampleManager::Listener
    void sampleLoadedOnMessageThread (dsp::LayerID layer) override;
    void sampleLoadFailedOnMessageThread (dsp::LayerID layer,
                                          const juce::String& errorMessage) override;

    // APVTS::Listener
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    DonKeySamplerAudioProcessor& processorRef;
    DonKeyLookAndFeel lookAndFeel;
    juce::Image logoImage;

    // Top bar: 4 Big Macros + Learning Mode + Master
    std::array<LabeledKnob, 4> macroKnobs;
    std::array<LabeledCombo, 4> macroTargets;
    juce::ToggleButton learningModeToggle;
    std::unique_ptr<ButtonAttachment> learningModeAttachment;
    LabeledKnob masterLevelKnob;

    // Column 1 — Layer A (Granular)
    SampleDropZoneComponent dropZoneA;
    juce::ToggleButton layerAEnableToggle;
    std::unique_ptr<ButtonAttachment> layerAEnableAttachment;
    LabeledKnob layerAPositionKnob, layerAGrainSizeKnob, layerADensityKnob, layerAJitterKnob;
    LabeledKnob layerAPitchKnob, layerAPanKnob, layerALevelKnob;

    // Column 1 — Layer B (Classic / Attack)
    SampleDropZoneComponent dropZoneB;
    juce::ToggleButton layerBEnableToggle, layerBLoopToggle, layerBRepitchToggle;
    std::unique_ptr<ButtonAttachment> layerBEnableAttachment, layerBLoopAttachment, layerBRepitchAttachment;
    LabeledKnob layerBStartKnob, layerBEndKnob, layerBPitchKnob, layerBPanKnob, layerBLevelKnob;

    // Column 2 — Filter
    FilterResponseScopeComponent filterScope;
    LabeledCombo filterModeCombo;
    LabeledKnob filterCutoffKnob, filterResKnob;

    // Column 2 — Amp ADSR (ADSR 1)
    AdsrScopeComponent ampEnvScope;
    LabeledKnob ampAttackKnob, ampDecayKnob, ampSustainKnob, ampReleaseKnob;

    // Column 2 — Modulation (ADSR 2, LFO 1/2, Env Follower)
    AdsrScopeComponent modEnvScope;
    LabeledKnob modAttackKnob, modDecayKnob, modSustainKnob, modReleaseKnob, modAmountKnob;
    LabeledCombo modTargetCombo;

    LfoWaveScopeComponent lfo1Scope;
    LabeledCombo lfo1ShapeCombo, lfo1TargetCombo;
    LabeledKnob lfo1RateKnob, lfo1AmountKnob;

    LfoWaveScopeComponent lfo2Scope;
    LabeledCombo lfo2ShapeCombo, lfo2TargetCombo;
    LabeledKnob lfo2RateKnob, lfo2AmountKnob;

    LabeledKnob envFollowAttackKnob, envFollowReleaseKnob, envFollowAmountKnob;
    LabeledCombo envFollowTargetCombo;

    // Column 3 — Master FX Chain
    LabeledKnob fxSatDriveKnob, fxSatMixKnob;
    LabeledKnob fxPitchSemiKnob, fxPitchMixKnob;
    LabeledKnob fxDelayTimeKnob, fxDelayFeedbackKnob, fxDelayMixKnob;
    LabeledKnob fxReverbSizeKnob, fxReverbDampingKnob, fxReverbMixKnob;
    juce::ToggleButton fxReverbFreezeToggle;
    std::unique_ptr<ButtonAttachment> fxReverbFreezeAttachment;

    // Bottom MIDI keyboard + tooltips
    juce::MidiKeyboardComponent keyboardComponent;
    std::unique_ptr<juce::TooltipWindow> tooltipWindow;

    // Layout rects for rack panel painting
    juce::Rectangle<int> topBarBounds;
    juce::Rectangle<int> layerABounds;
    juce::Rectangle<int> layerBBounds;
    juce::Rectangle<int> filterBounds;
    juce::Rectangle<int> ampEnvBounds;
    juce::Rectangle<int> modBounds;
    juce::Rectangle<int> fxBounds;
    juce::Rectangle<int> footerBounds;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DonKeySamplerAudioProcessorEditor)
};

} // namespace donkey::ui
