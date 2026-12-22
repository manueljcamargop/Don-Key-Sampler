/*
  ==============================================================================
    Don-Key Sampler — Hybrid Dual-Layer Sound Design Sampler
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#include "UI/PluginEditor.h"
#include "Core/ParameterLayout.h"

#include <BinaryData.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace donkey::ui
{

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
    loadButton.setColour (juce::TextButton::buttonColourId, Palette::panelBorder);
    loadButton.setColour (juce::TextButton::textColourOffId, Palette::textPrimary);
    loadButton.onClick = [this] { openFileChooser(); };
    addAndMakeVisible (loadButton);

    refreshSnapshot();
}

void SampleDropZoneComponent::attachGranularTelemetry (const dsp::GrainTelemetry* telemetry,
                                                       const std::atomic<float>* positionPercent,
                                                       const std::atomic<float>* jitterPercent)
{
    grainTelemetry = telemetry;
    positionParam  = positionPercent;
    jitterParam    = jitterPercent;
    if (grainTelemetry != nullptr)
        startTimerHz (30);
}

void SampleDropZoneComponent::attachClassicTelemetry (const dsp::ClassicTelemetry* telemetry,
                                                      const std::atomic<float>* startPercent,
                                                      const std::atomic<float>* endPercent)
{
    classicTelemetry = telemetry;
    startParam       = startPercent;
    endParam         = endPercent;
    if (classicTelemetry != nullptr)
        startTimerHz (30);
}

void SampleDropZoneComponent::timerCallback()
{
    if (currentSample != nullptr)
        repaint (waveArea);
}

void SampleDropZoneComponent::refreshSnapshot()
{
    currentSample = sampleManager.getSampleSnapshotForUI (layer);
    lastError.clear();
    rebuildWaveformCache();
    repaint();
}

void SampleDropZoneComponent::setErrorText (const juce::String& errorText)
{
    lastError = errorText;
    repaint();
}

void SampleDropZoneComponent::rebuildWaveformCache()
{
    waveformCache.clear();

    const int width = waveArea.getWidth();
    if (currentSample == nullptr || currentSample->numSamples <= 0 || width <= 0)
        return;

    const auto total      = static_cast<juce::int64> (currentSample->numSamples);
    const int numChannels = currentSample->buffer.getNumChannels();
    waveformCache.resize (static_cast<std::size_t> (width));

    for (int x = 0; x < width; ++x)
    {
        const auto start = static_cast<int> ((static_cast<juce::int64> (x) * total) / width);
        const auto end   = std::max (start + 1,
                                     static_cast<int> ((static_cast<juce::int64> (x + 1) * total) / width));

        float minVal = 0.0f;
        float maxVal = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
        {
            const auto range = currentSample->buffer.findMinMax (ch, start, end - start);
            minVal = std::min (minVal, range.getStart());
            maxVal = std::max (maxVal, range.getEnd());
        }
        waveformCache[static_cast<std::size_t> (x)] = { minVal, maxVal };
    }
}

void SampleDropZoneComponent::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);

    // Recessed oscilloscope-style screen
    g.setColour (isDragHovering ? accent.withAlpha (0.16f) : Palette::panelRecessed);
    g.fillRoundedRectangle (bounds, 6.0f);

    // Subtle scope grid lines inside waveform area
    g.setColour (juce::Colours::white.withAlpha (0.035f));
    const float midY = static_cast<float> (waveArea.getCentreY());
    g.drawHorizontalLine (static_cast<int> (midY),
                          static_cast<float> (waveArea.getX()),
                          static_cast<float> (waveArea.getRight()));
    for (int div = 1; div < 4; ++div)
    {
        const int gx = waveArea.getX() + (waveArea.getWidth() * div) / 4;
        g.drawVerticalLine (gx, static_cast<float> (waveArea.getY()), static_cast<float> (waveArea.getBottom()));
    }

    g.setColour (isDragHovering ? accent : Palette::panelBorder);
    g.drawRoundedRectangle (bounds, 6.0f, isDragHovering ? 1.8f : 1.0f);

    auto headerRow = getLocalBounds().reduced (8, 5).removeFromTop (20);
    headerRow.removeFromRight (88);
    g.setColour (accent);
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    g.drawText (badge, headerRow, juce::Justification::centredLeft, true);

    if (lastError.isNotEmpty())
    {
        g.setColour (juce::Colours::indianred);
        g.setFont (juce::FontOptions (11.0f));
        g.drawFittedText (lastError, waveArea, juce::Justification::centred, 2);
        return;
    }

    if (currentSample == nullptr || currentSample->numSamples <= 0)
    {
        g.setColour (Palette::textDim);
        g.setFont (juce::FontOptions (11.5f));
        g.drawFittedText (juce::String::fromUTF8 ("Arrastra un archivo WAV / AIFF / FLAC aquí"), waveArea, juce::Justification::centred, 2);
        return;
    }

    const float halfHeight = static_cast<float> (waveArea.getHeight()) * 0.44f;
    const bool showGrains  = grainTelemetry != nullptr;

    g.setColour (accent.withAlpha (showGrains ? 0.45f : 0.72f));
    for (std::size_t x = 0; x < waveformCache.size(); ++x)
    {
        const auto [minVal, maxVal] = waveformCache[x];
        g.drawVerticalLine (waveArea.getX() + static_cast<int> (x),
                            midY - maxVal * halfHeight,
                            midY - minVal * halfHeight + 1.0f);
    }

    if (showGrains)
        paintGranularOverlay (g);
    else if (classicTelemetry != nullptr)
        paintClassicOverlay (g);

    const juce::String meta = currentSample->fileName
        + "  |  " + juce::String (currentSample->durationSeconds, 2) + " s"
        + "  |  " + juce::String (currentSample->sampleRate / 1000.0, 1) + " kHz"
        + "  |  " + (currentSample->numChannels == 2 ? "Stereo" : "Mono");

    g.setColour (Palette::textSecondary);
    g.setFont (juce::FontOptions (10.0f));
    g.drawText (meta, infoArea, juce::Justification::centredLeft, true);
}

void SampleDropZoneComponent::paintGranularOverlay (juce::Graphics& g) const
{
    const juce::Graphics::ScopedSaveState saveState (g);
    g.reduceClipRegion (waveArea);

    const float x0     = static_cast<float> (waveArea.getX());
    const float top    = static_cast<float> (waveArea.getY());
    const float width  = static_cast<float> (waveArea.getWidth());
    const float height = static_cast<float> (waveArea.getHeight());
    const float midY   = top + height * 0.5f;

    const float position = positionParam != nullptr ? positionParam->load() * 0.01f : 0.0f;
    const float jitter   = jitterParam != nullptr ? jitterParam->load() * 0.01f : 0.0f;
    const float headX    = x0 + position * width;

    const float spread = jitter * 0.25f * width;
    g.setColour (Palette::grain.withAlpha (0.12f));
    g.fillRect (juce::Rectangle<float> (headX - spread, top, spread * 2.0f, height));

    const int count = std::min (grainTelemetry->numActiveGrains.load (std::memory_order_acquire),
                                dsp::GrainTelemetry::kMaxGrains);

    for (int i = 0; i < count; ++i)
    {
        const auto idx  = static_cast<std::size_t> (i);
        const float pos = grainTelemetry->positionNorm[idx].load (std::memory_order_relaxed);
        const float amp = juce::jlimit (0.0f, 1.0f, grainTelemetry->amplitude[idx].load (std::memory_order_relaxed));
        const float pan = grainTelemetry->pan[idx].load (std::memory_order_relaxed);

        const float cx     = x0 + pos * width;
        const float cy     = midY + pan * height * 0.36f;
        const float radius = 1.8f + 4.4f * amp;

        g.setColour (Palette::grain.withAlpha (0.22f + 0.75f * amp));
        g.fillEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);
    }

    g.setColour (Palette::layerB);
    g.drawLine (headX, top, headX, top + height, 1.8f);

    g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
    g.setColour (Palette::grain);
    g.drawText ("Granos: " + juce::String (count)
                    + " | Voces: " + juce::String (grainTelemetry->numActiveVoices.load (std::memory_order_relaxed)),
                juce::Rectangle<float> (x0 + width - 140.0f, top + 1.0f, 136.0f, 13.0f),
                juce::Justification::centredRight);
}

void SampleDropZoneComponent::paintClassicOverlay (juce::Graphics& g) const
{
    const juce::Graphics::ScopedSaveState saveState (g);
    g.reduceClipRegion (waveArea);

    const float x0     = static_cast<float> (waveArea.getX());
    const float top    = static_cast<float> (waveArea.getY());
    const float width  = static_cast<float> (waveArea.getWidth());
    const float height = static_cast<float> (waveArea.getHeight());

    const float rawS = startParam != nullptr ? startParam->load() * 0.01f : 0.0f;
    const float rawE = endParam != nullptr ? endParam->load() * 0.01f : 1.0f;
    const float sX   = x0 + std::min (rawS, rawE) * width;
    const float eX   = x0 + std::max (rawS, rawE) * width;

    // Dim inactive regions outside [Start, End].
    g.setColour (juce::Colours::black.withAlpha (0.50f));
    if (sX > x0)
        g.fillRect (x0, top, sX - x0, height);
    if (eX < x0 + width)
        g.fillRect (eX, top, (x0 + width) - eX, height);

    g.setColour (Palette::layerB.withAlpha (0.85f));
    g.drawLine (sX, top, sX, top + height, 1.5f);
    g.drawLine (eX, top, eX, top + height, 1.5f);

    const int voices = classicTelemetry->numActiveVoices.load (std::memory_order_acquire);
    if (voices > 0)
    {
        const float playX = x0 + classicTelemetry->playheadNorm.load (std::memory_order_relaxed) * width;
        g.setColour (juce::Colours::white);
        g.drawLine (playX, top, playX, top + height, 1.8f);
    }
}

void SampleDropZoneComponent::resized()
{
    auto inner = getLocalBounds().reduced (6, 4);
    auto top   = inner.removeFromTop (20);
    loadButton.setBounds (top.removeFromRight (80));

    infoArea = inner.removeFromBottom (14);
    waveArea = inner.reduced (2, 2);

    rebuildWaveformCache();
}

bool SampleDropZoneComponent::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& path : files)
        if (sampleManager.isSupportedAudioFile (juce::File (path)))
            return true;
    return false;
}

void SampleDropZoneComponent::fileDragEnter (const juce::StringArray&, int, int) { isDragHovering = true; repaint(); }
void SampleDropZoneComponent::fileDragExit (const juce::StringArray&)            { isDragHovering = false; repaint(); }

void SampleDropZoneComponent::filesDropped (const juce::StringArray& files, int, int)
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
      dropZoneA (p.getSampleManager(), dsp::LayerID::GranularA, "FORMA DE ONDA GRANULAR + PARTICULAS", Palette::layerA),
      dropZoneB (p.getSampleManager(), dsp::LayerID::ClassicB,  "FORMA DE ONDA CLASICA (START / END)", Palette::layerB),
      filterScope (p.getAtomicParams().filterMode,
                   p.getAtomicParams().filterCutoff,
                   p.getAtomicParams().filterResonance,
                   Palette::filter),
      ampEnvScope (p.getAtomicParams().ampAttack,
                   p.getAtomicParams().ampDecay,
                   p.getAtomicParams().ampSustain,
                   p.getAtomicParams().ampRelease,
                   Palette::env),
      modEnvScope (p.getAtomicParams().modAttack,
                   p.getAtomicParams().modDecay,
                   p.getAtomicParams().modSustain,
                   p.getAtomicParams().modRelease,
                   Palette::env),
      lfo1Scope (p.getAtomicParams().lfo1Shape,
                 p.getAtomicParams().lfo1Rate,
                 Palette::env),
      lfo2Scope (p.getAtomicParams().lfo2Shape,
                 p.getAtomicParams().lfo2Rate,
                 Palette::env),
      keyboardComponent (p.getKeyboardState(), juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (filterScope);
    addAndMakeVisible (ampEnvScope);
    addAndMakeVisible (modEnvScope);
    addAndMakeVisible (lfo1Scope);
    addAndMakeVisible (lfo2Scope);
    logoImage = juce::ImageCache::getFromMemory (DonKeyAssets::donkeyicon256_png,
                                                 DonKeyAssets::donkeyicon256_pngSize);

    const auto modTargets = params::getModTargetChoices();
    const auto lfoShapes  = params::getLfoShapeChoices();

    //--------------------------------------------------------------------------
    // Top bar: 4 Big Assignable Macros + Learning Mode + Master Level
    const char* mVal[4] = { params::macro1Value,  params::macro2Value,  params::macro3Value,  params::macro4Value };
    const char* mTgt[4] = { params::macro1Target, params::macro2Target, params::macro3Target, params::macro4Target };
    const char* mLbl[4] = { "MACRO 1", "MACRO 2", "MACRO 3", "MACRO 4" };
    for (std::size_t i = 0; i < 4; ++i)
    {
        configureKnob (macroKnobs[i], mVal[i], mLbl[i], Palette::macro, 58);
        configureCombo (macroTargets[i], mTgt[i], modTargets);
    }

    configureToggle (learningModeToggle, learningModeAttachment, params::learningMode, "Modo Aprendizaje", Palette::master);
    configureKnob (masterLevelKnob, params::masterLevel, "MASTER", Palette::master, 62);

    //--------------------------------------------------------------------------
    // Layer A — Granular
    addAndMakeVisible (dropZoneA);
    dropZoneA.attachGranularTelemetry (&p.getGrainTelemetry(),
                                       p.getAtomicParams().layerAPosition,
                                       p.getAtomicParams().layerAJitter);
    configureToggle (layerAEnableToggle, layerAEnableAttachment, params::layerAEnabled, "Activa", Palette::layerA);
    configureKnob (layerAPositionKnob,  params::layerAPosition,  "Position",   Palette::layerA);
    configureKnob (layerAGrainSizeKnob, params::layerAGrainSize, "Grain Size", Palette::layerA);
    configureKnob (layerADensityKnob,   params::layerADensity,   "Density",    Palette::layerA);
    configureKnob (layerAJitterKnob,    params::layerAJitter,    "Jitter",     Palette::layerA);
    configureKnob (layerAPitchKnob,     params::layerAPitch,     "Pitch",      Palette::layerA);
    configureKnob (layerAPanKnob,       params::layerAPan,       "Pan",        Palette::layerA);
    configureKnob (layerALevelKnob,     params::layerALevel,     "Level",      Palette::layerA);

    //--------------------------------------------------------------------------
    // Layer B — Classic
    addAndMakeVisible (dropZoneB);
    dropZoneB.attachClassicTelemetry (&p.getClassicTelemetry(),
                                      p.getAtomicParams().layerBStart,
                                      p.getAtomicParams().layerBEnd);
    configureToggle (layerBEnableToggle,  layerBEnableAttachment,  params::layerBEnabled, "Activa",  Palette::layerB);
    configureToggle (layerBLoopToggle,    layerBLoopAttachment,    params::layerBLoop,    "Loop",    Palette::layerB);
    configureToggle (layerBRepitchToggle, layerBRepitchAttachment, params::layerBRepitch, "Repitch", Palette::layerB);
    configureKnob (layerBStartKnob, params::layerBStart, "Start", Palette::layerB);
    configureKnob (layerBEndKnob,   params::layerBEnd,   "End",   Palette::layerB);
    configureKnob (layerBPitchKnob, params::layerBPitch, "Pitch", Palette::layerB);
    configureKnob (layerBPanKnob,   params::layerBPan,   "Pan",   Palette::layerB);
    configureKnob (layerBLevelKnob, params::layerBLevel, "Level", Palette::layerB);

    //--------------------------------------------------------------------------
    // Filter
    configureCombo (filterModeCombo, params::filterMode, params::getFilterModeChoices());
    configureKnob (filterCutoffKnob, params::filterCutoff,    "Cutoff",    Palette::filter);
    configureKnob (filterResKnob,    params::filterResonance, "Resonance", Palette::filter);

    //--------------------------------------------------------------------------
    // Amp ADSR (ADSR 1)
    configureKnob (ampAttackKnob,  params::ampAttack,  "Attack",  Palette::env);
    configureKnob (ampDecayKnob,   params::ampDecay,   "Decay",   Palette::env);
    configureKnob (ampSustainKnob, params::ampSustain, "Sustain", Palette::env);
    configureKnob (ampReleaseKnob, params::ampRelease, "Release", Palette::env);

    //--------------------------------------------------------------------------
    // Modulation Matrix (ADSR 2, LFO 1/2, Env Follower)
    configureKnob (modAttackKnob,  params::modAttack,  "Mod A",   Palette::env, 54);
    configureKnob (modDecayKnob,   params::modDecay,   "Mod D",   Palette::env, 54);
    configureKnob (modSustainKnob, params::modSustain, "Mod S",   Palette::env, 54);
    configureKnob (modReleaseKnob, params::modRelease, "Mod R",   Palette::env, 54);
    configureKnob (modAmountKnob,  params::modAmount,  "Amt",     Palette::env, 54);
    configureCombo (modTargetCombo, params::modTarget, modTargets);

    configureCombo (lfo1ShapeCombo,  params::lfo1Shape,  lfoShapes);
    configureCombo (lfo1TargetCombo, params::lfo1Target, modTargets);
    configureKnob (lfo1RateKnob,   params::lfo1Rate,   "LFO1 Hz",  Palette::env, 54);
    configureKnob (lfo1AmountKnob, params::lfo1Amount, "LFO1 Amt", Palette::env, 54);

    configureCombo (lfo2ShapeCombo,  params::lfo2Shape,  lfoShapes);
    configureCombo (lfo2TargetCombo, params::lfo2Target, modTargets);
    configureKnob (lfo2RateKnob,   params::lfo2Rate,   "LFO2 Hz",  Palette::env, 54);
    configureKnob (lfo2AmountKnob, params::lfo2Amount, "LFO2 Amt", Palette::env, 54);

    configureKnob (envFollowAttackKnob,  params::envFollowAttack,  "EF Atk", Palette::env, 54);
    configureKnob (envFollowReleaseKnob, params::envFollowRelease, "EF Rel", Palette::env, 54);
    configureKnob (envFollowAmountKnob,  params::envFollowAmount,  "EF Amt", Palette::env, 54);
    configureCombo (envFollowTargetCombo, params::envFollowTarget, modTargets);

    //--------------------------------------------------------------------------
    // Master FX Chain
    configureKnob (fxSatDriveKnob,      params::fxSatDrive,      "Drive",  Palette::fx, 56);
    configureKnob (fxSatMixKnob,        params::fxSatMix,        "Mix",    Palette::fx, 56);
    configureKnob (fxPitchSemiKnob,     params::fxPitchSemi,     "Semi",   Palette::fx, 56);
    configureKnob (fxPitchMixKnob,      params::fxPitchMix,      "Mix",    Palette::fx, 56);
    configureKnob (fxDelayTimeKnob,     params::fxDelayTime,     "Time",   Palette::fx, 56);
    configureKnob (fxDelayFeedbackKnob, params::fxDelayFeedback, "Fdbk",   Palette::fx, 56);
    configureKnob (fxDelayMixKnob,      params::fxDelayMix,      "Mix",    Palette::fx, 56);
    configureKnob (fxReverbSizeKnob,    params::fxReverbSize,    "Size",   Palette::fx, 56);
    configureKnob (fxReverbDampingKnob, params::fxReverbDamping, "Damp",   Palette::fx, 56);
    configureKnob (fxReverbMixKnob,     params::fxReverbMix,     "Mix",    Palette::fx, 56);
    configureToggle (fxReverbFreezeToggle, fxReverbFreezeAttachment, params::fxReverbFreeze, "FREEZE", Palette::layerA);

    // On-screen keyboard
    keyboardComponent.setAvailableRange (24, 108);
    keyboardComponent.setLowestVisibleKey (24);
    keyboardComponent.setOctaveForMiddleC (4);
    addAndMakeVisible (keyboardComponent);

    processorRef.getSampleManager().addListener (this);
    processorRef.getAPVTS().addParameterListener (params::learningMode, this);

    updateLearningModeState (processorRef.getAtomicParams().learningMode->load() >= 0.5f);

    setResizable (true, true);
    setResizeLimits (1120, 740, 1920, 1200);
    setSize (1280, 820);
}

DonKeySamplerAudioProcessorEditor::~DonKeySamplerAudioProcessorEditor()
{
    processorRef.getAPVTS().removeParameterListener (params::learningMode, this);
    processorRef.getSampleManager().removeListener (this);
    setLookAndFeel (nullptr);
}

void DonKeySamplerAudioProcessorEditor::configureKnob (LabeledKnob& knob,
                                                       const juce::String& paramID,
                                                       const juce::String& titleText,
                                                       juce::Colour accentColour,
                                                       int textBoxWidth)
{
    knob.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    knob.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, textBoxWidth, 15);
    knob.slider.setColour (juce::Slider::rotarySliderFillColourId, accentColour);
    knob.slider.setTooltip (params::getPedagogicalTooltip (paramID));
    addAndMakeVisible (knob.slider);

    knob.label.setText (titleText, juce::dontSendNotification);
    knob.label.setJustificationType (juce::Justification::centred);
    knob.label.setColour (juce::Label::textColourId, Palette::textSecondary);
    knob.label.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    knob.label.setTooltip (params::getPedagogicalTooltip (paramID));
    addAndMakeVisible (knob.label);

    knob.attachment = std::make_unique<SliderAttachment> (processorRef.getAPVTS(), paramID, knob.slider);
}

void DonKeySamplerAudioProcessorEditor::configureToggle (juce::ToggleButton& button,
                                                         std::unique_ptr<ButtonAttachment>& attachment,
                                                         const juce::String& paramID,
                                                         const juce::String& buttonText,
                                                         juce::Colour ledColour)
{
    button.setButtonText (buttonText);
    button.setColour (juce::ToggleButton::tickColourId, ledColour);
    button.setTooltip (params::getPedagogicalTooltip (paramID));
    addAndMakeVisible (button);

    attachment = std::make_unique<ButtonAttachment> (processorRef.getAPVTS(), paramID, button);
}

void DonKeySamplerAudioProcessorEditor::configureCombo (LabeledCombo& combo,
                                                        const juce::String& paramID,
                                                        const juce::StringArray& items)
{
    combo.box.addItemList (items, 1);
    combo.box.setTooltip (params::getPedagogicalTooltip (paramID));
    addAndMakeVisible (combo.box);

    combo.attachment = std::make_unique<ComboBoxAttachment> (processorRef.getAPVTS(), paramID, combo.box);
}

void DonKeySamplerAudioProcessorEditor::updateLearningModeState (bool enabled)
{
    if (enabled && tooltipWindow == nullptr)
        tooltipWindow = std::make_unique<juce::TooltipWindow> (this, 280);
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
    DonKeyLookAndFeel::drawBrushedChassis (g, getLocalBounds().toFloat());

    // Top bar with logo + 4 big Macros
    DonKeyLookAndFeel::drawRackPanel (g, topBarBounds, Palette::macro);

    if (logoImage.isValid())
    {
        const auto logoRect = topBarBounds.reduced (14, 14).removeFromLeft (60).toFloat();
        g.drawImage (logoImage, logoRect, juce::RectanglePlacement::centred);
    }

    auto titleArea = topBarBounds.reduced (14, 18);
    titleArea.removeFromLeft (68);
    g.setColour (Palette::textPrimary);
    g.setFont (juce::FontOptions (19.0f, juce::Font::bold));
    g.drawText ("DON-KEY SAMPLER", titleArea.removeFromTop (24), juce::Justification::centredLeft, true);
    g.setColour (Palette::macro);
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    g.drawText (juce::String::fromUTF8 ("ESTUDIO HÍBRIDO · DON-KEY PLUGINS"), titleArea.removeFromTop (16), juce::Justification::centredLeft, true);

    // Main hardware rack modules (strict left-to-right signal flow)
    DonKeyLookAndFeel::drawRackPanel (g, layerABounds, Palette::layerA, juce::String::fromUTF8 ("1A · CAPA GRANULAR"));
    DonKeyLookAndFeel::drawRackPanel (g, layerBBounds, Palette::layerB, juce::String::fromUTF8 ("1B · SAMPLER CLÁSICO / ATAQUE"));
    DonKeyLookAndFeel::drawRackPanel (g, filterBounds, Palette::filter, juce::String::fromUTF8 ("2 · FILTRO MULTI-MODO"));
    DonKeyLookAndFeel::drawRackPanel (g, ampEnvBounds, Palette::env,    juce::String::fromUTF8 ("ENVOLVENTE AMP (ADSR 1)"));
    DonKeyLookAndFeel::drawRackPanel (g, modBounds,    Palette::env,    juce::String::fromUTF8 ("3 · MODULACIÓN (ADSR 2 / LFO / EF)"));
    DonKeyLookAndFeel::drawRackPanel (g, fxBounds,     Palette::fx,     juce::String::fromUTF8 ("4 · FX MASTER"));

    // FX section dividers & labels
    auto fxLabels = fxBounds.reduced (14, 28);
    const int fxSecH = fxLabels.getHeight() / 4;
    const char* fxTitles[4] = { "SATURACION (tanh)", "PITCH SHIFTER", "DELAY METALICO CORTO", "REVERB + FREEZE" };
    g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
    for (int i = 0; i < 4; ++i)
    {
        auto sec = fxLabels.removeFromTop (fxSecH);
        if (i > 0)
        {
            g.setColour (Palette::panelBorder.withAlpha (0.7f));
            g.drawHorizontalLine (sec.getY(), static_cast<float> (sec.getX()), static_cast<float> (sec.getRight()));
        }
        g.setColour (Palette::textSecondary);
        g.drawText (fxTitles[i], sec.removeFromTop (16).translated (0, 2), juce::Justification::centredLeft, true);
    }

    // Footer signal flow legend
    g.setColour (Palette::panelRecessed);
    g.fillRoundedRectangle (footerBounds.toFloat(), 6.0f);
    g.setColour (Palette::panelBorder);
    g.drawRoundedRectangle (footerBounds.toFloat().reduced (0.5f), 6.0f, 1.0f);
    g.setColour (Palette::macro);
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    g.drawText ("FLUJO:  [1] CAPA A (Granular) + CAPA B (Clasica)   -->   [2] FILTROS (LP/HP/Comb/Formant)   -->   [3] MODULACION & 4 MACROS   -->   [4] SAT / PITCH / DELAY / FREEZE REVERB   -->   SALIDA",
                footerBounds.reduced (10, 2),
                juce::Justification::centred,
                true);
}

void DonKeySamplerAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (10);

    topBarBounds = area.removeFromTop (118);
    area.removeFromTop (8);
    footerBounds = area.removeFromBottom (24);
    area.removeFromBottom (6);
    auto keyboardArea = area.removeFromBottom (58);
    area.removeFromBottom (8);

    keyboardComponent.setBounds (keyboardArea);
    // 50 white keys cover MIDI 24 (C1) .. 108 (C8); stretch to fill the full width cleanly.
    keyboardComponent.setKeyWidth (static_cast<float> (keyboardArea.getWidth()) / 50.0f);

    auto placeKnob = [] (LabeledKnob& knob, juce::Rectangle<int> cell)
    {
        auto padded = cell.reduced (2, 1);
        knob.label.setBounds (padded.removeFromTop (14));
        knob.slider.setBounds (padded);
    };

    //--------------------------------------------------------------------------
    // Top Bar: Logo/Title (left) | 4 Big Macros (center) | Learning + Master (right)
    {
        auto top = topBarBounds.reduced (14, 8);
        top.removeFromLeft (280);

        auto masterArea = top.removeFromRight (84);
        placeKnob (masterLevelKnob, masterArea);

        top.removeFromRight (8);
        learningModeToggle.setBounds (top.removeFromRight (148).reduced (0, 24));
        top.removeFromRight (10);

        const int mw = top.getWidth() / 4;
        for (std::size_t i = 0; i < 4; ++i)
        {
            auto cell = top.removeFromLeft (mw).reduced (4, 0);
            macroTargets[i].box.setBounds (cell.removeFromBottom (18));
            cell.removeFromBottom (2);
            placeKnob (macroKnobs[i], cell);
        }
    }

    //--------------------------------------------------------------------------
    // 3 Strict Left-to-Right Rack Columns
    const int colGap = 8;
    const int wTotal = area.getWidth() - colGap * 2;
    const int wCol1  = static_cast<int> (wTotal * 0.44f);
    const int wCol2  = static_cast<int> (wTotal * 0.34f);

    auto col1 = area.removeFromLeft (wCol1);
    area.removeFromLeft (colGap);
    auto col2 = area.removeFromLeft (wCol2);
    area.removeFromLeft (colGap);
    auto col3 = area;

    // Column 1: Layer A (top) + Layer B (bottom)
    const int layerH = (col1.getHeight() - colGap) / 2;
    layerABounds = col1.removeFromTop (layerH);
    col1.removeFromTop (colGap);
    layerBBounds = col1;

    // Layer A interior
    {
        auto inner = layerABounds.reduced (12, 8);
        auto hdr   = inner.removeFromTop (20);
        layerAEnableToggle.setBounds (hdr.removeFromRight (74));

        inner.removeFromTop (4);
        dropZoneA.setBounds (inner.removeFromTop (juce::jmax (96, inner.getHeight() - 134)));
        inner.removeFromTop (6);

        auto r1 = inner.removeFromTop (inner.getHeight() / 2);
        auto r2 = inner;
        const int kw1 = r1.getWidth() / 4;
        placeKnob (layerAPositionKnob,  r1.removeFromLeft (kw1));
        placeKnob (layerAGrainSizeKnob, r1.removeFromLeft (kw1));
        placeKnob (layerADensityKnob,   r1.removeFromLeft (kw1));
        placeKnob (layerAJitterKnob,    r1);

        const int kw2 = r2.getWidth() / 3;
        placeKnob (layerAPitchKnob, r2.removeFromLeft (kw2));
        placeKnob (layerAPanKnob,   r2.removeFromLeft (kw2));
        placeKnob (layerALevelKnob, r2);
    }

    // Layer B interior
    {
        auto inner = layerBBounds.reduced (12, 8);
        auto hdr   = inner.removeFromTop (20);
        layerBEnableToggle.setBounds (hdr.removeFromRight (74));
        layerBRepitchToggle.setBounds (hdr.removeFromRight (78));
        layerBLoopToggle.setBounds (hdr.removeFromRight (62));

        inner.removeFromTop (4);
        dropZoneB.setBounds (inner.removeFromTop (juce::jmax (96, inner.getHeight() - 134)));
        inner.removeFromTop (6);

        auto r1 = inner.removeFromTop (inner.getHeight() / 2);
        auto r2 = inner;
        const int kw1 = r1.getWidth() / 2;
        placeKnob (layerBStartKnob, r1.removeFromLeft (kw1));
        placeKnob (layerBEndKnob,   r1);

        const int kw2 = r2.getWidth() / 3;
        placeKnob (layerBPitchKnob, r2.removeFromLeft (kw2));
        placeKnob (layerBPanKnob,   r2.removeFromLeft (kw2));
        placeKnob (layerBLevelKnob, r2);
    }

    // Column 2: Filter (top) + Amp ADSR (mid) + Modulation (bottom)
    filterBounds = col2.removeFromTop (116);
    col2.removeFromTop (colGap);
    ampEnvBounds = col2.removeFromTop (108);
    col2.removeFromTop (colGap);
    modBounds = col2;

    {
        auto inner = filterBounds.reduced (12, 8);
        inner.removeFromTop (20);
        auto leftCol = inner.removeFromLeft (150);
        filterModeCombo.box.setBounds (leftCol.removeFromBottom (20));
        leftCol.removeFromBottom (4);
        filterScope.setBounds (leftCol);
        inner.removeFromLeft (8);
        const int kw = inner.getWidth() / 2;
        placeKnob (filterCutoffKnob, inner.removeFromLeft (kw));
        placeKnob (filterResKnob,    inner);
    }

    {
        auto inner = ampEnvBounds.reduced (12, 8);
        inner.removeFromTop (20);
        ampEnvScope.setBounds (inner.removeFromLeft (120).reduced (0, 2));
        inner.removeFromLeft (6);
        const int kw = inner.getWidth() / 4;
        placeKnob (ampAttackKnob,  inner.removeFromLeft (kw));
        placeKnob (ampDecayKnob,   inner.removeFromLeft (kw));
        placeKnob (ampSustainKnob, inner.removeFromLeft (kw));
        placeKnob (ampReleaseKnob, inner);
    }

    {
        auto inner = modBounds.reduced (12, 8);
        inner.removeFromTop (20);
        const int rowH = inner.getHeight() / 4;

        // Row 1: Mod ADSR + mini curve scope + Target + Amt
        auto r1 = inner.removeFromTop (rowH).reduced (0, 1);
        auto r1Tgt = r1.removeFromBottom (18);
        modTargetCombo.box.setBounds (r1Tgt);
        r1.removeFromBottom (2);
        modEnvScope.setBounds (r1.removeFromLeft (82).reduced (0, 2));
        r1.removeFromLeft (4);
        const int w1 = r1.getWidth() / 5;
        placeKnob (modAttackKnob,  r1.removeFromLeft (w1));
        placeKnob (modDecayKnob,   r1.removeFromLeft (w1));
        placeKnob (modSustainKnob, r1.removeFromLeft (w1));
        placeKnob (modReleaseKnob, r1.removeFromLeft (w1));
        placeKnob (modAmountKnob,  r1);

        // Row 2: LFO 1 + live waveform scope
        auto r2 = inner.removeFromTop (rowH).reduced (0, 2);
        auto r2Left = r2.removeFromLeft (104).reduced (0, 8);
        lfo1ShapeCombo.box.setBounds (r2Left.removeFromTop (20));
        r2Left.removeFromTop (4);
        lfo1TargetCombo.box.setBounds (r2Left.removeFromTop (20));
        r2.removeFromLeft (6);
        lfo1Scope.setBounds (r2.removeFromLeft (90).reduced (0, 6));
        r2.removeFromLeft (4);
        const int w2 = r2.getWidth() / 2;
        placeKnob (lfo1RateKnob,   r2.removeFromLeft (w2));
        placeKnob (lfo1AmountKnob, r2);

        // Row 3: LFO 2 + live waveform scope
        auto r3 = inner.removeFromTop (rowH).reduced (0, 2);
        auto r3Left = r3.removeFromLeft (104).reduced (0, 8);
        lfo2ShapeCombo.box.setBounds (r3Left.removeFromTop (20));
        r3Left.removeFromTop (4);
        lfo2TargetCombo.box.setBounds (r3Left.removeFromTop (20));
        r3.removeFromLeft (6);
        lfo2Scope.setBounds (r3.removeFromLeft (90).reduced (0, 6));
        r3.removeFromLeft (4);
        const int w3 = r3.getWidth() / 2;
        placeKnob (lfo2RateKnob,   r3.removeFromLeft (w3));
        placeKnob (lfo2AmountKnob, r3);

        // Row 4: Envelope Follower
        auto r4 = inner;
        auto r4Tgt = r4.removeFromBottom (18);
        envFollowTargetCombo.box.setBounds (r4Tgt);
        const int w4 = r4.getWidth() / 3;
        placeKnob (envFollowAttackKnob,  r4.removeFromLeft (w4));
        placeKnob (envFollowReleaseKnob, r4.removeFromLeft (w4));
        placeKnob (envFollowAmountKnob,  r4);
    }

    // Column 3: Master FX Chain (4 stacked sections)
    fxBounds = col3;
    {
        auto inner = fxBounds.reduced (12, 28);
        const int secH = inner.getHeight() / 4;

        auto s1 = inner.removeFromTop (secH);
        s1.removeFromTop (16);
        placeKnob (fxSatDriveKnob, s1.removeFromLeft (s1.getWidth() / 2));
        placeKnob (fxSatMixKnob,   s1);

        auto s2 = inner.removeFromTop (secH);
        s2.removeFromTop (16);
        placeKnob (fxPitchSemiKnob, s2.removeFromLeft (s2.getWidth() / 2));
        placeKnob (fxPitchMixKnob,  s2);

        auto s3 = inner.removeFromTop (secH);
        s3.removeFromTop (16);
        const int dw = s3.getWidth() / 3;
        placeKnob (fxDelayTimeKnob,     s3.removeFromLeft (dw));
        placeKnob (fxDelayFeedbackKnob, s3.removeFromLeft (dw));
        placeKnob (fxDelayMixKnob,      s3);

        auto s4 = inner;
        auto s4Hdr = s4.removeFromTop (18);
        fxReverbFreezeToggle.setBounds (s4Hdr.removeFromRight (80));
        const int rw = s4.getWidth() / 3;
        placeKnob (fxReverbSizeKnob,    s4.removeFromLeft (rw));
        placeKnob (fxReverbDampingKnob, s4.removeFromLeft (rw));
        placeKnob (fxReverbMixKnob,     s4);
    }
}

} // namespace donkey::ui
