/*
  ==============================================================================
    Don-Key Sampler — Hybrid Dual-Layer Sound Design Sampler
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#include "UI/ScopeDisplays.h"
#include "UI/DonKeyLookAndFeel.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace donkey::ui
{

namespace
{
    void drawScopeBackground (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (Palette::panelRecessed);
        g.fillRoundedRectangle (r, 5.0f);

        g.setColour (juce::Colours::white.withAlpha (0.045f));
        g.drawHorizontalLine (static_cast<int> (r.getCentreY()), r.getX() + 2.0f, r.getRight() - 2.0f);
        g.drawVerticalLine (static_cast<int> (r.getCentreX()), r.getY() + 2.0f, r.getBottom() - 2.0f);

        g.setColour (Palette::panelBorder.withAlpha (0.85f));
        g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
    }

    // Approximate 2nd-order SVF magnitude in dB (-24..+12 dB mapped to 0..1)
    float svfMagNorm (float freqHz, float cutoffHz, float q, bool highPass) noexcept
    {
        const float w  = std::max (0.001f, freqHz / std::max (1.0f, cutoffHz));
        const float w2 = w * w;
        const float denom = std::sqrt ((1.0f - w2) * (1.0f - w2) + (w / q) * (w / q));
        const float mag   = (highPass ? w2 : 1.0f) / std::max (0.0001f, denom);
        const float db    = 20.0f * std::log10 (std::max (0.0001f, mag));
        return juce::jlimit (0.0f, 1.0f, (db + 24.0f) / 36.0f);
    }

    float lfoSample (int shapeIdx, float p) noexcept
    {
        switch (shapeIdx)
        {
            case 0: return std::sin (juce::MathConstants<float>::twoPi * p);            // Sine
            case 1: return p < 0.5f ? (4.0f * p - 1.0f) : (3.0f - 4.0f * p);            // Triangle
            case 2: return 2.0f * p - 1.0f;                                             // Saw
            case 3: return p < 0.5f ? 1.0f : -1.0f;                                     // Square
            case 4: // Deterministic stepped pseudo-random S&H preview
            {
                const int step = static_cast<int> (p * 6.0f);
                constexpr float vals[6] { 0.65f, -0.45f, 0.9f, -0.85f, 0.25f, -0.15f };
                return vals[step % 6];
            }
            default: return 0.0f;
        }
    }

    struct VowelF { float f1, f2, f3; const char* name; };
    constexpr std::array<VowelF, 5> kVowelTable { {
        { 730.0f, 1090.0f, 2440.0f, "A" },
        { 530.0f, 1840.0f, 2480.0f, "E" },
        { 270.0f, 2290.0f, 3010.0f, "I" },
        { 570.0f,  840.0f, 2410.0f, "O" },
        { 300.0f,  870.0f, 2240.0f, "U" }
    } };
} // namespace

//==============================================================================
AdsrScopeComponent::AdsrScopeComponent (const std::atomic<float>* attackMs,
                                        const std::atomic<float>* decayMs,
                                        const std::atomic<float>* sustainPct,
                                        const std::atomic<float>* releaseMs,
                                        juce::Colour accentColour)
    : atk (attackMs), dec (decayMs), sus (sustainPct), rel (releaseMs), accent (accentColour)
{
    startTimerHz (24);
}

void AdsrScopeComponent::timerCallback()
{
    const float a = atk != nullptr ? atk->load() : 15.0f;
    const float d = dec != nullptr ? dec->load() : 250.0f;
    const float s = sus != nullptr ? sus->load() : 80.0f;
    const float r = rel != nullptr ? rel->load() : 600.0f;

    if (std::abs (a - lastA) > 0.05f || std::abs (d - lastD) > 0.05f
        || std::abs (s - lastS) > 0.05f || std::abs (r - lastR) > 0.05f)
    {
        lastA = a; lastD = d; lastS = s; lastR = r;
        repaint();
    }
}

void AdsrScopeComponent::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    drawScopeBackground (g, bounds);

    const auto inner = bounds.reduced (6.0f, 5.0f);
    if (inner.getWidth() < 12.0f || inner.getHeight() < 10.0f)
        return;

    // Compress wide ms ranges via sqrt so both 5 ms plucks and 5 s pads read clearly.
    const float aW = std::sqrt (juce::jmax (1.0f, atk != nullptr ? atk->load() : 15.0f));
    const float dW = std::sqrt (juce::jmax (1.0f, dec != nullptr ? dec->load() : 250.0f));
    const float sL = juce::jlimit (0.0f, 1.0f, (sus != nullptr ? sus->load() : 80.0f) * 0.01f);
    const float rW = std::sqrt (juce::jmax (1.0f, rel != nullptr ? rel->load() : 600.0f));
    const float holdW = std::max (8.0f, (aW + dW + rW) * 0.28f);
    const float total = aW + dW + holdW + rW;

    const float x0 = inner.getX();
    const float y0 = inner.getY();
    const float w  = inner.getWidth();
    const float h  = inner.getHeight();
    const float yBot = y0 + h;

    const float xA = x0 + (aW / total) * w;
    const float xD = xA + (dW / total) * w;
    const float xS = xD + (holdW / total) * w;
    const float yS = yBot - sL * h;

    juce::Path curve;
    curve.startNewSubPath (x0, yBot);
    curve.lineTo (xA, y0);
    curve.quadraticTo (xA + (xD - xA) * 0.25f, yS, xD, yS);
    curve.lineTo (xS, yS);
    curve.quadraticTo (xS + (inner.getRight() - xS) * 0.35f, yBot, inner.getRight(), yBot);

    juce::Path fill = curve;
    fill.lineTo (inner.getRight(), yBot);
    fill.lineTo (x0, yBot);
    fill.closeSubPath();

    g.setColour (accent.withAlpha (0.16f));
    g.fillPath (fill);

    g.setColour (accent.withAlpha (0.35f));
    g.strokePath (curve, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (accent);
    g.strokePath (curve, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Breakpoint dots
    g.setColour (Palette::textPrimary);
    for (const auto& pt : { juce::Point<float> (xA, y0), juce::Point<float> (xD, yS), juce::Point<float> (xS, yS) })
        g.fillEllipse (pt.x - 2.0f, pt.y - 2.0f, 4.0f, 4.0f);
}

//==============================================================================
FilterResponseScopeComponent::FilterResponseScopeComponent (const std::atomic<float>* modeParam,
                                                            const std::atomic<float>* cutoffHz,
                                                            const std::atomic<float>* resonancePct,
                                                            juce::Colour accentColour)
    : mode (modeParam), cutoff (cutoffHz), resonance (resonancePct), accent (accentColour)
{
    startTimerHz (24);
}

void FilterResponseScopeComponent::timerCallback()
{
    const float m = mode != nullptr ? mode->load() : 0.0f;
    const float c = cutoff != nullptr ? cutoff->load() : 12000.0f;
    const float r = resonance != nullptr ? resonance->load() : 15.0f;

    if (std::abs (m - lastMode) > 0.01f || std::abs (c - lastCutoff) > 0.5f || std::abs (r - lastRes) > 0.05f)
    {
        lastMode = m; lastCutoff = c; lastRes = r;
        repaint();
    }
}

void FilterResponseScopeComponent::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    drawScopeBackground (g, bounds);

    const auto inner = bounds.reduced (5.0f, 5.0f);
    const int width  = static_cast<int> (inner.getWidth());
    if (width < 8 || inner.getHeight() < 8.0f)
        return;

    const int modeIdx = juce::jlimit (0, 4, static_cast<int> (std::lround (mode != nullptr ? mode->load() : 0.0f)));
    const float fc    = juce::jlimit (20.0f, 20000.0f, cutoff != nullptr ? cutoff->load() : 12000.0f);
    const float res   = juce::jlimit (0.0f, 1.0f, (resonance != nullptr ? resonance->load() : 15.0f) * 0.01f);
    const float q     = 0.55f + res * 9.0f;

    const float logMin = std::log (20.0f);
    const float logMax = std::log (20000.0f);
    const float morph  = juce::jlimit (0.0f, 4.0f, (std::log (fc) - logMin) / (logMax - logMin) * 4.0f);

    juce::Path p;
    for (int i = 0; i <= width; ++i)
    {
        const float normX = static_cast<float> (i) / static_cast<float> (width);
        const float freq  = std::exp (logMin + normX * (logMax - logMin));
        float normY = 0.66f; // ~0 dB line

        if (modeIdx == 1) // Low-Pass
            normY = svfMagNorm (freq, fc, q, false);
        else if (modeIdx == 2) // High-Pass
            normY = svfMagNorm (freq, fc, q, true);
        else if (modeIdx == 3) // Comb
        {
            const float fComb = juce::jlimit (20.0f, 4000.0f, fc);
            const float fb    = res * 0.9f;
            const float c     = std::cos (juce::MathConstants<float>::twoPi * freq / fComb);
            const float mag   = 1.0f / std::max (0.12f, std::sqrt (1.0f + fb * fb - 2.0f * fb * c));
            const float db    = 20.0f * std::log10 (mag);
            normY             = juce::jlimit (0.0f, 1.0f, (db + 18.0f) / 36.0f);
        }
        else if (modeIdx == 4) // Formant
        {
            const int i0   = std::min (3, static_cast<int> (morph));
            const float fr = morph - static_cast<float> (i0);
            const auto& v0 = kVowelTable[static_cast<std::size_t> (i0)];
            const auto& v1 = kVowelTable[static_cast<std::size_t> (i0 + 1)];
            const float fs[3] { v0.f1 + fr * (v1.f1 - v0.f1),
                                v0.f2 + fr * (v1.f2 - v0.f2),
                                v0.f3 + fr * (v1.f3 - v0.f3) };
            const float bw = 0.14f - res * 0.07f;
            float sum = 0.0f;
            for (int b = 0; b < 3; ++b)
            {
                const float d = (std::log (freq) - std::log (fs[b])) / bw;
                sum += std::exp (-d * d) * (b == 0 ? 0.95f : (b == 1 ? 0.72f : 0.45f));
            }
            normY = juce::jlimit (0.05f, 0.96f, 0.15f + sum * 0.72f);
        }

        const float x = inner.getX() + normX * inner.getWidth();
        const float y = inner.getBottom() - normY * inner.getHeight();
        if (i == 0)
            p.startNewSubPath (x, y);
        else
            p.lineTo (x, y);
    }

    const auto col = modeIdx == 0 ? Palette::textDim : accent;
    if (modeIdx != 0)
    {
        juce::Path fill = p;
        fill.lineTo (inner.getRight(), inner.getBottom());
        fill.lineTo (inner.getX(), inner.getBottom());
        fill.closeSubPath();
        g.setColour (col.withAlpha (0.16f));
        g.fillPath (fill);
    }

    g.setColour (col);
    g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Tiny pedagogical label inside scope
    g.setFont (juce::FontOptions (8.5f, juce::Font::bold));
    g.setColour (modeIdx == 0 ? Palette::textDim : Palette::textSecondary);
    juce::String tag = modeIdx == 0 ? "BYPASS" : (modeIdx == 4
                        ? juce::String ("Vocal: ") + kVowelTable[static_cast<std::size_t> (juce::jlimit (0, 4, static_cast<int> (std::lround (morph))))].name
                        : juce::String ("20 Hz - 20 kHz"));
    g.drawText (tag, inner.reduced (2.0f, 1.0f), juce::Justification::topRight, true);
}

//==============================================================================
LfoWaveScopeComponent::LfoWaveScopeComponent (const std::atomic<float>* shapeParam,
                                              const std::atomic<float>* rateHz,
                                              juce::Colour accentColour)
    : shape (shapeParam), rate (rateHz), accent (accentColour)
{
    startTimerHz (25);
}

void LfoWaveScopeComponent::timerCallback()
{
    const float hz = rate != nullptr ? juce::jlimit (0.05f, 8.0f, rate->load()) : 1.0f;
    phase += hz / 25.0f;
    if (phase >= 1.0f)
        phase -= std::floor (phase);
    repaint();
}

void LfoWaveScopeComponent::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    drawScopeBackground (g, bounds);

    const auto inner = bounds.reduced (4.0f, 4.0f);
    const int width  = static_cast<int> (inner.getWidth());
    if (width < 8 || inner.getHeight() < 8.0f)
        return;

    const int shapeIdx = juce::jlimit (0, 4, static_cast<int> (std::lround (shape != nullptr ? shape->load() : 0.0f)));
    const float midY   = inner.getCentreY();
    const float amp    = inner.getHeight() * 0.40f;

    juce::Path p;
    for (int i = 0; i <= width; ++i)
    {
        const float normX = static_cast<float> (i) / static_cast<float> (width);
        const float val   = lfoSample (shapeIdx, normX);
        const float x     = inner.getX() + normX * inner.getWidth();
        const float y     = midY - val * amp;
        if (i == 0)
            p.startNewSubPath (x, y);
        else
            p.lineTo (x, y);
    }

    g.setColour (accent.withAlpha (0.85f));
    g.strokePath (p, juce::PathStrokeType (1.4f));

    // Animated phase dot
    const float dotX = inner.getX() + phase * inner.getWidth();
    const float dotY = midY - lfoSample (shapeIdx, phase) * amp;
    g.setColour (accent.withAlpha (0.35f));
    g.fillEllipse (dotX - 5.0f, dotY - 5.0f, 10.0f, 10.0f);
    g.setColour (Palette::textPrimary);
    g.fillEllipse (dotX - 2.3f, dotY - 2.3f, 4.6f, 4.6f);
}

} // namespace donkey::ui
