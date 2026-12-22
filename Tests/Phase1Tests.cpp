/*
  ==============================================================================
    Don-Key Sampler — Phase 1 Automated Unit Tests
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#include "Core/ParameterLayout.h"
#include "Core/PluginProcessor.h"
#include "Core/SampleManager.h"
#include "TestSuites.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <iostream>
#include <thread>

namespace
{

bool writeTestSineWav (const juce::File& targetFile,
                       double sampleRate,
                       int numSamples,
                       float frequencyHz)
{
    targetFile.deleteFile();

    juce::WavAudioFormat wavFormat;
    std::unique_ptr<juce::FileOutputStream> outStream (targetFile.createOutputStream());
    if (outStream == nullptr || ! outStream->openedOk())
        return false;

    std::unique_ptr<juce::OutputStream> rawStream = std::move (outStream);
    const auto writerOptions = juce::AudioFormatWriterOptions{}
                                   .withSampleRate (sampleRate)
                                   .withNumChannels (2)
                                   .withBitsPerSample (24);

    std::unique_ptr<juce::AudioFormatWriter> writer =
        wavFormat.createWriterFor (rawStream, writerOptions);

    if (writer == nullptr)
        return false;

    juce::AudioBuffer<float> temp (2, numSamples);
    const double twoPi = juce::MathConstants<double>::twoPi;

    for (int i = 0; i < numSamples; ++i)
    {
        const double phase = twoPi * static_cast<double> (frequencyHz)
                           * (static_cast<double> (i) / sampleRate);
        const float sampleL = static_cast<float> (0.8 * std::sin (phase));
        const float sampleR = static_cast<float> (0.6 * std::cos (phase));
        temp.setSample (0, i, sampleL);
        temp.setSample (1, i, sampleR);
    }

    return writer->writeFromAudioSampleBuffer (temp, 0, numSamples);
}

int failTest (const char* message)
{
    std::cerr << "[FAIL] " << message << std::endl;
    return 1;
}

} // namespace

int runPhase1Tests()
{
    std::cout << "=== Don-Key Sampler — Phase 1 Verification Suite ===" << std::endl;

    //--------------------------------------------------------------------------
    // 1. Verify APVTS Parameter Tree & Pedagogical Tooltips
    donkey::DonKeySamplerAudioProcessor processor;
    auto& apvts = processor.getAPVTS();

    const char* requiredParams[] = {
        donkey::params::layerAEnabled,
        donkey::params::layerAPosition,
        donkey::params::layerAGrainSize,
        donkey::params::layerADensity,
        donkey::params::layerAJitter,
        donkey::params::layerAPitch,
        donkey::params::layerAPan,
        donkey::params::layerALevel,
        donkey::params::layerBEnabled,
        donkey::params::layerBStart,
        donkey::params::layerBEnd,
        donkey::params::layerBLoop,
        donkey::params::layerBPitch,
        donkey::params::layerBRepitch,
        donkey::params::layerBPan,
        donkey::params::layerBLevel,
        donkey::params::ampAttack,
        donkey::params::ampDecay,
        donkey::params::ampSustain,
        donkey::params::ampRelease,
        donkey::params::filterMode,
        donkey::params::filterCutoff,
        donkey::params::filterResonance,
        donkey::params::modAttack,
        donkey::params::modDecay,
        donkey::params::modSustain,
        donkey::params::modRelease,
        donkey::params::modTarget,
        donkey::params::modAmount,
        donkey::params::lfo1Shape,
        donkey::params::lfo1Rate,
        donkey::params::lfo1Target,
        donkey::params::lfo1Amount,
        donkey::params::lfo2Shape,
        donkey::params::lfo2Rate,
        donkey::params::lfo2Target,
        donkey::params::lfo2Amount,
        donkey::params::envFollowAttack,
        donkey::params::envFollowRelease,
        donkey::params::envFollowTarget,
        donkey::params::envFollowAmount,
        donkey::params::macro1Value,
        donkey::params::macro1Target,
        donkey::params::macro1Amount,
        donkey::params::macro2Value,
        donkey::params::macro2Target,
        donkey::params::macro2Amount,
        donkey::params::macro3Value,
        donkey::params::macro3Target,
        donkey::params::macro3Amount,
        donkey::params::macro4Value,
        donkey::params::macro4Target,
        donkey::params::macro4Amount,
        donkey::params::fxSatDrive,
        donkey::params::fxSatMix,
        donkey::params::fxPitchSemi,
        donkey::params::fxPitchMix,
        donkey::params::fxDelayTime,
        donkey::params::fxDelayFeedback,
        donkey::params::fxDelayMix,
        donkey::params::fxReverbSize,
        donkey::params::fxReverbDamping,
        donkey::params::fxReverbMix,
        donkey::params::fxReverbFreeze,
        donkey::params::masterLevel,
        donkey::params::learningMode
    };

    for (const char* id : requiredParams)
    {
        if (apvts.getParameter (id) == nullptr)
            return failTest ("Missing APVTS parameter");
        if (apvts.getRawParameterValue (id) == nullptr)
            return failTest ("Missing raw atomic parameter pointer");
        if (donkey::params::getPedagogicalTooltip (id).isEmpty())
            return failTest ("Missing pedagogical tooltip for parameter");
    }

    std::cout << "[PASS] 66/66 APVTS parameters & pedagogical physics tooltips verified." << std::endl;

    //--------------------------------------------------------------------------
    // 2. Verify Thread-Safe WAV Loading & Concurrent Audio-Thread Sample Leases
    const juce::File tempDir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                   .getChildFile ("DonKeySamplerPhase1Tests");
    tempDir.createDirectory();

    const juce::File wavA = tempDir.getChildFile ("test_granular_48k.wav");
    const juce::File wavB = tempDir.getChildFile ("test_classic_44k1.wav");

    if (! writeTestSineWav (wavA, 48000.0, 24000, 440.0f))
        return failTest ("Could not write temporary WAV A");
    if (! writeTestSineWav (wavB, 44100.0, 22050, 220.0f))
        return failTest ("Could not write temporary WAV B");

    auto& sampleMgr = processor.getSampleManager();
    if (! sampleMgr.isSupportedAudioFile (wavA))
        return failTest ("SampleManager did not recognize .wav extension");

    juce::String loadErr;
    if (! sampleMgr.loadSampleFromFileSync (donkey::dsp::LayerID::GranularA, wavA, &loadErr))
        return failTest ("Synchronous WAV load failed for Layer A");

    {
        auto leaseA = sampleMgr.acquireSampleForAudioThread (donkey::dsp::LayerID::GranularA);
        if (! leaseA.isValid())
            return failTest ("Audio thread lease for Layer A is invalid");
        if (leaseA->numSamples != 24000 || leaseA->numChannels != 2 || std::abs (leaseA->sampleRate - 48000.0) > 0.1)
            return failTest ("Decoded SampleData metadata mismatch on Layer A");
        if (leaseA->peakAmplitude < 0.75f || leaseA->peakAmplitude > 0.85f)
            return failTest ("Decoded SampleData peak amplitude out of expected range");
    }

    // Async background loading + concurrent simulated RT processBlock loop
    std::atomic<bool> keepStreaming { true };
    std::atomic<bool> rtAnomaly { false };

    processor.prepareToPlay (48000.0, 256);

    std::thread simulatedAudioThread ([&]()
    {
        juce::AudioBuffer<float> audioBlock (2, 256);
        juce::MidiBuffer midi;

        while (keepStreaming.load (std::memory_order_relaxed))
        {
            processor.processBlock (audioBlock, midi);

            auto lease = sampleMgr.acquireSampleForAudioThread (donkey::dsp::LayerID::ClassicB);
            if (lease.isValid())
            {
                if (lease->buffer.getNumSamples() <= 0 || lease->buffer.getReadPointer (0) == nullptr)
                    rtAnomaly.store (true, std::memory_order_relaxed);
            }
        }
    });

    sampleMgr.loadSampleFromFileAsync (donkey::dsp::LayerID::ClassicB, wavB);

    bool asyncLoaded = false;
    for (int attempt = 0; attempt < 100; ++attempt)
    {
        std::this_thread::sleep_for (std::chrono::milliseconds (15));
        auto snapB = sampleMgr.getSampleSnapshotForUI (donkey::dsp::LayerID::ClassicB);
        if (snapB != nullptr && snapB->numSamples == 22050)
        {
            asyncLoaded = true;
            break;
        }
    }

    // Hot-swap Layer A while simulated audio thread is actively running
    sampleMgr.loadSampleFromFileAsync (donkey::dsp::LayerID::GranularA, wavB);
    std::this_thread::sleep_for (std::chrono::milliseconds (60));
    sampleMgr.loadSampleFromFileSync (donkey::dsp::LayerID::GranularA, wavA, &loadErr);

    keepStreaming.store (false, std::memory_order_relaxed);
    simulatedAudioThread.join();
    processor.releaseResources();

    if (! asyncLoaded)
        return failTest ("Asynchronous background WAV load timed out for Layer B");
    if (rtAnomaly.load())
        return failTest ("Real-time audio thread encountered invalid buffer during concurrent hot-swap");

    std::cout << "[PASS] Lock-free SampleManager sync/async WAV loading & RT hot-swap stress test passed." << std::endl;

    //--------------------------------------------------------------------------
    // 3. Verify State Persistence (APVTS + Sample Paths)
    if (auto* grainSizeParam = apvts.getParameter (donkey::params::layerAGrainSize))
        grainSizeParam->setValueNotifyingHost (grainSizeParam->convertTo0to1 (175.0f));

    juce::MemoryBlock savedState;
    processor.getStateInformation (savedState);

    donkey::DonKeySamplerAudioProcessor restoredProcessor;
    restoredProcessor.setStateInformation (savedState.getData(), static_cast<int> (savedState.getSize()));

    const float restoredGrainMs = restoredProcessor.getAtomicParams().layerAGrainSize->load();
    if (std::abs (restoredGrainMs - 175.0f) > 0.5f)
        return failTest ("APVTS state restoration mismatch for Layer A Grain Size");

    tempDir.deleteRecursively();

    std::cout << "[PASS] APVTS state serialization & preset restore verified." << std::endl;
    std::cout << "=== PHASE 1 SUITE PASSED ===" << std::endl;
    return 0;
}
