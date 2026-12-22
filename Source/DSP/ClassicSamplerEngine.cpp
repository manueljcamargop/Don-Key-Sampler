/*
  ==============================================================================
    Don-Key Sampler — Hybrid Dual-Layer Sound Design Sampler
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#include "DSP/ClassicSamplerEngine.h"

#include <algorithm>
#include <cmath>

namespace donkey::dsp
{

namespace
{
    inline float readHermiteClamped (const float* data, int length, double position) noexcept
    {
        const int i1  = static_cast<int> (position);
        const float t = static_cast<float> (position - static_cast<double> (i1));

        const int i0 = std::max (0, i1 - 1);
        const int i2 = std::min (length - 1, i1 + 1);
        const int i3 = std::min (length - 1, i1 + 2);

        const float y0 = data[i0];
        const float y1 = data[juce::jlimit (0, length - 1, i1)];
        const float y2 = data[i2];
        const float y3 = data[i3];

        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);

        return ((c3 * t + c2) * t + c1) * t + y1;
    }

    inline float readCircularLinear (const float* data, int mask, double readPos) noexcept
    {
        const double size = static_cast<double> (mask + 1);
        while (readPos < 0.0)
            readPos += size;
        while (readPos >= size)
            readPos -= size;

        const int i0   = static_cast<int> (readPos) & mask;
        const int i1   = (i0 + 1) & mask;
        const float fr = static_cast<float> (readPos - std::floor (readPos));
        return data[i0] + fr * (data[i1] - data[i0]);
    }
} // namespace

//==============================================================================
void ClassicSamplerEngine::prepare (double sampleRate, int maxBlockSize)
{
    hostSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    maxBlock       = std::max (1, maxBlockSize);

    for (auto& voice : voices)
        voice.envelope.setSampleRate (hostSampleRate);

    applyEnvelopeParameters();
    reset();
}

void ClassicSamplerEngine::reset() noexcept
{
    for (auto& voice : voices)
    {
        voice.playing      = false;
        voice.note         = -1;
        voice.sourceLength = 0;
        voice.velocity     = 0.0f;
        voice.readPos      = 0.0;
        voice.envelope.reset();
        voice.clearShifter();
    }
    numActiveVoices  = 0;
    lastPlayheadNorm = 0.0f;
}

void ClassicSamplerEngine::setParameters (const ClassicSamplerParams& newParams) noexcept
{
    params           = newParams;
    params.startNorm = juce::jlimit (0.0f, 1.0f, params.startNorm);
    params.endNorm   = juce::jlimit (0.0f, 1.0f, params.endNorm);
    params.pan       = juce::jlimit (-1.0f, 1.0f, params.pan);
    params.sustain   = juce::jlimit (0.0f, 1.0f, params.sustain);
    applyEnvelopeParameters();
}

void ClassicSamplerEngine::applyEnvelopeParameters() noexcept
{
    const juce::ADSR::Parameters adsr { std::max (0.0f, params.attackMs) * 0.001f,
                                        std::max (0.0f, params.decayMs) * 0.001f,
                                        params.sustain,
                                        std::max (0.0f, params.releaseMs) * 0.001f };

    for (auto& voice : voices)
        voice.envelope.setParameters (adsr);
}

void ClassicSamplerEngine::noteOn (int midiNote, float velocity) noexcept
{
    int target = -1;

    // 1) Retrigger the same note if active.
    for (int v = 0; v < kMaxVoices && target < 0; ++v)
    {
        const auto& voice = voices[static_cast<std::size_t> (v)];
        if (voice.note == midiNote && voice.playing && voice.envelope.isActive())
            target = v;
    }

    // 2) Take a free voice.
    for (int v = 0; v < kMaxVoices && target < 0; ++v)
    {
        if (! voices[static_cast<std::size_t> (v)].playing)
            target = v;
    }

    // 3) Steal the oldest voice.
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

    auto& voice        = voices[static_cast<std::size_t> (target)];
    voice.playing      = true;
    voice.note         = midiNote;
    voice.sourceLength = 0; // captured on first rendered sample
    voice.velocity     = juce::jlimit (0.0f, 1.0f, velocity);
    voice.readPos      = -1.0; // sentinel: initialize at Start on first sample
    voice.startOrder   = ++noteClock;
    voice.clearShifter();
    voice.envelope.noteOn();
}

void ClassicSamplerEngine::noteOff (int midiNote) noexcept
{
    for (auto& voice : voices)
    {
        if (voice.note == midiNote && voice.playing && voice.envelope.isActive())
            voice.envelope.noteOff();
    }
}

void ClassicSamplerEngine::allNotesOff() noexcept
{
    for (auto& voice : voices)
    {
        if (voice.playing && voice.envelope.isActive())
            voice.envelope.noteOff();
    }
}

void ClassicSamplerEngine::render (juce::AudioBuffer<float>& output,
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

void ClassicSamplerEngine::renderChunk (juce::AudioBuffer<float>& output,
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

    if (! hasSource)
    {
        for (auto& voice : voices)
        {
            voice.playing = false;
            voice.envelope.reset();
        }
        numActiveVoices  = 0;
        lastPlayheadNorm = 0.0f;
        return;
    }

    const int sourceLength = source->getNumSamples();
    const float* srcL      = source->getReadPointer (0);
    const float* srcR      = source->getNumChannels() > 1 ? source->getReadPointer (1) : srcL;

    float* outL = output.getWritePointer (0, startSample);
    float* outR = output.getNumChannels() > 1 ? output.getWritePointer (1, startSample) : nullptr;

    // Ensure start < end with a minimum 4-sample window.
    const double rawStart = static_cast<double> (std::min (params.startNorm, params.endNorm)) * static_cast<double> (sourceLength - 1);
    const double rawEnd   = static_cast<double> (std::max (params.startNorm, params.endNorm)) * static_cast<double> (sourceLength - 1);
    const double startPos = juce::jlimit (0.0, static_cast<double> (sourceLength - 2), rawStart);
    const double endPos   = juce::jlimit (startPos + 1.0, static_cast<double> (sourceLength - 1), rawEnd);
    const double loopLen  = std::max (1.0, endPos - startPos);

    // Constant-power pan law (-3 dB at center).
    const float panAngle = (params.pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
    const float panL     = std::cos (panAngle);
    const float panR     = std::sin (panAngle);

    int activeVoices          = 0;
    std::uint64_t newestOrder = 0;
    float newestPlayhead      = lastPlayheadNorm;

    const double baseRateRatio = sourceSampleRate / hostSampleRate;

    for (auto& voice : voices)
    {
        if (! voice.playing || ! voice.envelope.isActive())
        {
            voice.playing = false;
            continue;
        }

        // First render of this note: anchor read head to Start and latch source length.
        if (voice.readPos < 0.0)
        {
            voice.readPos      = startPos;
            voice.sourceLength = sourceLength;
        }
        else if (voice.sourceLength != sourceLength)
        {
            // Sample hot-swapped while sounding: retire cleanly.
            voice.playing = false;
            voice.envelope.reset();
            continue;
        }

        const double semitones  = static_cast<double> (voice.note - kRootNote)
                                + static_cast<double> (params.pitchSemitones);
        const double pitchRatio = juce::jlimit (1.0 / 16.0, 16.0, std::pow (2.0, semitones / 12.0));

        const double increment = params.classicRepitch ? (pitchRatio * baseRateRatio) : baseRateRatio;
        const bool useShifter  = (! params.classicRepitch) && (std::abs (semitones) > 0.01);

        // Dual-tap delay-line shifter increment (window = kShifterBufSize / 2).
        constexpr double shiftWindow = static_cast<double> (kShifterBufSize / 2);
        const double shiftRate       = (1.0 - pitchRatio) / shiftWindow;

        for (int i = 0; i < numSamples; ++i)
        {
            if (voice.readPos >= endPos)
            {
                if (params.loop)
                {
                    voice.readPos = startPos + std::fmod (voice.readPos - startPos, loopLen);
                }
                else
                {
                    voice.playing = false;
                    voice.envelope.reset();
                    break;
                }
            }

            if (voice.readPos < startPos)
                voice.readPos = startPos;

            float sL = readHermiteClamped (srcL, sourceLength, voice.readPos);
            float sR = (srcR == srcL) ? sL : readHermiteClamped (srcR, sourceLength, voice.readPos);

            if (useShifter)
            {
                voice.shiftL[static_cast<std::size_t> (voice.shiftWritePos)] = sL;
                voice.shiftR[static_cast<std::size_t> (voice.shiftWritePos)] = sR;

                const double p1 = voice.shiftPhase;
                double p2       = voice.shiftPhase + 0.5;
                if (p2 >= 1.0)
                    p2 -= 1.0;

                // Hann crossfade between the two taps so delay wrap-around is click-free.
                const float w1 = static_cast<float> (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * p1));
                const float w2 = 1.0f - w1;

                const double d1 = p1 * shiftWindow + 2.0;
                const double d2 = p2 * shiftWindow + 2.0;
                const double wp = static_cast<double> (voice.shiftWritePos);

                const float shL = w1 * readCircularLinear (voice.shiftL.data(), kShifterMask, wp - d1)
                                + w2 * readCircularLinear (voice.shiftL.data(), kShifterMask, wp - d2);
                const float shR = w1 * readCircularLinear (voice.shiftR.data(), kShifterMask, wp - d1)
                                + w2 * readCircularLinear (voice.shiftR.data(), kShifterMask, wp - d2);

                sL = shL;
                sR = shR;

                voice.shiftWritePos = (voice.shiftWritePos + 1) & kShifterMask;
                voice.shiftPhase += shiftRate;
                while (voice.shiftPhase >= 1.0)
                    voice.shiftPhase -= 1.0;
                while (voice.shiftPhase < 0.0)
                    voice.shiftPhase += 1.0;
            }

            const float env = voice.envelope.getNextSample() * voice.velocity;
            if (! voice.envelope.isActive())
            {
                voice.playing = false;
                break;
            }

            if (outR != nullptr)
            {
                outL[i] += sL * env * panL;
                outR[i] += sR * env * panR;
            }
            else
            {
                outL[i] += 0.5f * (sL * panL + sR * panR) * env;
            }

            voice.readPos += increment;
        }

        if (voice.playing)
        {
            ++activeVoices;
            if (voice.startOrder >= newestOrder)
            {
                newestOrder    = voice.startOrder;
                newestPlayhead = static_cast<float> (voice.readPos / static_cast<double> (sourceLength));
            }
        }
    }

    numActiveVoices  = activeVoices;
    lastPlayheadNorm = activeVoices > 0 ? juce::jlimit (0.0f, 1.0f, newestPlayhead) : 0.0f;
}

void ClassicSamplerEngine::publishTelemetry (ClassicTelemetry& telemetry) const noexcept
{
    telemetry.playheadNorm.store (lastPlayheadNorm, std::memory_order_relaxed);
    telemetry.numActiveVoices.store (numActiveVoices, std::memory_order_release);
}

} // namespace donkey::dsp
