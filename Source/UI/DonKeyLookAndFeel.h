/*
  ==============================================================================
    Don-Key Sampler — Hybrid Dual-Layer Sound Design Sampler
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace donkey::ui
{

/** Centralized "Estudio / Hardware Don-Key" colour palette. */
namespace Palette
{
    inline const juce::Colour chassisTop     { 0xff22252b };
    inline const juce::Colour chassisBottom  { 0xff14161a };
    inline const juce::Colour panelBg        { 0xff1b1e24 };
    inline const juce::Colour panelRecessed  { 0xff111317 };
    inline const juce::Colour panelBorder    { 0xff343942 };
    inline const juce::Colour panelHighlight { 0xff3f4652 };

    inline const juce::Colour layerA         { 0xff38bdf8 }; // Cyan — Granular Cloud
    inline const juce::Colour layerB         { 0xfff59e0b }; // Amber — Classic / Transient
    inline const juce::Colour filter         { 0xffec4899 }; // Magenta — Filter
    inline const juce::Colour env            { 0xff34d399 }; // Emerald — Envelopes / Mod
    inline const juce::Colour fx             { 0xfffb7185 }; // Coral — Master FX
    inline const juce::Colour macro          { 0xffd97706 }; // Warm Hardware Gold — Macros
    inline const juce::Colour master         { 0xffa78bfa }; // Lavender — Master / Learning
    inline const juce::Colour grain          { 0xffffd27a }; // Warm grain particles

    inline const juce::Colour textPrimary    { 0xfff3f4f6 };
    inline const juce::Colour textSecondary  { 0xff9ca3af };
    inline const juce::Colour textDim        { 0xff6b7280 };
}

/**
 * Native JUCE LookAndFeel implementing the "Estudio / Hardware Don-Key" aesthetic:
 * - Dark brushed aluminum chassis panels with subtle bevel highlights and screws
 * - Machined rotary knobs with glowing value arcs and crisp indicator needles
 * - Hardware LED toggle switches and matte recessed combo boxes
 */
class DonKeyLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    DonKeyLookAndFeel();

    /** Draws a dark brushed-aluminum background across `bounds`. */
    static void drawBrushedChassis (juce::Graphics& g, juce::Rectangle<float> bounds);

    /** Draws a hardware rack module card with bevel border and subtle corner screws. */
    static void drawRackPanel (juce::Graphics& g,
                               juce::Rectangle<int> bounds,
                               juce::Colour accent,
                               const juce::String& title = {});

    void drawRotarySlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPosProportional,
                           float rotaryStartAngle,
                           float rotaryEndAngle,
                           juce::Slider& slider) override;

    void drawToggleButton (juce::Graphics& g,
                           juce::ToggleButton& button,
                           bool shouldDrawButtonAsHighlighted,
                           bool shouldDrawButtonAsDown) override;

    void drawButtonBackground (juce::Graphics& g,
                               juce::Button& button,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override;

    void drawComboBox (juce::Graphics& g,
                       int width, int height,
                       bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox& box) override;

    juce::Label* createSliderTextBox (juce::Slider& slider) override;
};

} // namespace donkey::ui
