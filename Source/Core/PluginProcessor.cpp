/*
  ==============================================================================
    Don-Key Sampler — Hybrid Dual-Layer Sound Design Sampler
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#include "Core/PluginProcessor.h"
#include "UI/PluginEditor.h"

namespace donkey
{

namespace
{
    constexpr const char* kStateTagSamplePathA = "samplePathLayerA";
    constexpr const char* kStateTagSamplePathB = "samplePathLayerB";
}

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
    paramRefs.layerAEnabled   = apvts.getRawParameterValue (params::layerAEnabled);
    paramRefs.layerAPosition  = apvts.getRawParameterValue (params::layerAPosition);
    paramRefs.layerAGrainSize = apvts.getRawParameterValue (params::layerAGrainSize);
    paramRefs.layerADensity   = apvts.getRawParameterValue (params::layerADensity);
    paramRefs.layerAJitter    = apvts.getRawParameterValue (params::layerAJitter);
    paramRefs.layerAPitch     = apvts.getRawParameterValue (params::layerAPitch);
    paramRefs.layerAPan       = apvts.getRawParameterValue (params::layerAPan);
    paramRefs.layerALevel     = apvts.getRawParameterValue (params::layerALevel);

    paramRefs.layerBEnabled   = apvts.getRawParameterValue (params::layerBEnabled);
    paramRefs.layerBStart     = apvts.getRawParameterValue (params::layerBStart);
    paramRefs.layerBEnd       = apvts.getRawParameterValue (params::layerBEnd);
    paramRefs.layerBLoop      = apvts.getRawParameterValue (params::layerBLoop);
    paramRefs.layerBPitch     = apvts.getRawParameterValue (params::layerBPitch);
    paramRefs.layerBRepitch   = apvts.getRawParameterValue (params::layerBRepitch);
    paramRefs.layerBPan       = apvts.getRawParameterValue (params::layerBPan);
    paramRefs.layerBLevel     = apvts.getRawParameterValue (params::layerBLevel);

    paramRefs.ampAttack       = apvts.getRawParameterValue (params::ampAttack);
    paramRefs.ampDecay        = apvts.getRawParameterValue (params::ampDecay);
    paramRefs.ampSustain      = apvts.getRawParameterValue (params::ampSustain);
    paramRefs.ampRelease      = apvts.getRawParameterValue (params::ampRelease);

    paramRefs.masterLevel     = apvts.getRawParameterValue (params::masterLevel);
    paramRefs.learningMode    = apvts.getRawParameterValue (params::learningMode);

    jassert (paramRefs.layerAEnabled   != nullptr);
    jassert (paramRefs.layerAPosition  != nullptr);
    jassert (paramRefs.layerAGrainSize != nullptr);
    jassert (paramRefs.layerADensity   != nullptr);
    jassert (paramRefs.layerAJitter    != nullptr);
    jassert (paramRefs.layerAPitch     != nullptr);
    jassert (paramRefs.layerAPan       != nullptr);
    jassert (paramRefs.layerALevel     != nullptr);
    jassert (paramRefs.layerBEnabled   != nullptr);
    jassert (paramRefs.layerBStart     != nullptr);
    jassert (paramRefs.layerBEnd       != nullptr);
    jassert (paramRefs.layerBLoop      != nullptr);
    jassert (paramRefs.layerBPitch     != nullptr);
    jassert (paramRefs.layerBRepitch   != nullptr);
    jassert (paramRefs.layerBPan       != nullptr);
    jassert (paramRefs.layerBLevel     != nullptr);
    jassert (paramRefs.ampAttack       != nullptr);
    jassert (paramRefs.ampDecay        != nullptr);
    jassert (paramRefs.ampSustain      != nullptr);
    jassert (paramRefs.ampRelease      != nullptr);
    jassert (paramRefs.masterLevel     != nullptr);
    jassert (paramRefs.learningMode    != nullptr);
}

const juce::String DonKeySamplerAudioProcessor::getName() const
{
   #ifdef JucePlugin_Name
    return JucePlugin_Name;
   #else
    return "Don Key Sampler";
   #endif
}

bool DonKeySamplerAudioProcessor::acceptsMidi() const
{
    return true;
}

bool DonKeySamplerAudioProcessor::producesMidi() const
{
    return false;
}

bool DonKeySamplerAudioProcessor::isMidiEffect() const
{
    return false;
}

double DonKeySamplerAudioProcessor::getTailLengthSeconds() const
{
    // The cloud keeps sounding for the Amp Release time plus the longest grain (500 ms).
    return static_cast<double> (paramRefs.ampRelease->load()) * 0.001 + 0.5;
}

int DonKeySamplerAudioProcessor::getNumPrograms()
{
    return 1;
}

int DonKeySamplerAudioProcessor::getCurrentProgram()
{
    return 0;
}

void DonKeySamplerAudioProcessor::setCurrentProgram (int /*index*/)
{
}

const juce::String DonKeySamplerAudioProcessor::getProgramName (int /*index*/)
{
    return "Init SoundLab";
}

void DonKeySamplerAudioProcessor::changeProgramName (int /*index*/, const juce::String& /*newName*/)
{
}

dsp::GranularParams DonKeySamplerAudioProcessor::readGranularParams() const noexcept
{
    dsp::GranularParams p;
    p.positionNorm   = paramRefs.layerAPosition->load() * 0.01f;
    p.grainSizeMs    = paramRefs.layerAGrainSize->load();
    p.densityHz      = paramRefs.layerADensity->load();
    p.jitterNorm     = paramRefs.layerAJitter->load() * 0.01f;
    p.pitchSemitones = paramRefs.layerAPitch->load();
    p.pan            = paramRefs.layerAPan->load();
    p.attackMs       = paramRefs.ampAttack->load();
    p.decayMs        = paramRefs.ampDecay->load();
    p.sustain        = paramRefs.ampSustain->load() * 0.01f;
    p.releaseMs      = paramRefs.ampRelease->load();
    return p;
}

void DonKeySamplerAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSpec.sampleRate = sampleRate;
    currentSpec.blockSize  = static_cast<std::uint32_t> (juce::jmax (1, samplesPerBlock));
    currentSpec.channels   = static_cast<std::uint32_t> (juce::jmax (1, getTotalNumOutputChannels()));

    const int preparedBlockSize = juce::jmax (1, samplesPerBlock);

    granularEngine.prepare (sampleRate, preparedBlockSize);
    granularEngine.setParameters (readGranularParams());
    layerABuffer.setSize (2, preparedBlockSize, false, true, false);

    // 20 ms ramps remove "zipper noise" when Level/Master are moved or automated.
    layerAGain.reset (sampleRate, 0.02);
    masterGain.reset (sampleRate, 0.02);
    layerAGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (paramRefs.layerALevel->load(), -59.9f));
    masterGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (paramRefs.masterLevel->load(), -59.9f));

    keyboardState.reset();
}

void DonKeySamplerAudioProcessor::releaseResources()
{
    granularEngine.reset();
}

bool DonKeySamplerAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto outSet = layouts.getMainOutputChannelSet();
    if (outSet != juce::AudioChannelSet::mono() && outSet != juce::AudioChannelSet::stereo())
        return false;

    return true;
}

void DonKeySamplerAudioProcessor::handleMidiEvent (const juce::MidiMessage& message) noexcept
{
    if (message.isNoteOn())
        granularEngine.noteOn (message.getNoteNumber(), message.getFloatVelocity());
    else if (message.isNoteOff())
        granularEngine.noteOff (message.getNoteNumber());
    else if (message.isAllNotesOff() || message.isAllSoundOff())
        granularEngine.allNotesOff();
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
        jassertfalse; // host exceeded the block size announced in prepareToPlay()
        layerABuffer.setSize (2, numSamples, false, false, true);
    }
    layerABuffer.clear (0, numSamples);

    granularEngine.setParameters (readGranularParams());

    // Lock-free sample leases (no locks, no allocations on the audio thread).
    const auto leaseA = sampleManager.acquireSampleForAudioThread (dsp::LayerID::GranularA);
    const auto leaseB = sampleManager.acquireSampleForAudioThread (dsp::LayerID::ClassicB);
    juce::ignoreUnused (leaseB); // Layer B (Classic Sampler) arrives in Phase 3.

    const juce::AudioBuffer<float>* sourceA = leaseA ? &leaseA->buffer : nullptr;
    const double sourceRateA                = leaseA ? leaseA->sampleRate : 0.0;

    //--------------------------------------------------------------------------
    // Layer A: render between MIDI events so every note starts on its exact sample.
    int cursor = 0;
    for (const auto metadata : midiMessages)
    {
        const int eventPos = juce::jlimit (0, numSamples, metadata.samplePosition);
        if (eventPos > cursor)
        {
            granularEngine.render (layerABuffer, cursor, eventPos - cursor, sourceA, sourceRateA);
            cursor = eventPos;
        }
        handleMidiEvent (metadata.getMessage());
    }
    if (cursor < numSamples)
        granularEngine.render (layerABuffer, cursor, numSamples - cursor, sourceA, sourceRateA);

    //--------------------------------------------------------------------------
    // Hybrid summing bus → Master (filters & FX chain are inserted here in Phase 3).
    const bool layerAOn = paramRefs.layerAEnabled->load() >= 0.5f;
    layerAGain.setTargetValue (layerAOn ? juce::Decibels::decibelsToGain (paramRefs.layerALevel->load(), -59.9f) : 0.0f);
    masterGain.setTargetValue (juce::Decibels::decibelsToGain (paramRefs.masterLevel->load(), -59.9f));

    const float* aL = layerABuffer.getReadPointer (0);
    const float* aR = layerABuffer.getReadPointer (1);
    float* outL     = buffer.getWritePointer (0);
    float* outR     = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int i = 0; i < numSamples; ++i)
    {
        const float gain = layerAGain.getNextValue() * masterGain.getNextValue();

        if (outR != nullptr)
        {
            outL[i] = aL[i] * gain;
            outR[i] = aR[i] * gain;
        }
        else
        {
            outL[i] = 0.5f * (aL[i] + aR[i]) * gain; // mono fold-down
        }
    }

    granularEngine.publishTelemetry (grainTelemetry);
}

bool DonKeySamplerAudioProcessor::hasEditor() const
{
    return true;
}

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
