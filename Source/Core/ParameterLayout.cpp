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

    juce::String formatMilliseconds (float value, int /*maximumStringLength*/)
    {
        return juce::String (value, 1) + " ms";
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

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> layout;
    layout.reserve (22);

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
    if (parameterID == layerAEnabled)
        return "Activa o silencia la Capa A (Síntesis Granular): descompone la muestra en micro-fragmentos (granos de 5 a 500 ms) para crear nubes y texturas independientes del tiempo.";
    if (parameterID == layerAPosition)
        return "Position (0-100%): Define el punto temporal del archivo de audio donde nacen los granos. Permite congelar un instante tímbrico sin avanzar el tiempo.";
    if (parameterID == layerAGrainSize)
        return "Grain Size (ms): Duración de cada micro-fragmento con ventana suavizada (Hann). Granos cortos (<25 ms) generan modulación en banda lateral; granos largos (>80 ms) conservan el timbre original.";
    if (parameterID == layerADensity)
        return "Density (granos/seg): Tasa de emisión de granos. Densidades bajas producen gotas rítmicas discretas; densidades altas (>30 gr/s) superponen fases formando una nube continua.";
    if (parameterID == layerAJitter)
        return "Jitter (%): Dispersión estocástica alrededor de Position. Rompe las cancelaciones de fase periódicas (filtro peine) aportando riqueza orgánica y estéreo.";
    if (parameterID == layerAPitch)
        return "Pitch Granular (st): Cambia la velocidad de lectura dentro de cada grano (2^(st/12)) sin alterar la posición global, separando altura tonal de duración temporal.";
    if (parameterID == layerAPan)
        return "Pan Capa A: Distribución de energía estereofónica de ley de potencia constante (-3 dB en el centro) entre canal izquierdo y derecho.";
    if (parameterID == layerALevel)
        return "Level Capa A (dB): Ganancia logarítmica en decibelios (A = 10^(dB/20)) de la nube granular antes de sumarse con la Capa B.";

    if (parameterID == layerBEnabled)
        return "Activa o silencia la Capa B (Sampler Clásico / Ataque): aporta el transitorio inicial definido o cuerpo sostenido que complementa a la nube granular.";
    if (parameterID == layerBStart)
        return "Start (%): Índice inicial de lectura en el buffer PCM. Desplazarlo permite recortar silencios o aislar un transitorio específico.";
    if (parameterID == layerBEnd)
        return "End (%): Límite final de lectura o punto de retorno del bucle. Define la ventana temporal activa del sampler clásico.";
    if (parameterID == layerBLoop)
        return "Loop (On/Off): Al alcanzar End, el cabezal regresa cíclicamente a Start para sostener el sonido mientras la nota permanezca activa.";
    if (parameterID == layerBPitch)
        return "Pitch Clásico (st): Transposición cromática en semitonos respecto a la frecuencia de muestreo original del archivo.";
    if (parameterID == layerBRepitch)
        return "Classic Repitch: Al activarse, cambia el tono variando directamente la velocidad de lectura del buffer (como un sampler hardware o cinta: +12 st = doble velocidad y mitad de duración).";
    if (parameterID == layerBPan)
        return "Pan Capa B: Posición espacial izquierda/derecha del transitorio o sampler clásico en el campo estéreo.";
    if (parameterID == layerBLevel)
        return "Level Capa B (dB): Ganancia en decibelios del sampler clásico antes del sumador híbrido.";

    if (parameterID == ampAttack)
        return "Attack (ms): Tiempo que tarda la amplitud en subir de 0 al máximo al pulsar una nota. Ataques cortos (<10 ms) suenan percusivos; largos crean entradas tipo 'swell' o pad.";
    if (parameterID == ampDecay)
        return "Decay (ms): Tiempo de caída desde el pico del ataque hasta el nivel de Sustain, como la energía que pierde una cuerda justo después de ser pulsada.";
    if (parameterID == ampSustain)
        return "Sustain (%): Nivel de amplitud que se mantiene mientras la tecla sigue pulsada. Es un nivel, no un tiempo.";
    if (parameterID == ampRelease)
        return "Release (ms): Tiempo que tarda el sonido en extinguirse al soltar la tecla; simula la resonancia residual de un cuerpo o una sala.";

    if (parameterID == masterLevel)
        return "Master Level (dB): Controla la amplitud final en la salida del plugin tras sumar Capa A + Capa B y la cadena de procesado.";
    if (parameterID == learningMode)
        return "Modo Aprendizaje: Muestra explicaciones acústicas y de procesamiento digital de señales (DSP) al pasar el cursor sobre cualquier control.";

    return {};
}

} // namespace donkey::params
