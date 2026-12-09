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

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

namespace donkey::ui
{

/**
 * Drag-and-drop waveform loader card for a single layer (Granular A or Classic B).
 * Displays decoded file metadata + waveform overview and dispatches async loads to SampleManager.
 */
class SampleDropZoneComponent final : public juce::Component,
                                      public juce::FileDragAndDropTarget
{
public:
    SampleDropZoneComponent (core::SampleManager& manager,
                             dsp::LayerID targetLayer,
                             juce::String layerBadgeText,
                             juce::Colour accentColour);

    void refreshSnapshot();
    void setErrorText (const juce::String& errorText);

    void paint (juce::Graphics& g) override;
    void resized() override;

    // FileDragAndDropTarget
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray& files, int x, int y) override;
    void fileDragExit (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

private:
    void openFileChooser();

    core::SampleManager& sampleManager;
    dsp::LayerID layer;
    juce::String badge;
    juce::Colour accent;

    std::shared_ptr<const core::SampleData> currentSample;
    juce::String lastError;
    bool isDragHovering = false;

    juce::TextButton loadButton { "Cargar WAV / AIFF..." };
    std::unique_ptr<juce::FileChooser> activeChooser;
};

//==============================================================================
/**
 * Phase 1 Pedagogical Skeleton Editor:
 * - Explicit left-to-right signal flow header + Learning Mode toggle (physics tooltips).
 * - Layer A (Granular) & Layer B (Classic / Attack) panels bound to APVTS.
 * - Thread-safe WAV/AIFF/FLAC drag & drop + file browser wired to SampleManager.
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
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct LabeledKnob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<SliderAttachment> attachment;
    };

    void configureKnob (LabeledKnob& knob,
                        const juce::String& paramID,
                        const juce::String& titleText,
                        juce::Colour accentColour);

    void configureToggle (juce::ToggleButton& button,
                          std::unique_ptr<ButtonAttachment>& attachment,
                          const juce::String& paramID,
                          const juce::String& buttonText);

    void updateLearningModeState (bool enabled);

    // SampleManager::Listener
    void sampleLoadedOnMessageThread (dsp::LayerID layer) override;
    void sampleLoadFailedOnMessageThread (dsp::LayerID layer,
                                          const juce::String& errorMessage) override;

    // APVTS::Listener
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    DonKeySamplerAudioProcessor& processorRef;

    // Top Pedagogical Bar
    juce::ToggleButton learningModeToggle;
    std::unique_ptr<ButtonAttachment> learningModeAttachment;
    LabeledKnob masterLevelKnob;

    // Layer A — Granular Engine Controls
    SampleDropZoneComponent dropZoneA;
    juce::ToggleButton layerAEnableToggle;
    std::unique_ptr<ButtonAttachment> layerAEnableAttachment;
    LabeledKnob layerAPositionKnob;
    LabeledKnob layerAGrainSizeKnob;
    LabeledKnob layerADensityKnob;
    LabeledKnob layerAJitterKnob;
    LabeledKnob layerAPitchKnob;
    LabeledKnob layerAPanKnob;
    LabeledKnob layerALevelKnob;

    // Layer B — Classic / Attack Controls
    SampleDropZoneComponent dropZoneB;
    juce::ToggleButton layerBEnableToggle;
    std::unique_ptr<ButtonAttachment> layerBEnableAttachment;
    juce::ToggleButton layerBLoopToggle;
    std::unique_ptr<ButtonAttachment> layerBLoopAttachment;
    juce::ToggleButton layerBRepitchToggle;
    std::unique_ptr<ButtonAttachment> layerBRepitchAttachment;
    LabeledKnob layerBStartKnob;
    LabeledKnob layerBEndKnob;
    LabeledKnob layerBPitchKnob;
    LabeledKnob layerBPanKnob;
    LabeledKnob layerBLevelKnob;

    // Tooltip engine controlled by Modo Aprendizaje
    std::unique_ptr<juce::TooltipWindow> tooltipWindow;

    juce::Rectangle<int> topBarBounds;
    juce::Rectangle<int> layerACardBounds;
    juce::Rectangle<int> layerBCardBounds;
    juce::Rectangle<int> pipelineFooterBounds;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DonKeySamplerAudioProcessorEditor)
};

} // namespace donkey::ui
