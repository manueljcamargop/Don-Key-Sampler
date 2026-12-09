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
    return 0.0;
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

void DonKeySamplerAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSpec.sampleRate = sampleRate;
    currentSpec.blockSize  = static_cast<std::uint32_t> (juce::jmax (1, samplesPerBlock));
    currentSpec.channels   = static_cast<std::uint32_t> (juce::jmax (1, getTotalNumOutputChannels()));
}

void DonKeySamplerAudioProcessor::releaseResources()
{
}

bool DonKeySamplerAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto outSet = layouts.getMainOutputChannelSet();
    if (outSet != juce::AudioChannelSet::mono() && outSet != juce::AudioChannelSet::stereo())
        return false;

    return true;
}

void DonKeySamplerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                                juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    juce::ignoreUnused (midiMessages);

    // Phase 1 skeleton: clear audio outputs cleanly and verify lock-free sample leases.
    buffer.clear();

    const auto leaseA = sampleManager.acquireSampleForAudioThread (dsp::LayerID::GranularA);
    const auto leaseB = sampleManager.acquireSampleForAudioThread (dsp::LayerID::ClassicB);
    juce::ignoreUnused (leaseA, leaseB);

    // Phase 2 will render Layer A (Granular Engine) using `leaseA` + `paramRefs.layerA*`.
    // Phase 3 will render Layer B (Classic Sampler), filters, modulation & master FX.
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
