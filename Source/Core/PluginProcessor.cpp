/*
  ==============================================================================
    Don-Key Sampler — Hybrid Dual-Layer Sound Design Sampler
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#include "Core/PluginProcessor.h"
#include "UI/PluginEditor.h"

#include <cmath>

namespace donkey
{

namespace
{
    constexpr const char* kStateTagSamplePathA = "samplePathLayerA";
    constexpr const char* kStateTagSamplePathB = "samplePathLayerB";

    dsp::ModTarget toModTarget (float rawChoice) noexcept
    {
        const int idx = static_cast<int> (std::lround (rawChoice));
        if (idx >= 0 && idx < static_cast<int> (dsp::ModTarget::Count))
            return static_cast<dsp::ModTarget> (idx);
        return dsp::ModTarget::None;
    }

    dsp::LfoShape toLfoShape (float rawChoice) noexcept
    {
        const int idx = juce::jlimit (0, 4, static_cast<int> (std::lround (rawChoice)));
        return static_cast<dsp::LfoShape> (idx);
    }

    dsp::FilterMode toFilterMode (float rawChoice) noexcept
    {
        const int idx = juce::jlimit (0, 4, static_cast<int> (std::lround (rawChoice)));
        return static_cast<dsp::FilterMode> (idx);
    }
} // namespace

DonKeySamplerAudioProcessor::DonKeySamplerAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "DonKeySamplerParameters", params::createParameterLayout())
{
    bindAtomicParameterPointers();
}

DonKeySamplerAudioProcessor::~DonKeySamplerAudioProcessor() = default;

void DonKeySamplerAudioProcessor::bindAtomicParameterPointers()
{
    auto bind = [this] (std::atomic<float>*& target, const char* id)
    {
        target = apvts.getRawParameterValue (id);
        jassert (target != nullptr);
    };

    bind (paramRefs.layerAEnabled,    params::layerAEnabled);
    bind (paramRefs.layerAPosition,   params::layerAPosition);
    bind (paramRefs.layerAGrainSize,  params::layerAGrainSize);
    bind (paramRefs.layerADensity,    params::layerADensity);
    bind (paramRefs.layerAJitter,     params::layerAJitter);
    bind (paramRefs.layerAPitch,      params::layerAPitch);
    bind (paramRefs.layerAPan,        params::layerAPan);
    bind (paramRefs.layerALevel,      params::layerALevel);

    bind (paramRefs.layerBEnabled,    params::layerBEnabled);
    bind (paramRefs.layerBStart,      params::layerBStart);
    bind (paramRefs.layerBEnd,        params::layerBEnd);
    bind (paramRefs.layerBLoop,       params::layerBLoop);
    bind (paramRefs.layerBPitch,      params::layerBPitch);
    bind (paramRefs.layerBRepitch,    params::layerBRepitch);
    bind (paramRefs.layerBPan,        params::layerBPan);
    bind (paramRefs.layerBLevel,      params::layerBLevel);

    bind (paramRefs.ampAttack,        params::ampAttack);
    bind (paramRefs.ampDecay,         params::ampDecay);
    bind (paramRefs.ampSustain,       params::ampSustain);
    bind (paramRefs.ampRelease,       params::ampRelease);

    bind (paramRefs.filterMode,       params::filterMode);
    bind (paramRefs.filterCutoff,     params::filterCutoff);
    bind (paramRefs.filterResonance,  params::filterResonance);

    bind (paramRefs.modAttack,        params::modAttack);
    bind (paramRefs.modDecay,         params::modDecay);
    bind (paramRefs.modSustain,       params::modSustain);
    bind (paramRefs.modRelease,       params::modRelease);
    bind (paramRefs.modTarget,        params::modTarget);
    bind (paramRefs.modAmount,        params::modAmount);

    bind (paramRefs.lfo1Shape,        params::lfo1Shape);
    bind (paramRefs.lfo1Rate,         params::lfo1Rate);
    bind (paramRefs.lfo1Target,       params::lfo1Target);
    bind (paramRefs.lfo1Amount,       params::lfo1Amount);
    bind (paramRefs.lfo2Shape,        params::lfo2Shape);
    bind (paramRefs.lfo2Rate,         params::lfo2Rate);
    bind (paramRefs.lfo2Target,       params::lfo2Target);
    bind (paramRefs.lfo2Amount,       params::lfo2Amount);

    bind (paramRefs.envFollowAttack,  params::envFollowAttack);
    bind (paramRefs.envFollowRelease, params::envFollowRelease);
    bind (paramRefs.envFollowTarget,  params::envFollowTarget);
    bind (paramRefs.envFollowAmount,  params::envFollowAmount);

    bind (paramRefs.macro1Value,      params::macro1Value);
    bind (paramRefs.macro1Target,     params::macro1Target);
    bind (paramRefs.macro1Amount,     params::macro1Amount);
    bind (paramRefs.macro2Value,      params::macro2Value);
    bind (paramRefs.macro2Target,     params::macro2Target);
    bind (paramRefs.macro2Amount,     params::macro2Amount);
    bind (paramRefs.macro3Value,      params::macro3Value);
    bind (paramRefs.macro3Target,     params::macro3Target);
    bind (paramRefs.macro3Amount,     params::macro3Amount);
    bind (paramRefs.macro4Value,      params::macro4Value);
    bind (paramRefs.macro4Target,     params::macro4Target);
    bind (paramRefs.macro4Amount,     params::macro4Amount);

    bind (paramRefs.fxSatDrive,       params::fxSatDrive);
    bind (paramRefs.fxSatMix,         params::fxSatMix);
    bind (paramRefs.fxPitchSemi,      params::fxPitchSemi);
    bind (paramRefs.fxPitchMix,       params::fxPitchMix);
    bind (paramRefs.fxDelayTime,      params::fxDelayTime);
    bind (paramRefs.fxDelayFeedback,  params::fxDelayFeedback);
    bind (paramRefs.fxDelayMix,       params::fxDelayMix);
    bind (paramRefs.fxReverbSize,     params::fxReverbSize);
    bind (paramRefs.fxReverbDamping,  params::fxReverbDamping);
    bind (paramRefs.fxReverbMix,      params::fxReverbMix);
    bind (paramRefs.fxReverbFreeze,   params::fxReverbFreeze);

    bind (paramRefs.masterLevel,      params::masterLevel);
    bind (paramRefs.learningMode,     params::learningMode);
}

const juce::String DonKeySamplerAudioProcessor::getName() const
{
   #ifdef JucePlugin_Name
    return JucePlugin_Name;
   #else
    return "Don Key Sampler";
   #endif
}

bool DonKeySamplerAudioProcessor::acceptsMidi() const      { return true; }
bool DonKeySamplerAudioProcessor::producesMidi() const     { return false; }
bool DonKeySamplerAudioProcessor::isMidiEffect() const     { return false; }

double DonKeySamplerAudioProcessor::getTailLengthSeconds() const
{
    return static_cast<double> (paramRefs.ampRelease->load()) * 0.001 + 2.5;
}

int DonKeySamplerAudioProcessor::getNumPrograms()                              { return 1; }
int DonKeySamplerAudioProcessor::getCurrentProgram()                           { return 0; }
void DonKeySamplerAudioProcessor::setCurrentProgram (int /*index*/)            {}
const juce::String DonKeySamplerAudioProcessor::getProgramName (int /*index*/) { return "Init SoundLab"; }
void DonKeySamplerAudioProcessor::changeProgramName (int /*index*/, const juce::String& /*newName*/) {}

dsp::ModSourceConfig DonKeySamplerAudioProcessor::readModConfig() const noexcept
{
    dsp::ModSourceConfig cfg;
    cfg.modEnvAttackMs     = paramRefs.modAttack->load();
    cfg.modEnvDecayMs      = paramRefs.modDecay->load();
    cfg.modEnvSustain      = paramRefs.modSustain->load() * 0.01f;
    cfg.modEnvReleaseMs    = paramRefs.modRelease->load();
    cfg.modEnvTarget       = toModTarget (paramRefs.modTarget->load());
    cfg.modEnvAmount       = paramRefs.modAmount->load() * 0.01f;

    cfg.lfos[0].shape      = toLfoShape (paramRefs.lfo1Shape->load());
    cfg.lfos[0].rateHz     = paramRefs.lfo1Rate->load();
    cfg.lfos[0].target     = toModTarget (paramRefs.lfo1Target->load());
    cfg.lfos[0].amount     = paramRefs.lfo1Amount->load() * 0.01f;

    cfg.lfos[1].shape      = toLfoShape (paramRefs.lfo2Shape->load());
    cfg.lfos[1].rateHz     = paramRefs.lfo2Rate->load();
    cfg.lfos[1].target     = toModTarget (paramRefs.lfo2Target->load());
    cfg.lfos[1].amount     = paramRefs.lfo2Amount->load() * 0.01f;

    cfg.envFollowAttackMs  = paramRefs.envFollowAttack->load();
    cfg.envFollowReleaseMs = paramRefs.envFollowRelease->load();
    cfg.envFollowTarget    = toModTarget (paramRefs.envFollowTarget->load());
    cfg.envFollowAmount    = paramRefs.envFollowAmount->load() * 0.01f;

    cfg.macros[0] = { paramRefs.macro1Value->load() * 0.01f, paramRefs.macro1Amount->load() * 0.01f, toModTarget (paramRefs.macro1Target->load()) };
    cfg.macros[1] = { paramRefs.macro2Value->load() * 0.01f, paramRefs.macro2Amount->load() * 0.01f, toModTarget (paramRefs.macro2Target->load()) };
    cfg.macros[2] = { paramRefs.macro3Value->load() * 0.01f, paramRefs.macro3Amount->load() * 0.01f, toModTarget (paramRefs.macro3Target->load()) };
    cfg.macros[3] = { paramRefs.macro4Value->load() * 0.01f, paramRefs.macro4Amount->load() * 0.01f, toModTarget (paramRefs.macro4Target->load()) };

    return cfg;
}

dsp::GranularParams DonKeySamplerAudioProcessor::readGranularParams (const dsp::ModulationOffsets& mod) const noexcept
{
    dsp::GranularParams p;
    p.positionNorm   = juce::jlimit (0.0f, 1.0f, paramRefs.layerAPosition->load() * 0.01f + mod.granularPosition);
    p.grainSizeMs    = juce::jlimit (5.0f, 500.0f, paramRefs.layerAGrainSize->load() + mod.granularGrainSizeMs);
    p.densityHz      = juce::jlimit (1.0f, 120.0f, paramRefs.layerADensity->load() + mod.granularDensityHz);
    p.jitterNorm     = juce::jlimit (0.0f, 1.0f, paramRefs.layerAJitter->load() * 0.01f + mod.granularJitter);
    p.pitchSemitones = juce::jlimit (-24.0f, 24.0f, paramRefs.layerAPitch->load() + mod.layerAPitchSt);
    p.pan            = paramRefs.layerAPan->load();
    p.attackMs       = paramRefs.ampAttack->load();
    p.decayMs        = paramRefs.ampDecay->load();
    p.sustain        = paramRefs.ampSustain->load() * 0.01f;
    p.releaseMs      = paramRefs.ampRelease->load();
    return p;
}

dsp::ClassicSamplerParams DonKeySamplerAudioProcessor::readClassicParams() const noexcept
{
    dsp::ClassicSamplerParams p;
    p.startNorm      = paramRefs.layerBStart->load() * 0.01f;
    p.endNorm        = paramRefs.layerBEnd->load() * 0.01f;
    p.loop           = paramRefs.layerBLoop->load() >= 0.5f;
    p.pitchSemitones = paramRefs.layerBPitch->load();
    p.classicRepitch = paramRefs.layerBRepitch->load() >= 0.5f;
    p.pan            = paramRefs.layerBPan->load();
    p.attackMs       = paramRefs.ampAttack->load();
    p.decayMs        = paramRefs.ampDecay->load();
    p.sustain        = paramRefs.ampSustain->load() * 0.01f;
    p.releaseMs      = paramRefs.ampRelease->load();
    return p;
}

dsp::FilterParams DonKeySamplerAudioProcessor::readFilterParams (const dsp::ModulationOffsets& mod) const noexcept
{
    dsp::FilterParams p;
    p.mode      = toFilterMode (paramRefs.filterMode->load());
    const float baseCutoff = paramRefs.filterCutoff->load();
    p.cutoffHz  = juce::jlimit (20.0f, 20000.0f, baseCutoff * std::pow (2.0f, mod.filterCutoffOctaves));
    p.resonance = paramRefs.filterResonance->load() * 0.01f;
    return p;
}

dsp::MasterFXParams DonKeySamplerAudioProcessor::readMasterFXParams (const dsp::ModulationOffsets& mod) const noexcept
{
    dsp::MasterFXParams p;
    p.satDrive       = juce::jlimit (0.0f, 1.0f, paramRefs.fxSatDrive->load() * 0.01f + mod.saturationDrive);
    p.satMix         = paramRefs.fxSatMix->load() * 0.01f;
    p.pitchSemitones = paramRefs.fxPitchSemi->load();
    p.pitchMix       = paramRefs.fxPitchMix->load() * 0.01f;
    p.delayTimeMs    = paramRefs.fxDelayTime->load();
    p.delayFeedback  = paramRefs.fxDelayFeedback->load() * 0.01f;
    p.delayMix       = paramRefs.fxDelayMix->load() * 0.01f;
    p.reverbSize     = paramRefs.fxReverbSize->load() * 0.01f;
    p.reverbDamping  = paramRefs.fxReverbDamping->load() * 0.01f;
    p.reverbMix      = paramRefs.fxReverbMix->load() * 0.01f;
    p.reverbFreeze   = paramRefs.fxReverbFreeze->load() >= 0.5f;
    return p;
}

void DonKeySamplerAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSpec.sampleRate = sampleRate;
    currentSpec.blockSize  = static_cast<std::uint32_t> (juce::jmax (1, samplesPerBlock));
    currentSpec.channels   = static_cast<std::uint32_t> (juce::jmax (1, getTotalNumOutputChannels()));

    const int preparedBlockSize = juce::jmax (1, samplesPerBlock);

    modMatrix.prepare (sampleRate);
    granularEngine.prepare (sampleRate, preparedBlockSize);
    classicEngine.prepare (sampleRate, preparedBlockSize);
    filterModule.prepare (sampleRate, preparedBlockSize);
    masterFX.prepare (sampleRate, preparedBlockSize);

    const dsp::ModulationOffsets zeroMod;
    granularEngine.setParameters (readGranularParams (zeroMod));
    classicEngine.setParameters (readClassicParams());

    layerABuffer.setSize (2, preparedBlockSize, false, true, false);
    layerBBuffer.setSize (2, preparedBlockSize, false, true, false);
    mixBuffer.setSize (2, preparedBlockSize, false, true, false);

    // 20 ms ramps remove "zipper noise" when Level/Master are moved or automated.
    layerAGain.reset (sampleRate, 0.02);
    layerBGain.reset (sampleRate, 0.02);
    masterGain.reset (sampleRate, 0.02);
    layerAGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (paramRefs.layerALevel->load(), -59.9f));
    layerBGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (paramRefs.layerBLevel->load(), -59.9f));
    masterGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (paramRefs.masterLevel->load(), -59.9f));

    keyboardState.reset();
}

void DonKeySamplerAudioProcessor::releaseResources()
{
    granularEngine.reset();
    classicEngine.reset();
    filterModule.reset();
    modMatrix.reset();
    masterFX.reset();
}

bool DonKeySamplerAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto outSet = layouts.getMainOutputChannelSet();
    return outSet == juce::AudioChannelSet::mono() || outSet == juce::AudioChannelSet::stereo();
}

void DonKeySamplerAudioProcessor::handleMidiEvent (const juce::MidiMessage& message) noexcept
{
    if (message.isNoteOn())
    {
        granularEngine.noteOn (message.getNoteNumber(), message.getFloatVelocity());
        classicEngine.noteOn (message.getNoteNumber(), message.getFloatVelocity());
        modMatrix.noteOn();
    }
    else if (message.isNoteOff())
    {
        granularEngine.noteOff (message.getNoteNumber());
        classicEngine.noteOff (message.getNoteNumber());
        modMatrix.noteOff();
    }
    else if (message.isAllNotesOff() || message.isAllSoundOff())
    {
        granularEngine.allNotesOff();
        classicEngine.allNotesOff();
        modMatrix.noteOff();
    }
}

void DonKeySamplerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                                juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples  = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    // Merge notes played on the on-screen keyboard into the host MIDI stream.
    keyboardState.processNextMidiBuffer (midiMessages, 0, numSamples, true);

    buffer.clear();
    if (numSamples <= 0 || numChannels <= 0)
        return;

    if (layerABuffer.getNumSamples() < numSamples)
    {
        jassertfalse;
        layerABuffer.setSize (2, numSamples, false, false, true);
        layerBBuffer.setSize (2, numSamples, false, false, true);
        mixBuffer.setSize (2, numSamples, false, false, true);
    }
    layerABuffer.clear (0, numSamples);
    layerBBuffer.clear (0, numSamples);
    mixBuffer.clear (0, numSamples);

    // 1) Advance Modulation Matrix (Mod ADSR, LFO 1/2, Env Follower, 4 Macros).
    const auto modCfg     = readModConfig();
    const auto modOffsets = modMatrix.advance (numSamples, modCfg);

    granularEngine.setParameters (readGranularParams (modOffsets));
    classicEngine.setParameters (readClassicParams());

    // 2) Lock-free sample leases (no locks, no allocations on the audio thread).
    const auto leaseA = sampleManager.acquireSampleForAudioThread (dsp::LayerID::GranularA);
    const auto leaseB = sampleManager.acquireSampleForAudioThread (dsp::LayerID::ClassicB);

    const juce::AudioBuffer<float>* sourceA = leaseA ? &leaseA->buffer : nullptr;
    const double sourceRateA                = leaseA ? leaseA->sampleRate : 0.0;
    const juce::AudioBuffer<float>* sourceB = leaseB ? &leaseB->buffer : nullptr;
    const double sourceRateB                = leaseB ? leaseB->sampleRate : 0.0;

    // 3) Render both layers between MIDI events so every note starts on its exact sample.
    int cursor = 0;
    for (const auto metadata : midiMessages)
    {
        const int eventPos = juce::jlimit (0, numSamples, metadata.samplePosition);
        if (eventPos > cursor)
        {
            const int chunk = eventPos - cursor;
            granularEngine.render (layerABuffer, cursor, chunk, sourceA, sourceRateA);
            classicEngine.render (layerBBuffer, cursor, chunk, sourceB, sourceRateB);
            cursor = eventPos;
        }
        handleMidiEvent (metadata.getMessage());
    }
    if (cursor < numSamples)
    {
        const int chunk = numSamples - cursor;
        granularEngine.render (layerABuffer, cursor, chunk, sourceA, sourceRateA);
        classicEngine.render (layerBBuffer, cursor, chunk, sourceB, sourceRateB);
    }

    // 4) Hybrid summing bus: Layer A + Layer B → stereo mixBuffer.
    const bool layerAOn = paramRefs.layerAEnabled->load() >= 0.5f;
    const bool layerBOn = paramRefs.layerBEnabled->load() >= 0.5f;
    layerAGain.setTargetValue (layerAOn ? juce::Decibels::decibelsToGain (paramRefs.layerALevel->load(), -59.9f) : 0.0f);
    layerBGain.setTargetValue (layerBOn ? juce::Decibels::decibelsToGain (paramRefs.layerBLevel->load(), -59.9f) : 0.0f);
    masterGain.setTargetValue (juce::Decibels::decibelsToGain (paramRefs.masterLevel->load(), -59.9f));

    const float* aL = layerABuffer.getReadPointer (0);
    const float* aR = layerABuffer.getReadPointer (1);
    const float* bL = layerBBuffer.getReadPointer (0);
    const float* bR = layerBBuffer.getReadPointer (1);
    float* mixL     = mixBuffer.getWritePointer (0);
    float* mixR     = mixBuffer.getWritePointer (1);

    for (int i = 0; i < numSamples; ++i)
    {
        const float gA = layerAGain.getNextValue();
        const float gB = layerBGain.getNextValue();
        mixL[i] = aL[i] * gA + bL[i] * gB;
        mixR[i] = aR[i] * gA + bR[i] * gB;
    }

    // Feed Envelope Follower with the summed signal.
    modMatrix.analyzeAudio (mixBuffer, modCfg.envFollowAttackMs, modCfg.envFollowReleaseMs);

    // 5) Multi-mode Filter (LP / HP / Comb / Formant).
    juce::AudioBuffer<float> blockView (mixBuffer.getArrayOfWritePointers(), 2, numSamples);
    filterModule.process (blockView, readFilterParams (modOffsets));

    // 6) Master FX Chain (Saturation → Pitch Shifter → Metallic Delay → Freeze Reverb).
    masterFX.process (blockView, readMasterFXParams (modOffsets));

    // 7) Master Output Gain + stereo/mono writeout.
    float* outL = buffer.getWritePointer (0);
    float* outR = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int i = 0; i < numSamples; ++i)
    {
        const float gM = masterGain.getNextValue();
        if (outR != nullptr)
        {
            outL[i] = mixL[i] * gM;
            outR[i] = mixR[i] * gM;
        }
        else
        {
            outL[i] = 0.5f * (mixL[i] + mixR[i]) * gM;
        }
    }

    granularEngine.publishTelemetry (grainTelemetry);
    classicEngine.publishTelemetry (classicTelemetry);
}

bool DonKeySamplerAudioProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor* DonKeySamplerAudioProcessor::createEditor()
{
    return new ui::DonKeySamplerAudioProcessorEditor (*this);
}

void DonKeySamplerAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto stateCopy = apvts.copyState();

    if (const auto snapA = sampleManager.getSampleSnapshotForUI (dsp::LayerID::GranularA))
        stateCopy.setProperty (kStateTagSamplePathA, snapA->fullPath, nullptr);
    else
        stateCopy.removeProperty (kStateTagSamplePathA, nullptr);

    if (const auto snapB = sampleManager.getSampleSnapshotForUI (dsp::LayerID::ClassicB))
        stateCopy.setProperty (kStateTagSamplePathB, snapB->fullPath, nullptr);
    else
        stateCopy.removeProperty (kStateTagSamplePathB, nullptr);

    if (std::unique_ptr<juce::XmlElement> xml = stateCopy.createXml())
        copyXmlToBinary (*xml, destData);
}

void DonKeySamplerAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState == nullptr || ! xmlState->hasTagName (apvts.state.getType()))
        return;

    const juce::ValueTree restoredTree = juce::ValueTree::fromXml (*xmlState);
    apvts.replaceState (restoredTree);

    const juce::String pathA = restoredTree.getProperty (kStateTagSamplePathA).toString();
    if (pathA.isNotEmpty())
    {
        const juce::File fileA (pathA);
        if (fileA.existsAsFile())
            sampleManager.loadSampleFromFileAsync (dsp::LayerID::GranularA, fileA);
    }

    const juce::String pathB = restoredTree.getProperty (kStateTagSamplePathB).toString();
    if (pathB.isNotEmpty())
    {
        const juce::File fileB (pathB);
        if (fileB.existsAsFile())
            sampleManager.loadSampleFromFileAsync (dsp::LayerID::ClassicB, fileB);
    }
}

} // namespace donkey

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new donkey::DonKeySamplerAudioProcessor();
}
