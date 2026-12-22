/*
  ==============================================================================
    Don-Key Sampler — Hybrid Dual-Layer Sound Design Sampler
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#include "Core/ParameterLayout.h"

#include <cmath>
#include <memory>
#include <vector>

namespace donkey::params
{

namespace
{
    juce::String formatPercent (float value, int /*maximumStringLength*/)
    {
        return juce::String (value, 1) + " %";
    }

    juce::String formatSignedPercent (float value, int /*maximumStringLength*/)
    {
        const juce::String prefix = (value > 0.0f) ? "+" : "";
        return prefix + juce::String (value, 1) + " %";
    }

    juce::String formatMilliseconds (float value, int /*maximumStringLength*/)
    {
        return juce::String (value, 1) + " ms";
    }

    juce::String formatHertz (float value, int /*maximumStringLength*/)
    {
        if (value >= 1000.0f)
            return juce::String (value * 0.001f, 2) + " kHz";
        return juce::String (value, value < 10.0f ? 2 : 1) + " Hz";
    }

    juce::String formatGrainsPerSec (float value, int /*maximumStringLength*/)
    {
        return juce::String (value, 1) + " gr/s";
    }

    juce::String formatSemitones (float value, int /*maximumStringLength*/)
    {
        const juce::String prefix = (value > 0.0f) ? "+" : "";
        return prefix + juce::String (value, 2) + " st";
    }

    juce::String formatPan (float value, int /*maximumStringLength*/)
    {
        if (std::abs (value) < 0.005f)
            return "C";

        const int pct = static_cast<int> (std::round (std::abs (value) * 100.0f));
        return juce::String (pct) + (value < 0.0f ? " L" : " R");
    }

    juce::String formatDecibels (float value, int /*maximumStringLength*/)
    {
        if (value <= -59.9f)
            return "-inf dB";

        const juce::String prefix = (value > 0.0f) ? "+" : "";
        return prefix + juce::String (value, 1) + " dB";
    }
} // namespace

juce::StringArray getFilterModeChoices()
{
    return { "Off", "Low-Pass", "High-Pass", "Comb", "Formant" };
}

juce::StringArray getLfoShapeChoices()
{
    return { "Sine", "Triangle", "Saw", "Square", "Random (S&H)" };
}

juce::StringArray getModTargetChoices()
{
    return {
        "Ninguno",
        "Filter Cutoff",
        "Granular Position",
        "Grain Size",
        "Granular Density",
        "Granular Jitter",
        "Layer A Pitch",
        "Saturation Drive"
    };
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> layout;
    layout.reserve (66);

    const auto modTargets = getModTargetChoices();
    const auto lfoShapes  = getLfoShapeChoices();

    //==========================================================================
    // Layer A — Granular Synthesis Engine
    layout.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { layerAEnabled, 1 },
        "Layer A Enabled",
        true));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { layerAPosition, 1 },
        "Layer A Position",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.01f, 1.0f),
        25.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatPercent)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { layerAGrainSize, 1 },
        "Layer A Grain Size",
        juce::NormalisableRange<float> (5.0f, 500.0f, 0.1f, 0.45f),
        80.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatMilliseconds)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { layerADensity, 1 },
        "Layer A Density",
        juce::NormalisableRange<float> (1.0f, 120.0f, 0.1f, 0.5f),
        20.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatGrainsPerSec)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { layerAJitter, 1 },
        "Layer A Jitter",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.01f, 0.7f),
        10.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatPercent)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { layerAPitch, 1 },
        "Layer A Pitch",
        juce::NormalisableRange<float> (-24.0f, 24.0f, 0.01f, 1.0f),
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatSemitones)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { layerAPan, 1 },
        "Layer A Pan",
        juce::NormalisableRange<float> (-1.0f, 1.0f, 0.01f, 1.0f),
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatPan)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { layerALevel, 1 },
        "Layer A Level",
        juce::NormalisableRange<float> (-60.0f, 6.0f, 0.1f, 1.8f),
        -3.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatDecibels)));

    //==========================================================================
    // Layer B — Classic / Attack Sampler
    layout.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { layerBEnabled, 1 },
        "Layer B Enabled",
        true));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { layerBStart, 1 },
        "Layer B Start",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.01f, 1.0f),
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatPercent)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { layerBEnd, 1 },
        "Layer B End",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.01f, 1.0f),
        100.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatPercent)));

    layout.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { layerBLoop, 1 },
        "Layer B Loop",
        false));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { layerBPitch, 1 },
        "Layer B Pitch",
        juce::NormalisableRange<float> (-24.0f, 24.0f, 0.01f, 1.0f),
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatSemitones)));

    layout.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { layerBRepitch, 1 },
        "Layer B Classic Repitch",
        true));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { layerBPan, 1 },
        "Layer B Pan",
        juce::NormalisableRange<float> (-1.0f, 1.0f, 0.01f, 1.0f),
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatPan)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { layerBLevel, 1 },
        "Layer B Level",
        juce::NormalisableRange<float> (-60.0f, 6.0f, 0.1f, 1.8f),
        -3.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatDecibels)));

    //==========================================================================
    // Amplitude Envelope (ADSR 1)
    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ampAttack, 1 },
        "Amp Attack",
        juce::NormalisableRange<float> (0.5f, 5000.0f, 0.1f, 0.3f),
        15.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatMilliseconds)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ampDecay, 1 },
        "Amp Decay",
        juce::NormalisableRange<float> (1.0f, 5000.0f, 0.1f, 0.3f),
        250.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatMilliseconds)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ampSustain, 1 },
        "Amp Sustain",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f, 1.0f),
        80.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatPercent)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ampRelease, 1 },
        "Amp Release",
        juce::NormalisableRange<float> (5.0f, 10000.0f, 0.1f, 0.3f),
        600.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatMilliseconds)));

    //==========================================================================
    // Filter Stage (Phase 3)
    layout.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { filterMode, 1 },
        "Filter Mode",
        getFilterModeChoices(),
        0));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { filterCutoff, 1 },
        "Filter Cutoff",
        juce::NormalisableRange<float> (20.0f, 20000.0f, 1.0f, 0.25f),
        12000.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatHertz)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { filterResonance, 1 },
        "Filter Resonance",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f, 1.0f),
        15.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatPercent)));

    //==========================================================================
    // Modulation Envelope (ADSR 2 — Mod)
    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { modAttack, 1 },
        "Mod Attack",
        juce::NormalisableRange<float> (0.5f, 5000.0f, 0.1f, 0.3f),
        20.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatMilliseconds)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { modDecay, 1 },
        "Mod Decay",
        juce::NormalisableRange<float> (1.0f, 5000.0f, 0.1f, 0.3f),
        300.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatMilliseconds)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { modSustain, 1 },
        "Mod Sustain",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f, 1.0f),
        50.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatPercent)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { modRelease, 1 },
        "Mod Release",
        juce::NormalisableRange<float> (5.0f, 10000.0f, 0.1f, 0.3f),
        400.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatMilliseconds)));

    layout.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { modTarget, 1 },
        "Mod Env Target",
        modTargets,
        0));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { modAmount, 1 },
        "Mod Env Amount",
        juce::NormalisableRange<float> (-100.0f, 100.0f, 0.1f, 1.0f),
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatSignedPercent)));

    //==========================================================================
    // LFO 1
    layout.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { lfo1Shape, 1 },
        "LFO 1 Shape",
        lfoShapes,
        0));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { lfo1Rate, 1 },
        "LFO 1 Rate",
        juce::NormalisableRange<float> (0.05f, 20.0f, 0.01f, 0.4f),
        1.2f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatHertz)));

    layout.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { lfo1Target, 1 },
        "LFO 1 Target",
        modTargets,
        0));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { lfo1Amount, 1 },
        "LFO 1 Amount",
        juce::NormalisableRange<float> (-100.0f, 100.0f, 0.1f, 1.0f),
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatSignedPercent)));

    //==========================================================================
    // LFO 2
    layout.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { lfo2Shape, 1 },
        "LFO 2 Shape",
        lfoShapes,
        1));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { lfo2Rate, 1 },
        "LFO 2 Rate",
        juce::NormalisableRange<float> (0.05f, 20.0f, 0.01f, 0.4f),
        0.4f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatHertz)));

    layout.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { lfo2Target, 1 },
        "LFO 2 Target",
        modTargets,
        0));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { lfo2Amount, 1 },
        "LFO 2 Amount",
        juce::NormalisableRange<float> (-100.0f, 100.0f, 0.1f, 1.0f),
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatSignedPercent)));

    //==========================================================================
    // Envelope Follower
    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { envFollowAttack, 1 },
        "Env Follower Attack",
        juce::NormalisableRange<float> (1.0f, 200.0f, 0.1f, 0.5f),
        10.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatMilliseconds)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { envFollowRelease, 1 },
        "Env Follower Release",
        juce::NormalisableRange<float> (10.0f, 500.0f, 0.1f, 0.5f),
        120.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatMilliseconds)));

    layout.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { envFollowTarget, 1 },
        "Env Follower Target",
        modTargets,
        0));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { envFollowAmount, 1 },
        "Env Follower Amount",
        juce::NormalisableRange<float> (-100.0f, 100.0f, 0.1f, 1.0f),
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatSignedPercent)));

    //==========================================================================
    // 4 Assignable Macros (default targets showcase hybrid sound design)
    auto addMacro = [&] (const char* valId, const char* tgtId, const char* amtId,
                         const char* label, int defaultTarget)
    {
        layout.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { valId, 1 },
            juce::String (label) + " Value",
            juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f, 1.0f),
            0.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatPercent)));

        layout.push_back (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { tgtId, 1 },
            juce::String (label) + " Target",
            modTargets,
            defaultTarget));

        layout.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { amtId, 1 },
            juce::String (label) + " Amount",
            juce::NormalisableRange<float> (-100.0f, 100.0f, 0.1f, 1.0f),
            50.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatSignedPercent)));
    };

    addMacro (macro1Value, macro1Target, macro1Amount, "Macro 1", 3); // Grain Size
    addMacro (macro2Value, macro2Target, macro2Amount, "Macro 2", 1); // Filter Cutoff
    addMacro (macro3Value, macro3Target, macro3Amount, "Macro 3", 5); // Granular Jitter
    addMacro (macro4Value, macro4Target, macro4Amount, "Macro 4", 7); // Saturation Drive

    //==========================================================================
    // Master FX Chain
    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { fxSatDrive, 1 },
        "Saturation Drive",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f, 1.0f),
        20.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatPercent)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { fxSatMix, 1 },
        "Saturation Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f, 1.0f),
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatPercent)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { fxPitchSemi, 1 },
        "Pitch Shifter Semitones",
        juce::NormalisableRange<float> (-12.0f, 12.0f, 0.01f, 1.0f),
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatSemitones)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { fxPitchMix, 1 },
        "Pitch Shifter Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f, 1.0f),
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatPercent)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { fxDelayTime, 1 },
        "Metallic Delay Time",
        juce::NormalisableRange<float> (1.0f, 60.0f, 0.1f, 0.6f),
        18.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatMilliseconds)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { fxDelayFeedback, 1 },
        "Metallic Delay Feedback",
        juce::NormalisableRange<float> (0.0f, 92.0f, 0.1f, 1.0f),
        35.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatPercent)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { fxDelayMix, 1 },
        "Metallic Delay Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f, 1.0f),
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatPercent)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { fxReverbSize, 1 },
        "Reverb Size",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f, 1.0f),
        55.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatPercent)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { fxReverbDamping, 1 },
        "Reverb Damping",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f, 1.0f),
        45.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatPercent)));

    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { fxReverbMix, 1 },
        "Reverb Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f, 1.0f),
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatPercent)));

    layout.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { fxReverbFreeze, 1 },
        "Reverb Freeze",
        false));

    //==========================================================================
    // Global Output & Pedagogical Learning Mode
    layout.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { masterLevel, 1 },
        "Master Level",
        juce::NormalisableRange<float> (-60.0f, 6.0f, 0.1f, 1.8f),
        0.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatDecibels)));

    layout.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { learningMode, 1 },
        "Modo Aprendizaje",
        true));

    return { layout.begin(), layout.end() };
}

juce::String getPedagogicalTooltip (const juce::String& parameterID)
{
    auto u = [] (const char* s) { return juce::String::fromUTF8 (s); };

    if (parameterID == layerAEnabled)
        return u ("Activa o silencia la Capa A (Síntesis Granular): descompone la muestra en micro-fragmentos (granos de 5 a 500 ms) para crear nubes y texturas independientes del tiempo.");
    if (parameterID == layerAPosition)
        return u ("Position (0-100%): Define el punto temporal del archivo de audio donde nacen los granos. Permite congelar un instante tímbrico sin avanzar el tiempo.");
    if (parameterID == layerAGrainSize)
        return u ("Grain Size (ms): Duración de cada micro-fragmento con ventana suavizada (Hann). Granos cortos (<25 ms) generan modulación en banda lateral; granos largos (>80 ms) conservan el timbre original.");
    if (parameterID == layerADensity)
        return u ("Density (granos/seg): Tasa de emisión de granos. Densidades bajas producen gotas rítmicas discretas; densidades altas (>30 gr/s) superponen fases formando una nube continua.");
    if (parameterID == layerAJitter)
        return u ("Jitter (%): Dispersión estocástica alrededor de Position. Rompe las cancelaciones de fase periódicas (filtro peine) aportando riqueza orgánica y estéreo.");
    if (parameterID == layerAPitch)
        return u ("Pitch Granular (st): Cambia la velocidad de lectura dentro de cada grano (2^(st/12)) sin alterar la posición global, separando altura tonal de duración temporal.");
    if (parameterID == layerAPan)
        return u ("Pan Capa A: Distribución de energía estereofónica de ley de potencia constante (-3 dB en el centro) entre canal izquierdo y derecho.");
    if (parameterID == layerALevel)
        return u ("Level Capa A (dB): Ganancia logarítmica en decibelios (A = 10^(dB/20)) de la nube granular antes de sumarse con la Capa B.");

    if (parameterID == layerBEnabled)
        return u ("Activa o silencia la Capa B (Sampler Clásico / Ataque): aporta el transitorio inicial definido o cuerpo sostenido que complementa a la nube granular.");
    if (parameterID == layerBStart)
        return u ("Start (%): Índice inicial de lectura en el buffer PCM. Desplazarlo permite recortar silencios o aislar un transitorio específico.");
    if (parameterID == layerBEnd)
        return u ("End (%): Límite final de lectura o punto de retorno del bucle. Define la ventana temporal activa del sampler clásico.");
    if (parameterID == layerBLoop)
        return u ("Loop (On/Off): Al alcanzar End, el cabezal regresa cíclicamente a Start para sostener el sonido mientras la nota permanezca activa.");
    if (parameterID == layerBPitch)
        return u ("Pitch Clásico (st): Transposición cromática en semitonos respecto a la frecuencia de muestreo original del archivo.");
    if (parameterID == layerBRepitch)
        return u ("Classic Repitch: Al activarse, cambia el tono variando directamente la velocidad de lectura del buffer (como un sampler hardware o cinta: +12 st = doble velocidad y mitad de duración).");
    if (parameterID == layerBPan)
        return u ("Pan Capa B: Posición espacial izquierda/derecha del transitorio o sampler clásico en el campo estéreo.");
    if (parameterID == layerBLevel)
        return u ("Level Capa B (dB): Ganancia en decibelios del sampler clásico antes del sumador híbrido.");

    if (parameterID == ampAttack)
        return u ("Attack (ms): Tiempo que tarda la amplitud en subir de 0 al máximo al pulsar una nota. Ataques cortos (<10 ms) suenan percusivos; largos crean entradas tipo 'swell' o pad.");
    if (parameterID == ampDecay)
        return u ("Decay (ms): Tiempo de caída desde el pico del ataque hasta el nivel de Sustain, como la energía que pierde una cuerda justo después de ser pulsada.");
    if (parameterID == ampSustain)
        return u ("Sustain (%): Nivel de amplitud que se mantiene mientras la tecla sigue pulsada. Es un nivel, no un tiempo.");
    if (parameterID == ampRelease)
        return u ("Release (ms): Tiempo que tarda el sonido en extinguirse al soltar la tecla; simula la resonancia residual de un cuerpo o una sala.");

    if (parameterID == filterMode)
        return u ("Topología del filtro: LP/HP (SVF sin retardo), Comb (línea de retardo con realimentación, f = 1/t) o Formant (3 filtros paso-banda que simulan vocales A-E-I-O-U).");
    if (parameterID == filterCutoff)
        return u ("Cutoff (Hz): Frecuencia de corte en LP/HP, frecuencia fundamental de resonancia en Comb (1/delay) o morph vocálico (A→U) en Formant.");
    if (parameterID == filterResonance)
        return u ("Resonance (%): Aumenta el factor Q (enfatiza la frecuencia de corte) o la realimentación del filtro peine (Comb) creando timbres metálicos.");

    if (parameterID == modAttack || parameterID == modDecay || parameterID == modSustain || parameterID == modRelease
        || parameterID == modTarget || parameterID == modAmount)
        return u ("ADSR 2 (Modulación): Envolvente auxiliar independiente del volumen que puede mover en el tiempo el filtro, los granos, el pitch o la saturación.");

    if (parameterID == lfo1Shape || parameterID == lfo2Shape)
        return u ("Forma del LFO: Define la trayectoria periódica o aleatoria (Sample & Hold) que modula suavemente o de forma escalonada el destino elegido.");
    if (parameterID == lfo1Rate || parameterID == lfo2Rate)
        return u ("Rate LFO (Hz): Frecuencia en ciclos por segundo del oscilador de baja frecuencia. Valores bajos (<1 Hz) crean evolución lenta; altos añaden vibrato o trémolo.");
    if (parameterID == lfo1Target || parameterID == lfo2Target
        || parameterID == lfo1Amount || parameterID == lfo2Amount)
        return u ("Asignación de LFO: Conecta el oscilador a un destino DSP con profundidad bipolar (-100% invierte la fase de modulación).");

    if (parameterID == envFollowAttack || parameterID == envFollowRelease
        || parameterID == envFollowTarget || parameterID == envFollowAmount)
        return u ("Envelope Follower: Mide en tiempo real la energía pico del audio sumado y la convierte en una señal de control dinámica (ej. abrir el filtro al golpear más fuerte).");

    if (parameterID.startsWith ("macro"))
        return u ("Macro asignable: Control de alto nivel pensado para interpretación en directo y automatización rápida de un parámetro clave del diseño sonoro.");

    if (parameterID == fxSatDrive || parameterID == fxSatMix)
        return u ("Saturación (tanh): Aplica recorte suave armónico con compensación de ganancia para añadir calidez, densidad espectral y pegada.");
    if (parameterID == fxPitchSemi || parameterID == fxPitchMix)
        return u ("Pitch Shifter Master: Desplazamiento de altura en tiempo real con doble tap y ventana Hann para crear octavas, quintas o texturas disonantes.");
    if (parameterID == fxDelayTime || parameterID == fxDelayFeedback || parameterID == fxDelayMix)
        return u ("Delay metálico corto (1-60 ms): Ecos tan próximos que el oído los funde con el timbre (efecto Haas / resonador tipo flanger o tubo metálico).");
    if (parameterID == fxReverbSize || parameterID == fxReverbDamping
        || parameterID == fxReverbMix || parameterID == fxReverbFreeze)
        return u ("Reverb con Freeze: Simula un espacio acústico; activar Freeze bloquea la cola en un dron sostenido infinito (realimentación ≈ 100%).");

    if (parameterID == masterLevel)
        return u ("Master Level (dB): Controla la amplitud final en la salida del plugin tras sumar Capa A + Capa B y la cadena de procesado.");
    if (parameterID == learningMode)
        return u ("Modo Aprendizaje: Muestra explicaciones acústicas y de procesamiento digital de señales (DSP) al pasar el cursor sobre cualquier control.");

    return {};
}

} // namespace donkey::params
