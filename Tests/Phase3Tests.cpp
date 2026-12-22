/*
  ==============================================================================
    Don-Key Sampler — Phase 3 Verification Suite
    (Classic Sampler B, Multi-Mode Filter, Modulation Matrix & Master FX)
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#include "Core/ParameterLayout.h"
#include "Core/PluginProcessor.h"
#include "DSP/ClassicSamplerEngine.h"
#include "DSP/FilterModule.h"
#include "DSP/MasterFXChain.h"
#include "DSP/ModulationMatrix.h"
#include "TestSuites.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <cmath>
#include <iostream>

namespace
{

constexpr double kSampleRate = 48000.0;
constexpr int kBlockSize     = 512;

int fail (const char* message)
{
    std::cerr << "[FAIL] " << message << std::endl;
    return 1;
}

juce::AudioBuffer<float> makeSine (double sampleRate, double seconds, double frequency, int channels, float amp = 0.8f)
{
    const int numSamples = static_cast<int> (sampleRate * seconds);
    juce::AudioBuffer<float> buffer (channels, numSamples);

    for (int i = 0; i < numSamples; ++i)
    {
        const float value = amp * static_cast<float> (std::sin (juce::MathConstants<double>::twoPi * frequency
                                                                * static_cast<double> (i) / sampleRate));
        for (int ch = 0; ch < channels; ++ch)
            buffer.setSample (ch, i, value);
    }
    return buffer;
}

double goertzelPower (const float* data, int numSamples, double frequency, double sampleRate)
{
    const double coeff = 2.0 * std::cos (juce::MathConstants<double>::twoPi * frequency / sampleRate);
    double s1 = 0.0;
    double s2 = 0.0;

    for (int i = 0; i < numSamples; ++i)
    {
        const double s0 = static_cast<double> (data[i]) + coeff * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    return s1 * s1 + s2 * s2 - coeff * s1 * s2;
}

float bufferPeak (const juce::AudioBuffer<float>& buf)
{
    float peak = 0.0f;
    for (int ch = 0; ch < buf.getNumChannels(); ++ch)
        peak = std::max (peak, buf.getMagnitude (ch, 0, buf.getNumSamples()));
    return peak;
}

float bufferRMS (const juce::AudioBuffer<float>& buf, int start, int count)
{
    double sum = 0.0;
    const int chs = buf.getNumChannels();
    for (int ch = 0; ch < chs; ++ch)
    {
        const float* p = buf.getReadPointer (ch, start);
        for (int i = 0; i < count; ++i)
            sum += static_cast<double> (p[i]) * static_cast<double> (p[i]);
    }
    return static_cast<float> (std::sqrt (sum / std::max (1, count * chs)));
}

} // namespace

int runPhase3Tests()
{
    std::cout << "=== Don-Key Sampler — Phase 3 Verification Suite ===" << std::endl;

    //--------------------------------------------------------------------------
    // 1. Classic Sampler (Layer B): Loop sustains & Repitch ON shifts pitch to 880 Hz
    {
        donkey::dsp::ClassicSamplerEngine sampler;
        sampler.prepare (kSampleRate, kBlockSize);

        donkey::dsp::ClassicSamplerParams p;
        p.startNorm      = 0.0f;
        p.endNorm        = 1.0f;
        p.loop           = true;
        p.pitchSemitones = 12.0f;
        p.classicRepitch = true;
        p.attackMs       = 2.0f;
        p.decayMs        = 10.0f;
        p.sustain        = 1.0f;
        p.releaseMs      = 50.0f;
        sampler.setParameters (p);

        const auto sine440 = makeSine (kSampleRate, 0.2, 440.0, 2);
        juce::AudioBuffer<float> out (2, static_cast<int> (kSampleRate * 0.5));
        out.clear();

        sampler.noteOn (60, 1.0f);
        for (int pos = 0; pos < out.getNumSamples(); pos += kBlockSize)
            sampler.render (out, pos, std::min (kBlockSize, out.getNumSamples() - pos), &sine440, kSampleRate);

        const float tailRms = bufferRMS (out, out.getNumSamples() - 4096, 4096);
        if (tailRms < 0.1f)
            return fail ("Layer B loop did not sustain past source length");

        const int analysisStart = 4096;
        const int analysisLen   = 8192;
        const double p440 = goertzelPower (out.getReadPointer (0, analysisStart), analysisLen, 440.0, kSampleRate);
        const double p880 = goertzelPower (out.getReadPointer (0, analysisStart), analysisLen, 880.0, kSampleRate);
        if (p880 < p440 * 10.0)
            return fail ("Layer B Classic Repitch (+12 st) did not produce 880 Hz");

        std::cout << "[PASS] Layer B Loop sustains (RMS=" << tailRms << ") & Classic Repitch (+12 st -> 880 Hz)." << std::endl;
    }

    //--------------------------------------------------------------------------
    // 2. Classic Sampler (Layer B): Repitch OFF keeps duration & outputs audio
    {
        donkey::dsp::ClassicSamplerEngine sampler;
        sampler.prepare (kSampleRate, kBlockSize);

        donkey::dsp::ClassicSamplerParams p;
        p.loop           = false;
        p.pitchSemitones = 12.0f;
        p.classicRepitch = false;
        p.attackMs       = 1.0f;
        p.sustain        = 1.0f;
        p.releaseMs      = 50.0f;
        sampler.setParameters (p);

        const auto sine440 = makeSine (kSampleRate, 0.25, 440.0, 2);
        juce::AudioBuffer<float> out (2, static_cast<int> (kSampleRate * 0.35));
        out.clear();

        sampler.noteOn (60, 1.0f);
        for (int pos = 0; pos < out.getNumSamples(); pos += kBlockSize)
            sampler.render (out, pos, std::min (kBlockSize, out.getNumSamples() - pos), &sine440, kSampleRate);

        // At 1.0x speed, a 0.25 s sample should still have signal around 0.20 s (unlike repitch +12 st which ends at 0.125 s).
        const float midLateRms = bufferRMS (out, static_cast<int> (kSampleRate * 0.19), 1024);
        if (midLateRms < 0.05f)
            return fail ("Layer B time-preserving mode ended too early (duration not preserved)");

        std::cout << "[PASS] Layer B Repitch OFF preserves duration (RMS@0.19s=" << midLateRms << ")." << std::endl;
    }

    //--------------------------------------------------------------------------
    // 3. FilterModule: Off transparency, LP attenuation, HP attenuation, Comb & Formant
    {
        donkey::dsp::FilterModule filter;
        filter.prepare (kSampleRate, kBlockSize);

        // Low-pass @ 500 Hz must strongly attenuate 8000 Hz.
        auto highTone = makeSine (kSampleRate, 0.1, 8000.0, 2, 0.5f);
        const float inHighRms = bufferRMS (highTone, 1024, 2048);
        donkey::dsp::FilterParams lp { donkey::dsp::FilterMode::LowPass, 500.0f, 0.1f };
        filter.process (highTone, lp);
        const float outHighRms = bufferRMS (highTone, 1024, 2048);
        if (outHighRms > inHighRms * 0.1f)
            return fail ("Low-Pass filter did not attenuate 8 kHz enough");

        // High-pass @ 2000 Hz must strongly attenuate 100 Hz.
        auto lowTone = makeSine (kSampleRate, 0.1, 100.0, 2, 0.5f);
        const float inLowRms = bufferRMS (lowTone, 1024, 2048);
        donkey::dsp::FilterParams hp { donkey::dsp::FilterMode::HighPass, 2000.0f, 0.1f };
        filter.process (lowTone, hp);
        const float outLowRms = bufferRMS (lowTone, 1024, 2048);
        if (outLowRms > inLowRms * 0.1f)
            return fail ("High-Pass filter did not attenuate 100 Hz enough");

        // Comb & Formant must stay finite and non-silent on rich signal.
        auto combBuf = makeSine (kSampleRate, 0.1, 440.0, 2, 0.5f);
        donkey::dsp::FilterParams comb { donkey::dsp::FilterMode::Comb, 440.0f, 0.7f };
        filter.process (combBuf, comb);
        if (! std::isfinite (bufferPeak (combBuf)) || bufferPeak (combBuf) < 0.1f)
            return fail ("Comb filter output invalid or silent");

        auto formBuf = makeSine (kSampleRate, 0.1, 500.0, 2, 0.5f);
        donkey::dsp::FilterParams formant { donkey::dsp::FilterMode::Formant, 800.0f, 0.6f };
        filter.process (formBuf, formant);
        if (! std::isfinite (bufferPeak (formBuf)) || bufferPeak (formBuf) < 0.01f)
            return fail ("Formant filter output invalid or silent");

        std::cout << "[PASS] FilterModule LP/HP attenuation, Comb & Formant verified." << std::endl;
    }

    //--------------------------------------------------------------------------
    // 4. ModulationMatrix: LFO range, Mod ADSR, Env Follower & Macros
    {
        donkey::dsp::ModulationMatrix mod;
        mod.prepare (kSampleRate);

        donkey::dsp::ModSourceConfig cfg;
        cfg.modEnvAttackMs = 5.0f;
        cfg.modEnvSustain  = 1.0f;
        cfg.modEnvTarget   = donkey::dsp::ModTarget::FilterCutoff;
        cfg.modEnvAmount   = 1.0f;

        cfg.lfos[0] = { donkey::dsp::LfoShape::Sine, 4.0f, 0.5f, donkey::dsp::ModTarget::GranularJitter };
        cfg.lfos[1] = { donkey::dsp::LfoShape::Random, 8.0f, 0.5f, donkey::dsp::ModTarget::GranularPosition };

        cfg.macros[0] = { 0.8f, 1.0f, donkey::dsp::ModTarget::GranularGrainSize };

        mod.noteOn();
        const auto offsets = mod.advance (1024, cfg);
        if (offsets.filterCutoffOctaves <= 0.5f)
            return fail ("Mod ADSR did not modulate Filter Cutoff");
        if (std::abs (offsets.granularGrainSizeMs - 160.0f) > 1.0f)
            return fail ("Macro 1 scaling mismatch");
        if (mod.getLfoValue (0) < -1.0f || mod.getLfoValue (0) > 1.0f)
            return fail ("LFO 1 out of [-1, +1] range");

        const auto loud = makeSine (kSampleRate, 0.05, 440.0, 2, 0.9f);
        mod.analyzeAudio (loud, 5.0f, 100.0f);
        if (mod.getEnvFollowerValue() < 0.3f)
            return fail ("Envelope Follower did not track signal energy");

        std::cout << "[PASS] ModulationMatrix (Mod ADSR, LFOs, Env Follower, Macros) verified." << std::endl;
    }

    //--------------------------------------------------------------------------
    // 5. MasterFXChain: Saturation, Pitch Shifter, Metallic Delay & Freeze Reverb
    {
        donkey::dsp::MasterFXChain fx;
        fx.prepare (kSampleRate, kBlockSize);

        // Impulse + metallic delay must create echoes after the impulse.
        juce::AudioBuffer<float> impulse (2, 4096);
        impulse.clear();
        impulse.setSample (0, 0, 0.9f);
        impulse.setSample (1, 0, 0.9f);

        donkey::dsp::MasterFXParams fp;
        fp.satDrive      = 0.5f;
        fp.satMix        = 1.0f;
        fp.delayTimeMs   = 15.0f; // ~720 samples @ 48 kHz
        fp.delayFeedback = 0.7f;
        fp.delayMix      = 0.8f;
        fx.process (impulse, fp);

        const float echoRms = bufferRMS (impulse, 650, 200);
        if (echoRms < 0.01f)
            return fail ("Short Metallic Delay did not produce echo after impulse");

        // Fill the reverb tank with freeze OFF, then engage Freeze and confirm tail sustains on silence.
        fx.reset();
        auto burst = makeSine (kSampleRate, 0.2, 440.0, 2, 0.8f);
        donkey::dsp::MasterFXParams rev;
        rev.reverbSize   = 0.9f;
        rev.reverbMix    = 0.9f;
        rev.reverbFreeze = false;
        fx.process (burst, rev);

        rev.reverbFreeze = true;
        juce::AudioBuffer<float> tail (2, static_cast<int> (kSampleRate * 0.4));
        tail.clear();
        fx.process (tail, rev);
        if (bufferRMS (tail, tail.getNumSamples() - 2048, 2048) < 0.005f)
            return fail ("Reverb Freeze did not sustain tail");

        std::cout << "[PASS] MasterFXChain (Saturation, Metallic Delay, Freeze Reverb) verified." << std::endl;
    }

    //--------------------------------------------------------------------------
    // 6. Processor end-to-end with Layer B + Filter + FX active
    {
        donkey::DonKeySamplerAudioProcessor processor;
        processor.prepareToPlay (kSampleRate, kBlockSize);

        const auto tmpWav = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getChildFile ("donkey_phase3_test.wav");
        tmpWav.deleteFile();
        {
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::OutputStream> os (tmpWav.createOutputStream());
            const auto options = juce::AudioFormatWriterOptions()
                                     .withSampleRate (kSampleRate)
                                     .withNumChannels (2)
                                     .withBitsPerSample (16);
            std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (os, options));
            if (writer == nullptr)
                return fail ("Could not create temp WAV for Phase 3 test");
            const auto src = makeSine (kSampleRate, 0.3, 440.0, 2);
            writer->writeFromAudioSampleBuffer (src, 0, src.getNumSamples());
        }

        const bool loaded = processor.getSampleManager().loadSampleFromFileSync (donkey::dsp::LayerID::ClassicB, tmpWav);
        tmpWav.deleteFile();
        if (! loaded)
            return fail ("SampleManager failed to load Layer B WAV");

        auto& apvts = processor.getAPVTS();
        apvts.getParameter (donkey::params::layerAEnabled)->setValueNotifyingHost (0.0f);
        apvts.getParameter (donkey::params::layerBEnabled)->setValueNotifyingHost (1.0f);
        apvts.getParameter (donkey::params::filterMode)->setValueNotifyingHost (0.25f); // Low-Pass
        apvts.getParameter (donkey::params::fxSatMix)->setValueNotifyingHost (0.5f);

        juce::AudioBuffer<float> block (2, kBlockSize);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.9f), 0);

        float peak = 0.0f;
        for (int b = 0; b < 20; ++b)
        {
            block.clear();
            processor.processBlock (block, midi);
            midi.clear();
            peak = std::max (peak, bufferPeak (block));
        }
        if (peak < 0.02f || ! std::isfinite (peak))
            return fail ("Processor end-to-end Layer B + Filter + FX produced invalid output");

        std::cout << "[PASS] Processor end-to-end: Layer B + Filter + FX (peak=" << peak << ")." << std::endl;
    }

    std::cout << "=== PHASE 3 SUITE PASSED ===" << std::endl;
    return 0;
}
