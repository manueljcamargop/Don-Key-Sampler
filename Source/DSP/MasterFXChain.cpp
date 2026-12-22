/*
  ==============================================================================
    Don-Key Sampler — Hybrid Dual-Layer Sound Design Sampler
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#include "DSP/MasterFXChain.h"

#include <algorithm>
#include <cmath>

namespace donkey::dsp
{

namespace
{
    inline float readCircularLinear (const float* data, int size, double readPos) noexcept
    {
        const double sizeD = static_cast<double> (size);
        while (readPos < 0.0)
            readPos += sizeD;
        while (readPos >= sizeD)
            readPos -= sizeD;

        const int i0   = static_cast<int> (readPos) % size;
        const int i1   = (i0 + 1) % size;
        const float fr = static_cast<float> (readPos - std::floor (readPos));
        return data[i0] + fr * (data[i1] - data[i0]);
    }
} // namespace

//==============================================================================
void MasterFXChain::prepare (double sampleRate, int maxBlockSize)
{
    hostSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;

    const auto delaySamples = static_cast<std::size_t> (std::ceil (hostSampleRate * 0.1)) + 16;
    delayL.assign (delaySamples, 0.0f);
    delayR.assign (delaySamples, 0.0f);
    delayWritePos = 0;

    smoothedDelayMs.reset (hostSampleRate, 0.02);
    smoothedDelayMs.setCurrentAndTargetValue (18.0f);

    juce::dsp::ProcessSpec spec;
    spec.sampleRate       = hostSampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32> (std::max (1, maxBlockSize));
    spec.numChannels      = 2;
    reverb.prepare (spec);

    reset();
}

void MasterFXChain::reset() noexcept
{
    shiftL.fill (0.0f);
    shiftR.fill (0.0f);
    shiftWritePos = 0;
    shiftPhase    = 0.0;

    std::fill (delayL.begin(), delayL.end(), 0.0f);
    std::fill (delayR.begin(), delayR.end(), 0.0f);
    delayWritePos = 0;

    reverb.reset();
}

void MasterFXChain::process (juce::AudioBuffer<float>& buffer, const MasterFXParams& params) noexcept
{
    if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0)
        return;

    processSaturation (buffer, params.satDrive, params.satMix);
    processPitchShifter (buffer, params.pitchSemitones, params.pitchMix);
    processMetallicDelay (buffer, params.delayTimeMs, params.delayFeedback, params.delayMix);
    processReverb (buffer, params.reverbSize, params.reverbDamping, params.reverbMix, params.reverbFreeze);
}

void MasterFXChain::processSaturation (juce::AudioBuffer<float>& buffer, float drive, float mix) noexcept
{
    const float m = juce::jlimit (0.0f, 1.0f, mix);
    if (m <= 0.0001f)
        return;

    const float d         = juce::jlimit (0.0f, 1.0f, drive);
    const float preGain   = 1.0f + d * 11.0f;           // 1x .. 12x
    const float norm      = 1.0f / std::tanh (preGain); // peak compensation
    const int numSamples  = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    for (int ch = 0; ch < numChannels; ++ch)
    {
        float* data = buffer.getWritePointer (ch);
        for (int i = 0; i < numSamples; ++i)
        {
            const float dry = data[i];
            const float wet = std::tanh (dry * preGain) * norm;
            data[i]         = dry + m * (wet - dry);
        }
    }
}

void MasterFXChain::processPitchShifter (juce::AudioBuffer<float>& buffer, float semitones, float mix) noexcept
{
    const float m = juce::jlimit (0.0f, 1.0f, mix);
    if (m <= 0.0001f)
        return;

    const double ratio             = juce::jlimit (0.25, 4.0, std::pow (2.0, static_cast<double> (semitones) / 12.0));
    constexpr double shiftWindow   = static_cast<double> (kShiftBufSize / 2);
    const double shiftRate         = (1.0 - ratio) / shiftWindow;

    const int numSamples  = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    float* chL            = buffer.getWritePointer (0);
    float* chR            = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int i = 0; i < numSamples; ++i)
    {
        const float inL = chL[i];
        const float inR = chR != nullptr ? chR[i] : inL;

        shiftL[static_cast<std::size_t> (shiftWritePos)] = inL;
        shiftR[static_cast<std::size_t> (shiftWritePos)] = inR;

        const double p1 = shiftPhase;
        double p2       = shiftPhase + 0.5;
        if (p2 >= 1.0)
            p2 -= 1.0;

        const float w1 = static_cast<float> (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * p1));
        const float w2 = 1.0f - w1;

        const double d1 = p1 * shiftWindow + 2.0;
        const double d2 = p2 * shiftWindow + 2.0;
        const double wp = static_cast<double> (shiftWritePos);

        const float wetL = w1 * readCircularLinear (shiftL.data(), kShiftBufSize, wp - d1)
                         + w2 * readCircularLinear (shiftL.data(), kShiftBufSize, wp - d2);
        chL[i]           = inL + m * (wetL - inL);

        if (chR != nullptr)
        {
            const float wetR = w1 * readCircularLinear (shiftR.data(), kShiftBufSize, wp - d1)
                             + w2 * readCircularLinear (shiftR.data(), kShiftBufSize, wp - d2);
            chR[i]           = inR + m * (wetR - inR);
        }

        shiftWritePos = (shiftWritePos + 1) & kShiftMask;
        shiftPhase += shiftRate;
        while (shiftPhase >= 1.0)
            shiftPhase -= 1.0;
        while (shiftPhase < 0.0)
            shiftPhase += 1.0;
    }
}

void MasterFXChain::processMetallicDelay (juce::AudioBuffer<float>& buffer,
                                          float timeMs,
                                          float feedback,
                                          float mix) noexcept
{
    const float m = juce::jlimit (0.0f, 1.0f, mix);
    if (m <= 0.0001f)
        return;

    const float clampedMs = juce::jlimit (1.0f, 60.0f, timeMs);
    const float fb        = juce::jlimit (0.0f, 0.92f, feedback);
    smoothedDelayMs.setTargetValue (clampedMs);

    const int size        = static_cast<int> (delayL.size());
    const double maxDelay = static_cast<double> (size - 4);
    const int numSamples  = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    float* chL            = buffer.getWritePointer (0);
    float* chR            = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int i = 0; i < numSamples; ++i)
    {
        const double dMs   = static_cast<double> (smoothedDelayMs.getNextValue());
        const double dSmpL = juce::jlimit (2.0, maxDelay, dMs * 0.001 * hostSampleRate);
        // Subtle 7% stereo offset enhances the metallic resonator width.
        const double dSmpR = juce::jlimit (2.0, maxDelay, dSmpL * 1.07);
        const double wp    = static_cast<double> (delayWritePos);

        const float dryL = chL[i];
        const float delL = readCircularLinear (delayL.data(), size, wp - dSmpL);
        delayL[static_cast<std::size_t> (delayWritePos)] = juce::jlimit (-4.0f, 4.0f, dryL + delL * fb);
        chL[i] = dryL + m * (delL - dryL);

        if (chR != nullptr)
        {
            const float dryR = chR[i];
            const float delR = readCircularLinear (delayR.data(), size, wp - dSmpR);
            delayR[static_cast<std::size_t> (delayWritePos)] = juce::jlimit (-4.0f, 4.0f, dryR + delR * fb);
            chR[i] = dryR + m * (delR - dryR);
        }

        delayWritePos = (delayWritePos + 1) % size;
    }
}

void MasterFXChain::processReverb (juce::AudioBuffer<float>& buffer,
                                   float size,
                                   float damping,
                                   float mix,
                                   bool freeze) noexcept
{
    const float m = juce::jlimit (0.0f, 1.0f, mix);
    if (m <= 0.0001f && ! freeze)
        return;

    reverbParams.roomSize   = juce::jlimit (0.0f, 1.0f, size);
    reverbParams.damping    = juce::jlimit (0.0f, 1.0f, damping);
    reverbParams.wetLevel   = m;
    reverbParams.dryLevel   = 1.0f - m * 0.5f;
    reverbParams.width      = 1.0f;
    reverbParams.freezeMode = freeze ? 1.0f : 0.0f;
    reverb.setParameters (reverbParams);

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> context (block);
    reverb.process (context);
}

} // namespace donkey::dsp
