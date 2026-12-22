/*
  ==============================================================================
    Don-Key Sampler — Hybrid Dual-Layer Sound Design Sampler
    Copyright (C) 2026 Manuel Camargo — Don-Key Plugins
    License: GNU General Public License v3.0 (GPLv3)
  ==============================================================================
*/

#include "UI/DonKeyLookAndFeel.h"

#include <cmath>

namespace donkey::ui
{

DonKeyLookAndFeel::DonKeyLookAndFeel()
{
    setColour (juce::PopupMenu::backgroundColourId, Palette::panelRecessed);
    setColour (juce::PopupMenu::textColourId, Palette::textPrimary);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Palette::macro.withAlpha (0.35f));
    setColour (juce::PopupMenu::highlightedTextColourId, Palette::textPrimary);

    setColour (juce::ComboBox::backgroundColourId, Palette::panelRecessed);
    setColour (juce::ComboBox::textColourId, Palette::textPrimary);
    setColour (juce::ComboBox::outlineColourId, Palette::panelBorder);
    setColour (juce::ComboBox::arrowColourId, Palette::textSecondary);

    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xf2111317));
    setColour (juce::TooltipWindow::textColourId, Palette::textPrimary);
    setColour (juce::TooltipWindow::outlineColourId, Palette::macro.withAlpha (0.7f));
}

void DonKeyLookAndFeel::drawBrushedChassis (juce::Graphics& g, juce::Rectangle<float> bounds)
{
    juce::ColourGradient grad (Palette::chassisTop, bounds.getTopLeft(),
                               Palette::chassisBottom, bounds.getBottomLeft(),
                               false);
    g.setGradientFill (grad);
    g.fillRect (bounds);

    // Subtle horizontal brushed-aluminum streaks.
    g.setColour (juce::Colours::white.withAlpha (0.018f));
    const int startY = static_cast<int> (bounds.getY());
    const int endY   = static_cast<int> (bounds.getBottom());
    for (int y = startY; y < endY; y += 3)
        g.drawHorizontalLine (y, bounds.getX(), bounds.getRight());

    g.setColour (juce::Colours::black.withAlpha (0.06f));
    for (int y = startY + 1; y < endY; y += 4)
        g.drawHorizontalLine (y, bounds.getX(), bounds.getRight());
}

void DonKeyLookAndFeel::drawRackPanel (juce::Graphics& g,
                                       juce::Rectangle<int> bounds,
                                       juce::Colour accent,
                                       const juce::String& title)
{
    const auto r = bounds.toFloat();

    // Subtle drop shadow
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (r.translated (0.0f, 2.0f), 8.0f);

    // Brushed module face
    juce::ColourGradient face (Palette::panelBg.brighter (0.04f), r.getTopLeft(),
                               Palette::panelBg.darker (0.08f), r.getBottomLeft(),
                               false);
    g.setGradientFill (face);
    g.fillRoundedRectangle (r, 8.0f);

    // Accent top edge strip
    g.setColour (accent.withAlpha (0.55f));
    g.fillRoundedRectangle (r.getX() + 10.0f, r.getY() + 1.0f, r.getWidth() - 20.0f, 2.2f, 1.1f);

    // Outer metallic border
    g.setColour (Palette::panelBorder);
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.1f);

    // Small decorative corner screws
    auto drawScrew = [&g] (float cx, float cy)
    {
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillEllipse (cx - 2.5f, cy - 2.5f, 5.0f, 5.0f);
        g.setColour (Palette::panelHighlight.withAlpha (0.65f));
        g.drawEllipse (cx - 2.2f, cy - 2.2f, 4.4f, 4.4f, 0.8f);
        g.drawLine (cx - 1.5f, cy - 1.0f, cx + 1.5f, cy + 1.0f, 0.7f);
    };
    drawScrew (r.getX() + 8.0f, r.getY() + 8.0f);
    drawScrew (r.getRight() - 8.0f, r.getY() + 8.0f);
    drawScrew (r.getX() + 8.0f, r.getBottom() - 8.0f);
    drawScrew (r.getRight() - 8.0f, r.getBottom() - 8.0f);

    if (title.isNotEmpty())
    {
        g.setColour (accent);
        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        g.drawText (title,
                    bounds.reduced (16, 6).removeFromTop (18),
                    juce::Justification::centredLeft,
                    true);
    }
}

void DonKeyLookAndFeel::drawRotarySlider (juce::Graphics& g,
                                          int x, int y, int width, int height,
                                          float sliderPosProportional,
                                          float rotaryStartAngle,
                                          float rotaryEndAngle,
                                          juce::Slider& slider)
{
    const auto bounds    = juce::Rectangle<float> (static_cast<float> (x),
                                                   static_cast<float> (y),
                                                   static_cast<float> (width),
                                                   static_cast<float> (height)).reduced (2.0f);
    const float diameter = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const float radius   = diameter * 0.5f;
    const auto centre    = bounds.getCentre();
    const float arcRad   = radius - 2.5f;
    const float knobRad  = juce::jmax (6.0f, radius - 7.0f);
    const float angle    = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
    const auto accent    = slider.findColour (juce::Slider::rotarySliderFillColourId);

    // 1) Outer recessed value track
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRad, arcRad, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (Palette::panelRecessed);
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // 2) Active glowing arc
    if (sliderPosProportional > 0.001f)
    {
        juce::Path valueArc;
        valueArc.addCentredArc (centre.x, centre.y, arcRad, arcRad, 0.0f, rotaryStartAngle, angle, true);
        g.setColour (accent.withAlpha (0.28f));
        g.strokePath (valueArc, juce::PathStrokeType (5.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (accent);
        g.strokePath (valueArc, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // 3) Knob drop shadow
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (centre.x - knobRad, centre.y - knobRad + 2.0f, knobRad * 2.0f, knobRad * 2.0f);

    // 4) Machined dark metallic body
    juce::ColourGradient body (juce::Colour (0xff3c424d), centre.x, centre.y - knobRad,
                               juce::Colour (0xff191c22), centre.x, centre.y + knobRad,
                               false);
    g.setGradientFill (body);
    g.fillEllipse (centre.x - knobRad, centre.y - knobRad, knobRad * 2.0f, knobRad * 2.0f);

    // Inner specular ring
    const float capRad = knobRad * 0.78f;
    g.setColour (Palette::panelHighlight.withAlpha (0.55f));
    g.drawEllipse (centre.x - knobRad, centre.y - knobRad, knobRad * 2.0f, knobRad * 2.0f, 1.0f);

    juce::ColourGradient cap (juce::Colour (0xff272b33), centre.x, centre.y - capRad,
                              juce::Colour (0xff181b20), centre.x, centre.y + capRad,
                              false);
    g.setGradientFill (cap);
    g.fillEllipse (centre.x - capRad, centre.y - capRad, capRad * 2.0f, capRad * 2.0f);

    // 5) Crisp indicator needle
    juce::Path pointer;
    const float pLen = capRad * 0.75f;
    const float pW   = juce::jmax (1.6f, knobRad * 0.11f);
    pointer.addRoundedRectangle (-pW * 0.5f, -knobRad + 2.0f, pW, pLen, pW * 0.4f);
    pointer.applyTransform (juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));

    g.setColour (accent);
    g.fillPath (pointer);
}

void DonKeyLookAndFeel::drawToggleButton (juce::Graphics& g,
                                          juce::ToggleButton& button,
                                          bool shouldDrawButtonAsHighlighted,
                                          bool /*shouldDrawButtonAsDown*/)
{
    const auto bounds    = button.getLocalBounds().toFloat();
    const bool isOn      = button.getToggleState();
    const auto ledColour = button.findColour (juce::ToggleButton::tickColourId);

    const float ledSize = 9.0f;
    const float ledX    = bounds.getX() + 4.0f;
    const float ledY    = bounds.getCentreY() - ledSize * 0.5f;

    // LED bezel
    g.setColour (Palette::panelRecessed);
    g.fillEllipse (ledX - 1.5f, ledY - 1.5f, ledSize + 3.0f, ledSize + 3.0f);

    if (isOn)
    {
        g.setColour (ledColour.withAlpha (0.35f));
        g.fillEllipse (ledX - 3.0f, ledY - 3.0f, ledSize + 6.0f, ledSize + 6.0f);
        g.setColour (ledColour);
    }
    else
    {
        g.setColour (shouldDrawButtonAsHighlighted ? Palette::panelHighlight : juce::Colour (0xff2c313a));
    }
    g.fillEllipse (ledX, ledY, ledSize, ledSize);

    g.setColour (isOn ? Palette::textPrimary : Palette::textSecondary);
    g.setFont (juce::FontOptions (11.5f, isOn ? juce::Font::bold : juce::Font::plain));
    g.drawText (button.getButtonText(),
                static_cast<int> (ledX + ledSize + 7.0f),
                0,
                std::max (0, button.getWidth() - static_cast<int> (ledX + ledSize + 8.0f)),
                button.getHeight(),
                juce::Justification::centredLeft,
                true);
}

void DonKeyLookAndFeel::drawButtonBackground (juce::Graphics& g,
                                              juce::Button& button,
                                              const juce::Colour& backgroundColour,
                                              bool shouldDrawButtonAsHighlighted,
                                              bool shouldDrawButtonAsDown)
{
    const auto r = button.getLocalBounds().toFloat().reduced (0.5f);
    auto base    = backgroundColour;
    if (shouldDrawButtonAsDown)
        base = base.darker (0.25f);
    else if (shouldDrawButtonAsHighlighted)
        base = base.brighter (0.12f);

    g.setColour (base);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (shouldDrawButtonAsHighlighted ? Palette::macro.withAlpha (0.7f) : Palette::panelHighlight);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

void DonKeyLookAndFeel::drawComboBox (juce::Graphics& g,
                                      int width, int height,
                                      bool /*isButtonDown*/,
                                      int /*buttonX*/, int /*buttonY*/, int /*buttonW*/, int /*buttonH*/,
                                      juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (width), static_cast<float> (height)).reduced (0.5f);
    g.setColour (Palette::panelRecessed);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (box.hasKeyboardFocus (false) ? Palette::macro : Palette::panelBorder);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);

    const float ax = r.getRight() - 12.0f;
    const float ay = r.getCentreY();
    juce::Path arrow;
    arrow.addTriangle (ax - 3.5f, ay - 2.0f, ax + 3.5f, ay - 2.0f, ax, ay + 2.5f);
    g.setColour (Palette::textSecondary);
    g.fillPath (arrow);
}

juce::Label* DonKeyLookAndFeel::createSliderTextBox (juce::Slider& slider)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (slider);
    l->setFont (juce::FontOptions (10.5f));
    l->setColour (juce::Label::backgroundColourId, Palette::panelRecessed.withAlpha (0.85f));
    l->setColour (juce::Label::textColourId, Palette::textPrimary);
    l->setColour (juce::Label::outlineColourId, Palette::panelBorder.withAlpha (0.7f));
    return l;
}

} // namespace donkey::ui
