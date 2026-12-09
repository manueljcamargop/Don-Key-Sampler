/*
  ==============================================================================
    Don-Key Sampler — Hybrid Dual-Layer Sound Design Sampler
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#include "UI/PluginEditor.h"
#include "Core/ParameterLayout.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace donkey::ui
{

namespace
{
    const juce::Colour kBgDark        { 0xff11151c };
    const juce::Colour kCardBg        { 0xff1a202c };
    const juce::Colour kCardBorder    { 0xff2d3748 };
    const juce::Colour kAccentLayerA  { 0xff38bdf8 }; // Cyan — Granular Cloud
    const juce::Colour kAccentLayerB  { 0xfff59e0b }; // Amber — Classic / Transient
    const juce::Colour kAccentMaster  { 0xffa78bfa }; // Lavender — Pedagogical / Master
    const juce::Colour kTextPrimary   { 0xfff1f5f9 };
    const juce::Colour kTextSecondary { 0xff94a3b8 };
}

//==============================================================================
SampleDropZoneComponent::SampleDropZoneComponent (core::SampleManager& manager,
                                                  dsp::LayerID targetLayer,
                                                  juce::String layerBadgeText,
                                                  juce::Colour accentColour)
    : sampleManager (manager),
      layer (targetLayer),
      badge (std::move (layerBadgeText)),
      accent (accentColour)
{
    loadButton.setColour (juce::TextButton::buttonColourId, kCardBorder);
    loadButton.setColour (juce::TextButton::textColourOffId, kTextPrimary);
    loadButton.onClick = [this] { openFileChooser(); };
    addAndMakeVisible (loadButton);

    refreshSnapshot();
}

void SampleDropZoneComponent::refreshSnapshot()
{
    currentSample = sampleManager.getSampleSnapshotForUI (layer);
    lastError.clear();
    repaint();
}

void SampleDropZoneComponent::setErrorText (const juce::String& errorText)
{
    lastError = errorText;
    repaint();
}

void SampleDropZoneComponent::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (1.0f);

    g.setColour (isDragHovering ? accent.withAlpha (0.18f) : juce::Colour (0xff131822));
    g.fillRoundedRectangle (bounds, 8.0f);

    g.setColour (isDragHovering ? accent : kCardBorder);
    g.drawRoundedRectangle (bounds, 8.0f, isDragHovering ? 2.0f : 1.2f);

    auto inner = getLocalBounds().reduced (12, 8);
    auto headerRow = inner.removeFromTop (24);
    headerRow.removeFromRight (156); // button space

    g.setColour (accent);
    g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    g.drawText (badge, headerRow, juce::Justification::centredLeft, true);

    auto waveArea = inner.reduced (2, 4);

    if (lastError.isNotEmpty())
    {
        g.setColour (juce::Colours::indianred);
        g.setFont (juce::FontOptions (12.5f));
        g.drawFittedText (lastError, waveArea, juce::Justification::centred, 2);
        return;
    }

    if (currentSample == nullptr || currentSample->numSamples <= 0)
    {
        g.setColour (kTextSecondary);
        g.setFont (juce::FontOptions (13.0f));
        g.drawFittedText ("Arrastra aquí un archivo WAV / AIFF / FLAC o pulsa \"Cargar...\"",
                          waveArea,
                          juce::Justification::centred,
                          2);
        return;
    }

    // Draw lightweight waveform overview from immutable SampleData buffer
    const auto infoRow = waveArea.removeFromBottom (18);

    if (waveArea.getWidth() > 8 && waveArea.getHeight() > 10)
    {
        juce::Path wavePath;
        const int width          = waveArea.getWidth();
        const int totalSamples   = currentSample->numSamples;
        const float* readPtr     = currentSample->buffer.getReadPointer (0);
        const float midY         = static_cast<float> (waveArea.getCentreY());
        const float halfHeight   = static_cast<float> (waveArea.getHeight()) * 0.45f;
        const int samplesPerBin  = std::max (1, totalSamples / width);

        for (int x = 0; x < width; ++x)
        {
            const int startSample = std::min (totalSamples - 1, x * samplesPerBin);
            const int count       = std::min (samplesPerBin, totalSamples - startSample);

            float minVal = 0.0f;
            float maxVal = 0.0f;
            for (int i = 0; i < count; ++i)
            {
                const float s = readPtr[startSample + i];
                minVal = std::min (minVal, s);
                maxVal = std::max (maxVal, s);
            }

            const float px = static_cast<float> (waveArea.getX() + x);
            wavePath.startNewSubPath (px, midY - maxVal * halfHeight);
            wavePath.lineTo (px, midY - minVal * halfHeight);
        }

        g.setColour (accent.withAlpha (0.85f));
        g.strokePath (wavePath, juce::PathStrokeType (1.15f));
    }

    const juce::String meta = currentSample->fileName
        + "  |  " + juce::String (currentSample->durationSeconds, 2) + " s"
        + "  |  " + juce::String (currentSample->sampleRate / 1000.0, 1) + " kHz"
        + "  |  " + (currentSample->numChannels == 2 ? "Stereo" : "Mono");

    g.setColour (kTextSecondary);
    g.setFont (juce::FontOptions (11.5f));
    g.drawText (meta, infoRow, juce::Justification::centredLeft, true);
}

void SampleDropZoneComponent::resized()
{
    auto inner = getLocalBounds().reduced (10, 8);
    auto top   = inner.removeFromTop (24);
    loadButton.setBounds (top.removeFromRight (148));
}

bool SampleDropZoneComponent::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& path : files)
    {
        if (sampleManager.isSupportedAudioFile (juce::File (path)))
            return true;
    }
    return false;
}

void SampleDropZoneComponent::fileDragEnter (const juce::StringArray& /*files*/, int /*x*/, int /*y*/)
{
    isDragHovering = true;
    repaint();
}

void SampleDropZoneComponent::fileDragExit (const juce::StringArray& /*files*/)
{
    isDragHovering = false;
    repaint();
}

void SampleDropZoneComponent::filesDropped (const juce::StringArray& files, int /*x*/, int /*y*/)
{
    isDragHovering = false;

    for (const auto& path : files)
    {
        const juce::File candidate (path);
        if (sampleManager.isSupportedAudioFile (candidate))
        {
            sampleManager.loadSampleFromFileAsync (layer, candidate);
            break;
        }
    }
    repaint();
}

void SampleDropZoneComponent::openFileChooser()
{
    activeChooser = std::make_unique<juce::FileChooser> (
        "Seleccionar muestra de audio (WAV / AIFF / FLAC)",
        juce::File{},
        sampleManager.getWildcardForSupportedFormats());

    const int chooserFlags = juce::FileBrowserComponent::openMode
                           | juce::FileBrowserComponent::canSelectFiles;

    activeChooser->launchAsync (chooserFlags, [this] (const juce::FileChooser& fc)
    {
        const juce::File chosen = fc.getResult();
        if (chosen.existsAsFile())
            sampleManager.loadSampleFromFileAsync (layer, chosen);
    });
}

//==============================================================================
DonKeySamplerAudioProcessorEditor::DonKeySamplerAudioProcessorEditor (DonKeySamplerAudioProcessor& p)
    : AudioProcessorEditor (&p),
      processorRef (p),
      dropZoneA (p.getSampleManager(),
                 dsp::LayerID::GranularA,
                 "MUESTRA CAPA A (MOTOR GRANULAR)",
                 kAccentLayerA),
      dropZoneB (p.getSampleManager(),
                 dsp::LayerID::ClassicB,
                 "MUESTRA CAPA B (SAMPLER CLASICO / ATAQUE)",
                 kAccentLayerB)
{
    // Top Pedagogical Header Controls
    configureToggle (learningModeToggle,
                     learningModeAttachment,
                     params::learningMode,
                     "Modo Aprendizaje (Tooltips Fisicos)");
    configureKnob (masterLevelKnob, params::masterLevel, "Master", kAccentMaster);

    // Layer A — Granular Controls
    addAndMakeVisible (dropZoneA);
    configureToggle (layerAEnableToggle, layerAEnableAttachment, params::layerAEnabled, "Capa A Activa");
    configureKnob (layerAPositionKnob,  params::layerAPosition,  "Position",   kAccentLayerA);
    configureKnob (layerAGrainSizeKnob, params::layerAGrainSize, "Grain Size", kAccentLayerA);
    configureKnob (layerADensityKnob,   params::layerADensity,   "Density",    kAccentLayerA);
    configureKnob (layerAJitterKnob,    params::layerAJitter,    "Jitter",     kAccentLayerA);
    configureKnob (layerAPitchKnob,     params::layerAPitch,     "Pitch",      kAccentLayerA);
    configureKnob (layerAPanKnob,       params::layerAPan,       "Pan",        kAccentLayerA);
    configureKnob (layerALevelKnob,     params::layerALevel,     "Level",      kAccentLayerA);

    // Layer B — Classic / Attack Controls
    addAndMakeVisible (dropZoneB);
    configureToggle (layerBEnableToggle,  layerBEnableAttachment,  params::layerBEnabled, "Capa B Activa");
    configureToggle (layerBLoopToggle,    layerBLoopAttachment,    params::layerBLoop,    "Loop");
    configureToggle (layerBRepitchToggle, layerBRepitchAttachment, params::layerBRepitch, "Repitch Clasico");
    configureKnob (layerBStartKnob, params::layerBStart, "Start", kAccentLayerB);
    configureKnob (layerBEndKnob,   params::layerBEnd,   "End",   kAccentLayerB);
    configureKnob (layerBPitchKnob, params::layerBPitch, "Pitch", kAccentLayerB);
    configureKnob (layerBPanKnob,   params::layerBPan,   "Pan",   kAccentLayerB);
    configureKnob (layerBLevelKnob, params::layerBLevel, "Level", kAccentLayerB);

    processorRef.getSampleManager().addListener (this);
    processorRef.getAPVTS().addParameterListener (params::learningMode, this);

    const bool learningActive = processorRef.getAtomicParams().learningMode->load() >= 0.5f;
    updateLearningModeState (learningActive);

    setResizable (true, true);
    setResizeLimits (920, 560, 1920, 1200);
    setSize (1040, 620);
}

DonKeySamplerAudioProcessorEditor::~DonKeySamplerAudioProcessorEditor()
{
    processorRef.getAPVTS().removeParameterListener (params::learningMode, this);
    processorRef.getSampleManager().removeListener (this);
}

void DonKeySamplerAudioProcessorEditor::configureKnob (LabeledKnob& knob,
                                                       const juce::String& paramID,
                                                       const juce::String& titleText,
                                                       juce::Colour accentColour)
{
    knob.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    knob.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 78, 18);
    knob.slider.setColour (juce::Slider::rotarySliderFillColourId, accentColour);
    knob.slider.setColour (juce::Slider::thumbColourId, kTextPrimary);
    knob.slider.setColour (juce::Slider::textBoxTextColourId, kTextPrimary);
    knob.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    knob.slider.setTooltip (params::getPedagogicalTooltip (paramID));
    addAndMakeVisible (knob.slider);

    knob.label.setText (titleText, juce::dontSendNotification);
    knob.label.setJustificationType (juce::Justification::centred);
    knob.label.setColour (juce::Label::textColourId, kTextSecondary);
    knob.label.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    knob.label.setTooltip (params::getPedagogicalTooltip (paramID));
    addAndMakeVisible (knob.label);

    knob.attachment = std::make_unique<SliderAttachment> (processorRef.getAPVTS(), paramID, knob.slider);
}

void DonKeySamplerAudioProcessorEditor::configureToggle (juce::ToggleButton& button,
                                                         std::unique_ptr<ButtonAttachment>& attachment,
                                                         const juce::String& paramID,
                                                         const juce::String& buttonText)
{
    button.setButtonText (buttonText);
    button.setColour (juce::ToggleButton::textColourId, kTextPrimary);
    button.setColour (juce::ToggleButton::tickColourId, kAccentMaster);
    button.setTooltip (params::getPedagogicalTooltip (paramID));
    addAndMakeVisible (button);

    attachment = std::make_unique<ButtonAttachment> (processorRef.getAPVTS(), paramID, button);
}

void DonKeySamplerAudioProcessorEditor::updateLearningModeState (bool enabled)
{
    if (enabled && tooltipWindow == nullptr)
        tooltipWindow = std::make_unique<juce::TooltipWindow> (this, 350);
    else if (! enabled && tooltipWindow != nullptr)
        tooltipWindow.reset();
}

void DonKeySamplerAudioProcessorEditor::sampleLoadedOnMessageThread (dsp::LayerID layer)
{
    if (layer == dsp::LayerID::GranularA)
        dropZoneA.refreshSnapshot();
    else if (layer == dsp::LayerID::ClassicB)
        dropZoneB.refreshSnapshot();
}

void DonKeySamplerAudioProcessorEditor::sampleLoadFailedOnMessageThread (dsp::LayerID layer,
                                                                         const juce::String& errorMessage)
{
    if (layer == dsp::LayerID::GranularA)
        dropZoneA.setErrorText (errorMessage);
    else if (layer == dsp::LayerID::ClassicB)
        dropZoneB.setErrorText (errorMessage);
}

void DonKeySamplerAudioProcessorEditor::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == params::learningMode)
    {
        const bool enabled = (newValue >= 0.5f);
        juce::MessageManager::callAsync ([safeThis = juce::Component::SafePointer<DonKeySamplerAudioProcessorEditor> (this), enabled]
        {
            if (safeThis != nullptr)
                safeThis->updateLearningModeState (enabled);
        });
    }
}

void DonKeySamplerAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBgDark);

    // Top Header Bar
    g.setColour (kCardBg);
    g.fillRoundedRectangle (topBarBounds.toFloat(), 10.0f);
    g.setColour (kCardBorder);
    g.drawRoundedRectangle (topBarBounds.toFloat(), 10.0f, 1.2f);

    auto titleArea = topBarBounds.reduced (18, 10);
    g.setColour (kTextPrimary);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("DON-KEY SAMPLER", titleArea.removeFromTop (26), juce::Justification::centredLeft, true);

    g.setColour (kTextSecondary);
    g.setFont (juce::FontOptions (12.5f));
    g.drawText ("Laboratorio Hibrido de Diseno Sonoro  |  Fase 1: Arquitectura APVTS + SampleManager Thread-Safe",
                titleArea,
                juce::Justification::centredLeft,
                true);

    // Layer A Card
    g.setColour (kCardBg);
    g.fillRoundedRectangle (layerACardBounds.toFloat(), 10.0f);
    g.setColour (kAccentLayerA.withAlpha (0.45f));
    g.drawRoundedRectangle (layerACardBounds.toFloat(), 10.0f, 1.4f);

    g.setColour (kAccentLayerA);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText ("CAPA A  —  MOTOR GRANULAR",
                layerACardBounds.reduced (16, 12).removeFromTop (24),
                juce::Justification::centredLeft,
                true);

    // Layer B Card
    g.setColour (kCardBg);
    g.fillRoundedRectangle (layerBCardBounds.toFloat(), 10.0f);
    g.setColour (kAccentLayerB.withAlpha (0.45f));
    g.drawRoundedRectangle (layerBCardBounds.toFloat(), 10.0f, 1.4f);

    g.setColour (kAccentLayerB);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText ("CAPA B  —  SAMPLER CLASICO / ATAQUE",
                layerBCardBounds.reduced (16, 12).removeFromTop (24),
                juce::Justification::centredLeft,
                true);

    // Pedagogical Left-to-Right Signal Flow Footer
    g.setColour (kCardBg);
    g.fillRoundedRectangle (pipelineFooterBounds.toFloat(), 8.0f);
    g.setColour (kCardBorder);
    g.drawRoundedRectangle (pipelineFooterBounds.toFloat(), 8.0f, 1.0f);

    g.setColour (kAccentMaster);
    g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    g.drawText ("FLUJO DE SENAL:   [1] CAPAS A (Granular) + B (Clasica)   --->   [2] FILTROS (LP / HP / Comb / Formant)   --->   [3] MODULACION & MACROS   --->   [4] FX MASTER & SALIDA",
                pipelineFooterBounds.reduced (14, 4),
                juce::Justification::centred,
                true);
}

void DonKeySamplerAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (14);

    topBarBounds         = area.removeFromTop (76);
    area.removeFromTop (10);
    pipelineFooterBounds = area.removeFromBottom (36);
    area.removeFromBottom (10);

    // Top bar layout
    {
        auto topInner = topBarBounds.reduced (16, 6);
        auto masterArea = topInner.removeFromRight (92);
        masterLevelKnob.label.setBounds (masterArea.removeFromTop (16));
        masterLevelKnob.slider.setBounds (masterArea);

        topInner.removeFromRight (12);
        learningModeToggle.setBounds (topInner.removeFromRight (255).reduced (0, 16));
    }

    // Dual-layer side-by-side cards
    const int halfWidth = (area.getWidth() - 12) / 2;
    layerACardBounds = area.removeFromLeft (halfWidth);
    area.removeFromLeft (12);
    layerBCardBounds = area;

    auto layoutKnobCell = [] (LabeledKnob& knob, juce::Rectangle<int> cell)
    {
        auto padded = cell.reduced (4, 2);
        knob.label.setBounds (padded.removeFromTop (18));
        knob.slider.setBounds (padded);
    };

    // Layer A Interior
    {
        auto innerA = layerACardBounds.reduced (14, 12);
        auto headerA = innerA.removeFromTop (26);
        layerAEnableToggle.setBounds (headerA.removeFromRight (130));

        innerA.removeFromTop (8);
        dropZoneA.setBounds (innerA.removeFromTop (124));
        innerA.removeFromTop (10);

        auto row1 = innerA.removeFromTop (innerA.getHeight() / 2);
        auto row2 = innerA;

        const int colsRow1 = 4;
        const int w1 = row1.getWidth() / colsRow1;
        layoutKnobCell (layerAPositionKnob,  row1.removeFromLeft (w1));
        layoutKnobCell (layerAGrainSizeKnob, row1.removeFromLeft (w1));
        layoutKnobCell (layerADensityKnob,   row1.removeFromLeft (w1));
        layoutKnobCell (layerAJitterKnob,    row1);

        const int colsRow2 = 3;
        const int w2 = row2.getWidth() / colsRow2;
        layoutKnobCell (layerAPitchKnob, row2.removeFromLeft (w2));
        layoutKnobCell (layerAPanKnob,   row2.removeFromLeft (w2));
        layoutKnobCell (layerALevelKnob, row2);
    }

    // Layer B Interior
    {
        auto innerB = layerBCardBounds.reduced (14, 12);
        auto headerB = innerB.removeFromTop (26);
        layerBEnableToggle.setBounds (headerB.removeFromRight (130));

        innerB.removeFromTop (8);
        dropZoneB.setBounds (innerB.removeFromTop (124));
        innerB.removeFromTop (8);

        auto toggleStrip = innerB.removeFromTop (26);
        layerBLoopToggle.setBounds (toggleStrip.removeFromLeft (100));
        toggleStrip.removeFromLeft (12);
        layerBRepitchToggle.setBounds (toggleStrip.removeFromLeft (160));

        innerB.removeFromTop (4);
        auto row1 = innerB.removeFromTop (innerB.getHeight() / 2);
        auto row2 = innerB;

        const int w1 = row1.getWidth() / 2;
        layoutKnobCell (layerBStartKnob, row1.removeFromLeft (w1));
        layoutKnobCell (layerBEndKnob,   row1);

        const int w2 = row2.getWidth() / 3;
        layoutKnobCell (layerBPitchKnob, row2.removeFromLeft (w2));
        layoutKnobCell (layerBPanKnob,   row2.removeFromLeft (w2));
        layoutKnobCell (layerBLevelKnob, row2);
    }
}

} // namespace donkey::ui
