/*
  ==============================================================================
    Don-Key Sampler — Hybrid Dual-Layer Sound Design Sampler
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#include "DSP/GranularEngine.h"

#include <algorithm>
#include <cmath>

namespace donkey::dsp
{

namespace
{
    inline int wrapNear (int index, int length) noexcept
    {
        // Indices are at most a couple of samples outside [0, length).
        if (index < 0)
            return index + length;
        if (index >= length)
            return index - length;
        return index;
    }

    /** 4-point, 3rd-order Hermite interpolation with circular wrap-around. */
    inline float readHermite (const float* data, int length, double position) noexcept
    {
        const int i1  = static_cast<int> (position);
        const float t = static_cast<float> (position - static_cast<double> (i1));

        const float y0 = data[wrapNear (i1 - 1, length)];
        const float y1 = data[wrapNear (i1, length)];
        const float y2 = data[wrapNear (i1 + 1, length)];
        const float y3 = data[wrapNear (i1 + 2, length)];

        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);

        return ((c3 * t + c2) * t + c1) * t + y1;
    }

    inline double wrapPosition (double position, double length) noexcept
    {
        if (position >= length || position < 0.0)
        {
            position = std::fmod (position, length);
            if (position < 0.0)
                position += length;
        }
        return position;
    }
} // namespace

//==============================================================================
HannWindowTable::HannWindowTable()
{
    for (int i = 0; i <= kSize; ++i)
    {
        const double phase = static_cast<double> (i) / static_cast<double> (kSize);
        table[static_cast<std::size_t> (i)] =
            static_cast<float> (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * phase));
    }
}

float HannWindowTable::lookup (float phase) const noexcept
{
    const float clamped = juce::jlimit (0.0f, 1.0f, phase);
    const float index   = clamped * static_cast<float> (kSize);
    const int i0        = std::min (static_cast<int> (index), kSize - 1);
    const float frac    = index - static_cast<float> (i0);
    const auto u0       = static_cast<std::size_t> (i0);
    return table[u0] + frac * (table[u0 + 1] - table[u0]);
}

//==============================================================================
void GranularEngine::prepare (double sampleRate, int maxBlockSize)
{
    hostSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    maxBlock       = std::max (1, maxBlockSize);
    envelopeBuffer.setSize (kMaxVoices, maxBlock, false, true, false);

    for (auto& voice : voices)
        voice.envelope.setSampleRate (hostSampleRate);

    applyEnvelopeParameters();
    reset();
}

void GranularEngine::reset() noexcept
{
    for (auto& grain : grains)
        grain.active = false;

    for (auto& voice : voices)
    {
        voice.envelope.reset();
        voice.note                  = -1;
        voice.velocity              = 0.0f;
        voice.lastEnvelope          = 0.0f;
        voice.samplesUntilNextGrain = 0.0;
    }

    numActiveGrains = 0;
    numActiveVoices = 0;
    droppedGrains   = 0;
}

void GranularEngine::setParameters (const GranularParams& newParams) noexcept
{
    params              = newParams;
    params.positionNorm = juce::jlimit (0.0f, 1.0f, params.positionNorm);
    params.jitterNorm   = juce::jlimit (0.0f, 1.0f, params.jitterNorm);
    params.grainSizeMs  = juce::jlimit (1.0f, 2000.0f, params.grainSizeMs);
    params.densityHz    = juce::jlimit (0.1f, 1000.0f, params.densityHz);
    params.pan          = juce::jlimit (-1.0f, 1.0f, params.pan);
    params.sustain      = juce::jlimit (0.0f, 1.0f, params.sustain);
    applyEnvelopeParameters();
}

void GranularEngine::applyEnvelopeParameters() noexcept
{
    const juce::ADSR::Parameters adsr { std::max (0.0f, params.attackMs) * 0.001f,
                                        std::max (0.0f, params.decayMs) * 0.001f,
                                        params.sustain,
                                        std::max (0.0f, params.releaseMs) * 0.001f };

    for (auto& voice : voices)
        voice.envelope.setParameters (adsr);
}

void GranularEngine::noteOn (int midiNote, float velocity) noexcept
{
    int target = -1;

    // 1) Retrigger the same note if it is still sounding.
    for (int v = 0; v < kMaxVoices && target < 0; ++v)
    {
        const auto& voice = voices[static_cast<std::size_t> (v)];
        if (voice.note == midiNote && voice.envelope.isActive())
            target = v;
    }

    // 2) Otherwise take a free voice.
    for (int v = 0; v < kMaxVoices && target < 0; ++v)
    {
        if (! voices[static_cast<std::size_t> (v)].envelope.isActive())
            target = v;
    }

    // 3) Otherwise steal the oldest voice (its envelope continues from the current level: no click).
    if (target < 0)
    {
        target = 0;
        for (int v = 1; v < kMaxVoices; ++v)
        {
            if (voices[static_cast<std::size_t> (v)].startOrder
                < voices[static_cast<std::size_t> (target)].startOrder)
                target = v;
        }
    }

    auto& voice                 = voices[static_cast<std::size_t> (target)];
    voice.note                  = midiNote;
    voice.velocity              = juce::jlimit (0.0f, 1.0f, velocity);
    voice.startOrder            = ++noteClock;
    voice.samplesUntilNextGrain = 0.0; // first grain fires immediately
    voice.envelope.noteOn();
}

void GranularEngine::noteOff (int midiNote) noexcept
{
    for (auto& voice : voices)
    {
        if (voice.note == midiNote && voice.envelope.isActive())
            voice.envelope.noteOff();
    }
}

void GranularEngine::allNotesOff() noexcept
{
    for (auto& voice : voices)
    {
        if (voice.envelope.isActive())
            voice.envelope.noteOff();
    }
}

float GranularEngine::bipolarRandom() noexcept
{
    return random.nextFloat() * 2.0f - 1.0f;
}

double GranularEngine::nextGrainInterval() noexcept
{
    // Asynchronous granular synthesis: the emission period itself is scattered by Jitter.
    const double base    = hostSampleRate / static_cast<double> (params.densityHz);
    const double scatter = 1.0 + static_cast<double> (bipolarRandom() * 0.5f * params.jitterNorm);
    return std::max (1.0, base * scatter);
}

void GranularEngine::spawnGrain (int voiceIndex,
                                 int startDelay,
                                 int sourceLength,
                                 double sourceSampleRate) noexcept
{
    Grain* slot = nullptr;
    for (auto& grain : grains)
    {
        if (! grain.active)
        {
            slot = &grain;
            break;
        }
    }

    if (slot == nullptr)
    {
        ++droppedGrains; // pool exhausted: skip this grain instead of allocating
        return;
    }

    const auto& voice   = voices[static_cast<std::size_t> (voiceIndex)];
    const double length = static_cast<double> (sourceLength);

    // Position + Jitter: 100 % jitter scatters grains ±25 % of the file around Position.
    const double centre = static_cast<double> (params.positionNorm) * length;
    const double spread = static_cast<double> (params.jitterNorm) * 0.25 * length;
    const double start  = wrapPosition (centre + static_cast<double> (bipolarRandom()) * spread, length);

    // Pitch: playback speed inside the grain = 2^(semitones / 12), compensated for sample-rate mismatch.
    const double semitones = static_cast<double> (voice.note - kRootNote)
                           + static_cast<double> (params.pitchSemitones);
    const double ratio     = juce::jlimit (1.0 / 16.0, 16.0, std::pow (2.0, semitones / 12.0));

    const int grainLength = std::max (16, static_cast<int> (std::lround (
                                              static_cast<double> (params.grainSizeMs) * 0.001 * hostSampleRate)));

    // Stereo: base Pan + scatter proportional to Jitter, constant-power (-3 dB centre) pan law.
    const float grainPan = juce::jlimit (-1.0f, 1.0f, params.pan + bipolarRandom() * params.jitterNorm * 0.5f);
    const float angle    = (grainPan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;

    // Overlap compensation: N overlapping uncorrelated grains add up in power → scale by 1/sqrt(N).
    const float overlap = std::max (1.0f, params.densityHz * params.grainSizeMs * 0.001f);
    const float amp     = voice.velocity / std::sqrt (overlap);

    slot->active       = true;
    slot->voice        = voiceIndex;
    slot->sourceLength = sourceLength;
    slot->length       = grainLength;
    slot->age          = 0;
    slot->startDelay   = startDelay;
    slot->readPos      = start;
    slot->increment    = ratio * (sourceSampleRate / hostSampleRate);
    slot->gainL        = std::cos (angle) * amp;
    slot->gainR        = std::sin (angle) * amp;
    slot->panValue     = grainPan;
}

void GranularEngine::render (juce::AudioBuffer<float>& output,
                             int startSample,
                             int numSamples,
                             const juce::AudioBuffer<float>* source,
                             double sourceSampleRate) noexcept
{
    while (numSamples > 0)
    {
        const int chunk = std::min (numSamples, maxBlock);
        renderChunk (output, startSample, chunk, source, sourceSampleRate);
        startSample += chunk;
        numSamples -= chunk;
    }
}

void GranularEngine::renderChunk (juce::AudioBuffer<float>& output,
                                  int startSample,
                                  int numSamples,
                                  const juce::AudioBuffer<float>* source,
                                  double sourceSampleRate) noexcept
{
    if (output.getNumChannels() <= 0 || numSamples <= 0)
        return;

    const bool hasSource = source != nullptr
                        && source->getNumChannels() > 0
                        && source->getNumSamples() > 4
                        && sourceSampleRate > 0.0;
    const int sourceLength = hasSource ? source->getNumSamples() : 0;

    //--------------------------------------------------------------------------
    // 1) Per-voice envelopes + grain scheduling (sample-accurate).
    int activeVoices = 0;
    for (int v = 0; v < kMaxVoices; ++v)
    {
        auto& voice   = voices[static_cast<std::size_t> (v)];
        float* envRow = envelopeBuffer.getWritePointer (v);

        if (! voice.envelope.isActive())
        {
            juce::FloatVectorOperations::clear (envRow, numSamples);
            voice.lastEnvelope = 0.0f;
            continue;
        }

        ++activeVoices;

        for (int i = 0; i < numSamples; ++i)
        {
            envRow[i] = voice.envelope.getNextSample();

            if (hasSource)
            {
                voice.samplesUntilNextGrain -= 1.0;
                if (voice.samplesUntilNextGrain <= 0.0)
                {
                    spawnGrain (v, i, sourceLength, sourceSampleRate);
                    voice.samplesUntilNextGrain += nextGrainInterval();
                }
            }
        }

        voice.lastEnvelope = envRow[numSamples - 1];
    }
    numActiveVoices = activeVoices;

    //--------------------------------------------------------------------------
    // 2) Render every active grain: Hann window x voice envelope x Hermite-interpolated source.
    float* outL = output.getWritePointer (0, startSample);
    float* outR = output.getNumChannels() > 1 ? output.getWritePointer (1, startSample) : nullptr;

    const float* srcL = hasSource ? source->getReadPointer (0) : nullptr;
    const float* srcR = (hasSource && source->getNumChannels() > 1) ? source->getReadPointer (1) : srcL;
    const double lengthD = static_cast<double> (sourceLength);

    int activeGrains = 0;
    for (auto& grain : grains)
    {
        if (! grain.active)
            continue;

        // Sample was removed or hot-swapped to a different length: retire the grain safely.
        if (! hasSource || grain.sourceLength != sourceLength)
        {
            grain.active = false;
            continue;
        }

        const float* envRow  = envelopeBuffer.getReadPointer (grain.voice);
        const float invLength = 1.0f / static_cast<float> (grain.length);

        for (int j = grain.startDelay; j < numSamples && grain.age < grain.length; ++j)
        {
            const float gain = window.lookup (static_cast<float> (grain.age) * invLength) * envRow[j];

            const float sampleL = readHermite (srcL, sourceLength, grain.readPos);
            const float sampleR = (srcR == srcL) ? sampleL : readHermite (srcR, sourceLength, grain.readPos);

            if (outR != nullptr)
            {
                outL[j] += sampleL * gain * grain.gainL;
                outR[j] += sampleR * gain * grain.gainR;
            }
            else
            {
                outL[j] += 0.5f * (sampleL * grain.gainL + sampleR * grain.gainR) * gain;
            }

            grain.readPos = wrapPosition (grain.readPos + grain.increment, lengthD);
            ++grain.age;
        }

        grain.startDelay = 0;

        if (grain.age >= grain.length)
            grain.active = false;
        else
            ++activeGrains;
    }

    numActiveGrains = activeGrains;
}

void GranularEngine::publishTelemetry (GrainTelemetry& telemetry) const noexcept
{
    int count = 0;
    for (const auto& grain : grains)
    {
        if (! grain.active || grain.sourceLength <= 0 || count >= GrainTelemetry::kMaxGrains)
            continue;

        const auto idx      = static_cast<std::size_t> (count);
        const float phase   = static_cast<float> (grain.age) / static_cast<float> (grain.length);
        const float voiceEnv = voices[static_cast<std::size_t> (grain.voice)].lastEnvelope;

        telemetry.positionNorm[idx].store (static_cast<float> (grain.readPos / static_cast<double> (grain.sourceLength)),
                                           std::memory_order_relaxed);
        telemetry.amplitude[idx].store (window.lookup (phase) * voiceEnv, std::memory_order_relaxed);
        telemetry.pan[idx].store (grain.panValue, std::memory_order_relaxed);
        ++count;
    }

    telemetry.numActiveVoices.store (numActiveVoices, std::memory_order_relaxed);
    telemetry.droppedGrains.store (droppedGrains, std::memory_order_relaxed);
    telemetry.numActiveGrains.store (count, std::memory_order_release);
}

} // namespace donkey::dsp
