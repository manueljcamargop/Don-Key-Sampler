/*
  ==============================================================================
    Don-Key Sampler — Hybrid Dual-Layer Sound Design Sampler
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#include "DSP/FilterModule.h"

#include <algorithm>
#include <cmath>

namespace donkey::dsp
{

namespace
{
    struct VowelFormants
    {
        float f1;
        float f2;
        float f3;
    };

    // Classic vocal tract formant centers (Hz) for morphing A -> E -> I -> O -> U
    constexpr std::array<VowelFormants, 5> kVowels { {
        { 730.0f, 1090.0f, 2440.0f }, // A
        { 530.0f, 1840.0f, 2480.0f }, // E
        { 270.0f, 2290.0f, 3010.0f }, // I
        { 570.0f,  840.0f, 2410.0f }, // O
        { 300.0f,  870.0f, 2240.0f }  // U
    } };

    inline float readDelayLinear (const std::vector<float>& buf, int writePos, float delaySamples) noexcept
    {
        const int size = static_cast<int> (buf.size());
        float readPos  = static_cast<float> (writePos) - delaySamples;
        while (readPos < 0.0f)
            readPos += static_cast<float> (size);
        while (readPos >= static_cast<float> (size))
            readPos -= static_cast<float> (size);

        const int i0   = static_cast<int> (readPos);
        const int i1   = (i0 + 1) % size;
        const float fr = readPos - static_cast<float> (i0);
        return buf[static_cast<std::size_t> (i0)]
             + fr * (buf[static_cast<std::size_t> (i1)] - buf[static_cast<std::size_t> (i0)]);
    }
} // namespace

//==============================================================================
void FilterModule::prepare (double sampleRate, int maxBlockSize)
{
    hostSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;

    juce::dsp::ProcessSpec spec;
    spec.sampleRate       = hostSampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32> (std::max (1, maxBlockSize));
    spec.numChannels      = 2;

    svfFilter.prepare (spec);
    for (auto& f : formantFilters)
    {
        f.prepare (spec);
        f.setType (juce::dsp::StateVariableTPTFilterType::bandpass);
    }

    // Support comb frequencies down to 20 Hz (50 ms delay) + headroom.
    const auto combSamples = static_cast<std::size_t> (std::ceil (hostSampleRate * 0.06)) + 8;
    combBufL.assign (combSamples, 0.0f);
    combBufR.assign (combSamples, 0.0f);
    combWritePos = 0;

    smoothedCutoff.reset (hostSampleRate, 0.015);
    smoothedRes.reset (hostSampleRate, 0.015);
    smoothedCutoff.setCurrentAndTargetValue (12000.0f);
    smoothedRes.setCurrentAndTargetValue (0.15f);

    lastMode = FilterMode::Off;
    reset();
}

void FilterModule::reset() noexcept
{
    svfFilter.reset();
    for (auto& f : formantFilters)
        f.reset();

    std::fill (combBufL.begin(), combBufL.end(), 0.0f);
    std::fill (combBufR.begin(), combBufR.end(), 0.0f);
    combWritePos = 0;
}

void FilterModule::process (juce::AudioBuffer<float>& buffer, const FilterParams& params) noexcept
{
    const int numSamples  = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numSamples <= 0 || numChannels <= 0)
        return;

    if (params.mode != lastMode)
    {
        reset();
        lastMode = params.mode;
    }

    if (params.mode == FilterMode::Off)
        return;

    const float clampedCutoff = juce::jlimit (20.0f,
                                              static_cast<float> (std::min (20000.0, hostSampleRate * 0.45)),
                                              params.cutoffHz);
    const float clampedRes    = juce::jlimit (0.0f, 1.0f, params.resonance);

    smoothedCutoff.setTargetValue (clampedCutoff);
    smoothedRes.setTargetValue (clampedRes);

    float* chL = buffer.getWritePointer (0);
    float* chR = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;

    if (params.mode == FilterMode::LowPass || params.mode == FilterMode::HighPass)
    {
        svfFilter.setType (params.mode == FilterMode::LowPass
                               ? juce::dsp::StateVariableTPTFilterType::lowpass
                               : juce::dsp::StateVariableTPTFilterType::highpass);

        for (int i = 0; i < numSamples; ++i)
        {
            const float fc = smoothedCutoff.getNextValue();
            const float q  = 0.5f + smoothedRes.getNextValue() * 11.5f; // 0.5 .. 12.0
            svfFilter.setCutoffFrequency (fc);
            svfFilter.setResonance (q);

            chL[i] = svfFilter.processSample (0, chL[i]);
            if (chR != nullptr)
                chR[i] = svfFilter.processSample (1, chR[i]);
        }
        return;
    }

    if (params.mode == FilterMode::Comb)
    {
        const int size        = static_cast<int> (combBufL.size());
        const float maxDelay  = static_cast<float> (size - 2);

        for (int i = 0; i < numSamples; ++i)
        {
            const float fc       = juce::jlimit (20.0f, 4000.0f, smoothedCutoff.getNextValue());
            const float delaySmp = juce::jlimit (2.0f, maxDelay, static_cast<float> (hostSampleRate) / fc);
            const float fb       = smoothedRes.getNextValue() * 0.94f; // keep strictly stable

            const float delL = readDelayLinear (combBufL, combWritePos, delaySmp);
            const float outL = chL[i] + delL * fb;
            combBufL[static_cast<std::size_t> (combWritePos)] = juce::jlimit (-4.0f, 4.0f, outL);
            chL[i] = 0.7f * outL;

            if (chR != nullptr)
            {
                const float delR = readDelayLinear (combBufR, combWritePos, delaySmp);
                const float outR = chR[i] + delR * fb;
                combBufR[static_cast<std::size_t> (combWritePos)] = juce::jlimit (-4.0f, 4.0f, outR);
                chR[i] = 0.7f * outR;
            }

            combWritePos = (combWritePos + 1) % size;
        }
        return;
    }

    if (params.mode == FilterMode::Formant)
    {
        // Map cutoff logarithmically from 20..20000 Hz into a 0..4 vowel morph index.
        const float logMin = std::log (20.0f);
        const float logMax = std::log (20000.0f);
        const float bandGains[kNumFormantBands] { 1.0f, 0.75f, 0.45f };

        for (int i = 0; i < numSamples; ++i)
        {
            const float fc    = smoothedCutoff.getNextValue();
            const float morph = juce::jlimit (0.0f, 4.0f, (std::log (fc) - logMin) / (logMax - logMin) * 4.0f);
            const int idx0    = std::min (3, static_cast<int> (morph));
            const int idx1    = idx0 + 1;
            const float frac  = morph - static_cast<float> (idx0);

            const auto& v0 = kVowels[static_cast<std::size_t> (idx0)];
            const auto& v1 = kVowels[static_cast<std::size_t> (idx1)];
            const float freqs[kNumFormantBands] {
                v0.f1 + frac * (v1.f1 - v0.f1),
                v0.f2 + frac * (v1.f2 - v0.f2),
                v0.f3 + frac * (v1.f3 - v0.f3)
            };

            const float q   = 2.0f + smoothedRes.getNextValue() * 14.0f;
            const float inL = chL[i];
            const float inR = chR != nullptr ? chR[i] : inL;

            float sumL = 0.0f;
            float sumR = 0.0f;
            for (int b = 0; b < kNumFormantBands; ++b)
            {
                auto& f = formantFilters[static_cast<std::size_t> (b)];
                f.setCutoffFrequency (freqs[b]);
                f.setResonance (q);
                sumL += f.processSample (0, inL) * bandGains[b];
                if (chR != nullptr)
                    sumR += f.processSample (1, inR) * bandGains[b];
            }

            chL[i] = sumL * 0.8f;
            if (chR != nullptr)
                chR[i] = sumR * 0.8f;
        }
    }
}

} // namespace donkey::dsp
