/*
  ==============================================================================
    Don-Key Sampler — Phase 2 (Granular Engine) Automated Tests
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#include "Core/ParameterLayout.h"
#include "Core/PluginProcessor.h"
#include "DSP/GranularEngine.h"
#include "TestSuites.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <cmath>
#include <iostream>

namespace
{

using donkey::dsp::GranularEngine;
using donkey::dsp::GranularParams;

constexpr double kSampleRate = 48000.0;
constexpr int kBlockSize     = 512;

int fail (const char* message)
{
    std::cerr << "[FAIL] " << message << std::endl;
    return 1;
}

juce::AudioBuffer<float> makeSine (double sampleRate, double seconds, double frequency, int channels)
{
    const int numSamples = static_cast<int> (sampleRate * seconds);
    juce::AudioBuffer<float> buffer (channels, numSamples);

    for (int i = 0; i < numSamples; ++i)
    {
        const auto value = static_cast<float> (0.8 * std::sin (juce::MathConstants<double>::twoPi * frequency
                                                               * static_cast<double> (i) / sampleRate));
        for (int ch = 0; ch < channels; ++ch)
            buffer.setSample (ch, i, value);
    }
    return buffer;
}

/** Renders `seconds` of the engine output in host-sized blocks into one long buffer. */
juce::AudioBuffer<float> renderSeconds (GranularEngine& engine,
                                        const juce::AudioBuffer<float>* source,
                                        double sourceRate,
                                        double seconds)
{
    const int total = static_cast<int> (kSampleRate * seconds);
    juce::AudioBuffer<float> out (2, total);
    out.clear();

    for (int pos = 0; pos < total; pos += kBlockSize)
        engine.render (out, pos, std::min (kBlockSize, total - pos), source, sourceRate);

    return out;
}

/** Goertzel algorithm: energy of a single frequency bin (cheap "one-bin FFT"). */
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

bool allFinite (const juce::AudioBuffer<float>& buffer)
{
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        const float* d = buffer.getReadPointer (ch);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            if (! std::isfinite (d[i]))
                return false;
    }
    return true;
}

GranularParams deterministicParams()
{
    GranularParams p;
    p.positionNorm = 0.5f;
    p.grainSizeMs  = 80.0f;
    p.densityHz    = 20.0f;
    p.jitterNorm   = 0.0f;
    p.attackMs     = 5.0f;
    p.decayMs      = 50.0f;
    p.sustain      = 1.0f;
    p.releaseMs    = 100.0f;
    return p;
}

bool writeWav (const juce::File& file, const juce::AudioBuffer<float>& buffer, double sampleRate)
{
    file.deleteFile();
    std::unique_ptr<juce::OutputStream> stream (file.createOutputStream());
    if (stream == nullptr)
        return false;

    juce::WavAudioFormat wav;
    const auto options = juce::AudioFormatWriterOptions{}
                             .withSampleRate (sampleRate)
                             .withNumChannels (buffer.getNumChannels())
                             .withBitsPerSample (24);

    auto writer = wav.createWriterFor (stream, options);
    return writer != nullptr && writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
}

} // namespace

int runPhase2Tests()
{
    std::cout << "=== Don-Key Sampler — Phase 2 Granular Engine Suite ===" << std::endl;

    //--------------------------------------------------------------------------
    // 1. Hann window shape
    {
        const donkey::dsp::HannWindowTable window;
        if (std::abs (window.lookup (0.0f)) > 1.0e-6f
            || std::abs (window.lookup (1.0f)) > 1.0e-6f
            || std::abs (window.lookup (0.5f) - 1.0f) > 1.0e-4f
            || std::abs (window.lookup (0.25f) - 0.5f) > 1.0e-3f)
            return fail ("Hann window table has the wrong shape");
    }
    std::cout << "[PASS] Hann window: w(0)=0, w(0.25)=0.5, w(0.5)=1, w(1)=0." << std::endl;

    const auto sine440 = makeSine (kSampleRate, 2.0, 440.0, 1);

    //--------------------------------------------------------------------------
    // 2. Silence without a sample, and silence without notes
    {
        GranularEngine engine;
        engine.prepare (kSampleRate, kBlockSize);
        engine.setParameters (deterministicParams());

        engine.noteOn (60, 1.0f);
        const auto noSource = renderSeconds (engine, nullptr, 0.0, 0.2);
        if (noSource.getMagnitude (0, noSource.getNumSamples()) > 0.0f)
            return fail ("Engine produced audio without a loaded sample");

        engine.reset();
        const auto noNotes = renderSeconds (engine, &sine440, kSampleRate, 0.2);
        if (noNotes.getMagnitude (0, noNotes.getNumSamples()) > 0.0f || engine.getNumActiveGrains() != 0)
            return fail ("Engine produced grains without any MIDI note");
    }
    std::cout << "[PASS] Silent with no sample loaded and with no notes held." << std::endl;

    //--------------------------------------------------------------------------
    // 3. Cloud is produced, finite and bounded; telemetry reflects active grains
    {
        GranularEngine engine;
        engine.prepare (kSampleRate, kBlockSize);
        engine.setParameters (deterministicParams());
        engine.noteOn (60, 1.0f);

        const auto out = renderSeconds (engine, &sine440, kSampleRate, 1.0);
        const float rms  = out.getRMSLevel (0, 0, out.getNumSamples());
        const float peak = out.getMagnitude (0, out.getNumSamples());

        if (! allFinite (out))
            return fail ("Granular output contains NaN/Inf");
        if (rms < 0.05f)
            return fail ("Granular output is too quiet");
        if (peak > 2.0f)
            return fail ("Granular output exceeds safe peak (overlap compensation broken)");

        donkey::dsp::GrainTelemetry telemetry;
        engine.publishTelemetry (telemetry);
        if (telemetry.numActiveGrains.load() <= 0 || telemetry.numActiveVoices.load() != 1)
            return fail ("Telemetry does not report the active grains/voice");

        const float firstPos = telemetry.positionNorm[0].load();
        if (firstPos < 0.45f || firstPos > 0.60f)
            return fail ("Grain read position does not follow the Position parameter");

        std::cout << "[PASS] Cloud rendered: RMS=" << rms << " peak=" << peak
                  << " activeGrains=" << telemetry.numActiveGrains.load() << std::endl;
    }

    //--------------------------------------------------------------------------
    // 4. Pitch independent of time: note 72 (+12 st) turns a 440 Hz source into 880 Hz
    {
        GranularEngine engine;
        engine.prepare (kSampleRate, kBlockSize);
        auto p        = deterministicParams();
        p.grainSizeMs = 200.0f;
        p.densityHz   = 10.0f;
        engine.setParameters (p);
        engine.noteOn (72, 1.0f);

        const auto out  = renderSeconds (engine, &sine440, kSampleRate, 1.0);
        const float* l  = out.getReadPointer (0, 9600);
        const int n     = 24000;
        const double e880 = goertzelPower (l, n, 880.0, kSampleRate);
        const double e440 = goertzelPower (l, n, 440.0, kSampleRate);

        if (e880 < 20.0 * e440)
            return fail ("Pitch shift by MIDI note is incorrect (expected energy at 880 Hz)");

        // Same check with the Pitch parameter instead of the note (-12 st → 220 Hz).
        engine.reset();
        p.pitchSemitones = -12.0f;
        engine.setParameters (p);
        engine.noteOn (60, 1.0f);
        const auto down   = renderSeconds (engine, &sine440, kSampleRate, 1.0);
        const float* d    = down.getReadPointer (0, 9600);
        const double e220 = goertzelPower (d, n, 220.0, kSampleRate);
        const double e440b = goertzelPower (d, n, 440.0, kSampleRate);
        if (e220 < 20.0 * e440b)
            return fail ("Pitch parameter (-12 st) is incorrect (expected energy at 220 Hz)");
    }
    std::cout << "[PASS] Pitch: note 72 → 880 Hz and Pitch -12 st → 220 Hz from a 440 Hz sample." << std::endl;

    //--------------------------------------------------------------------------
    // 5. Sample-rate compensation: a 44.1 kHz file plays at its true pitch in a 48 kHz host
    {
        const auto sine441 = makeSine (44100.0, 2.0, 440.0, 1);
        GranularEngine engine;
        engine.prepare (kSampleRate, kBlockSize);
        auto p        = deterministicParams();
        p.grainSizeMs = 200.0f;
        p.densityHz   = 10.0f;
        engine.setParameters (p);
        engine.noteOn (60, 1.0f);

        const auto out   = renderSeconds (engine, &sine441, 44100.0, 1.0);
        const float* l   = out.getReadPointer (0, 9600);
        const double e440 = goertzelPower (l, 24000, 440.0, kSampleRate);
        const double e479 = goertzelPower (l, 24000, 440.0 * 48000.0 / 44100.0, kSampleRate);
        if (e440 < 5.0 * e479)
            return fail ("Sample-rate conversion between file and host is wrong");
    }
    std::cout << "[PASS] Sample-rate compensation (44.1 kHz file in 48 kHz host keeps 440 Hz)." << std::endl;

    //--------------------------------------------------------------------------
    // 6. Release: after note-off the cloud fades to silence and all grains retire
    {
        GranularEngine engine;
        engine.prepare (kSampleRate, kBlockSize);
        engine.setParameters (deterministicParams());
        engine.noteOn (60, 1.0f);
        renderSeconds (engine, &sine440, kSampleRate, 0.3);

        engine.noteOff (60);
        const auto tail = renderSeconds (engine, &sine440, kSampleRate, 0.5);
        const int lastBlock = tail.getNumSamples() - kBlockSize;
        if (tail.getMagnitude (lastBlock, kBlockSize) > 1.0e-5f)
            return fail ("Cloud did not fade out after note-off + release");
        if (engine.getNumActiveGrains() != 0 || engine.getNumActiveVoices() != 0)
            return fail ("Grains/voices still active after release");
    }
    std::cout << "[PASS] Note-off: ADSR release fades the cloud and retires every grain." << std::endl;

    //--------------------------------------------------------------------------
    // 7. Polyphony limit + voice stealing
    {
        GranularEngine engine;
        engine.prepare (kSampleRate, kBlockSize);
        engine.setParameters (deterministicParams());
        for (int note = 48; note < 60; ++note)
            engine.noteOn (note, 0.8f);

        const auto out = renderSeconds (engine, &sine440, kSampleRate, 0.2);
        if (engine.getNumActiveVoices() != GranularEngine::kMaxVoices)
            return fail ("Voice stealing did not cap polyphony at 8 voices");
        if (! allFinite (out))
            return fail ("Voice stealing produced invalid samples");
    }
    std::cout << "[PASS] 12 notes → 8 voices (oldest stolen without glitches)." << std::endl;

    //--------------------------------------------------------------------------
    // 8. Hot-swap: shorter sample replaces the current one mid-cloud without invalid reads
    {
        GranularEngine engine;
        engine.prepare (kSampleRate, kBlockSize);
        auto p         = deterministicParams();
        p.positionNorm = 0.95f;
        p.jitterNorm   = 1.0f;
        engine.setParameters (p);
        engine.noteOn (60, 1.0f);
        renderSeconds (engine, &sine440, kSampleRate, 0.3);

        const auto tiny = makeSine (kSampleRate, 0.01, 1000.0, 2); // 480 samples
        const auto out  = renderSeconds (engine, &tiny, kSampleRate, 0.3);
        if (! allFinite (out))
            return fail ("Hot-swapping to a tiny sample produced invalid samples");
    }
    std::cout << "[PASS] Hot-swap to a 10 ms stereo sample while grains are playing is safe." << std::endl;

    //--------------------------------------------------------------------------
    // 9. Worst-case CPU: 8 voices, 120 gr/s, 500 ms grains (pool saturated)
    {
        GranularEngine engine;
        engine.prepare (kSampleRate, kBlockSize);
        GranularParams p;
        p.densityHz   = 120.0f;
        p.grainSizeMs = 500.0f;
        p.jitterNorm  = 1.0f;
        engine.setParameters (p);

        const auto stereoSource = makeSine (kSampleRate, 4.0, 330.0, 2);
        for (int note = 60; note < 68; ++note)
            engine.noteOn (note, 0.7f);

        const double seconds = 5.0;
        const double t0      = juce::Time::getMillisecondCounterHiRes();
        const auto out       = renderSeconds (engine, &stereoSource, kSampleRate, seconds);
        const double elapsed = (juce::Time::getMillisecondCounterHiRes() - t0) * 0.001;
        const double cpu     = elapsed / seconds;

        if (! allFinite (out))
            return fail ("Worst-case render produced invalid samples");
        if (cpu > 0.75)
            return fail ("Granular engine is too slow for real time in the worst case");

        std::cout << "[PASS] Worst case (256 grains, stereo, Hermite): "
                  << juce::String (cpu * 100.0, 1) << " % of one core (real-time factor)." << std::endl;
    }

    //--------------------------------------------------------------------------
    // 10. End-to-end: processor + SampleManager + MIDI → audible stereo output
    {
        const juce::File tempDir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                       .getChildFile ("DonKeySamplerPhase2Tests");
        tempDir.createDirectory();
        const juce::File wavFile = tempDir.getChildFile ("cloud_source.wav");

        if (! writeWav (wavFile, makeSine (44100.0, 1.5, 261.63, 2), 44100.0))
            return fail ("Could not write temporary WAV for processor test");

        donkey::DonKeySamplerAudioProcessor processor;
        juce::String error;
        if (! processor.getSampleManager().loadSampleFromFileSync (donkey::dsp::LayerID::GranularA, wavFile, &error))
            return fail ("Processor could not load the sample into Layer A");

        processor.prepareToPlay (kSampleRate, kBlockSize);

        juce::AudioBuffer<float> block (2, kBlockSize);
        float peak = 0.0f;

        for (int b = 0; b < 40; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0)
                midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.9f), 100);

            processor.processBlock (block, midi);
            if (! allFinite (block))
                return fail ("Processor output contains NaN/Inf");
            peak = std::max (peak, block.getMagnitude (0, kBlockSize));
        }

        if (peak < 0.01f)
            return fail ("Processor produced no audible granular output");
        if (processor.getGrainTelemetry().numActiveGrains.load() <= 0)
            return fail ("Processor did not publish grain telemetry for the UI");

        // Layer A disabled → output fades to silence (smoothed gain).
        if (auto* enabled = processor.getAPVTS().getParameter (donkey::params::layerAEnabled))
            enabled->setValueNotifyingHost (0.0f);

        juce::MidiBuffer emptyMidi;
        for (int b = 0; b < 10; ++b)
            processor.processBlock (block, emptyMidi);

        if (block.getMagnitude (0, kBlockSize) > 1.0e-6f)
            return fail ("Disabling Layer A did not silence the output");

        processor.releaseResources();
        tempDir.deleteRecursively();

        std::cout << "[PASS] Processor end-to-end: WAV → SampleManager → MIDI → granular stereo out (peak "
                  << peak << "), Layer A on/off." << std::endl;
    }

    std::cout << "=== PHASE 2 SUITE PASSED ===" << std::endl;
    return 0;
}
