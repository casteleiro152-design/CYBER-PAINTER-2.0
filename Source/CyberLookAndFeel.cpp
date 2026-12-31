#include "CyberLookAndFeel.h"

namespace cyber
{

CyberLookAndFeel::CyberLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, Palette::bgDark);
    setColour (juce::ComboBox::backgroundColourId, Palette::bgPanelDeep);
    setColour (juce::ComboBox::outlineColourId, Palette::borderMetal);
    setColour (juce::ComboBox::textColourId, Palette::textPrimary);
    setColour (juce::ComboBox::arrowColourId, Palette::neonCyan);
    setColour (juce::PopupMenu::backgroundColourId, Palette::bgPanel);
    setColour (juce::PopupMenu::textColourId, Palette::textPrimary);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Palette::neonBlue.withAlpha (0.35f));
    setColour (juce::TextButton::buttonColourId, Palette::bgPanel);
    setColour (juce::TextButton::buttonOnColourId, Palette::neonBlue.withAlpha (0.45f));
    setColour (juce::TextButton::textColourOffId, Palette::textPrimary);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::Label::textColourId, Palette::textPrimary);
}

void CyberLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                         float sliderPosProportional, float rotaryStartAngle,
                                         float rotaryEndAngle, juce::Slider& slider)
{
    auto bounds = juce::Rectangle<float> (static_cast<float>(x), static_cast<float>(y),
                                          static_cast<float>(width), static_cast<float>(height)).reduced (4.0f);
    auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    auto centre = bounds.getCentre();
    auto angle  = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

    auto accent = slider.findColour (juce::Slider::rotarySliderFillColourId);
    if (accent.isTransparent())
        accent = Palette::neonCyan;

    // Outer track
    juce::Path bgArc;
    bgArc.addCentredArc (centre.x, centre.y, radius - 3.0f, radius - 3.0f, 0.0f,
                         rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (Palette::borderMetal.withAlpha (0.75f));
    g.strokePath (bgArc, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Glowing active arc
    if (sliderPosProportional > 0.001f)
    {
        juce::Path valArc;
        valArc.addCentredArc (centre.x, centre.y, radius - 3.0f, radius - 3.0f, 0.0f,
                              rotaryStartAngle, angle, true);
        g.setColour (accent.withAlpha (0.28f));
        g.strokePath (valArc, juce::PathStrokeType (7.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (accent);
        g.strokePath (valArc, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Metallic body
    float innerR = radius - 9.0f;
    juce::ColourGradient grad (juce::Colour (0xFF232C44), centre.x, centre.y - innerR,
                               juce::Colour (0xFF0E1320), centre.x, centre.y + innerR, false);
    g.setGradientFill (grad);
    g.fillEllipse (centre.x - innerR, centre.y - innerR, innerR * 2.0f, innerR * 2.0f);

    g.setColour (Palette::borderMetal.brighter (0.2f));
    g.drawEllipse (centre.x - innerR, centre.y - innerR, innerR * 2.0f, innerR * 2.0f, 1.2f);

    // Pointer indicator
    juce::Path pointer;
    float pLen = innerR * 0.65f;
    pointer.addRoundedRectangle (-1.6f, -innerR + 3.0f, 3.2f, pLen, 1.5f);
    pointer.applyTransform (juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
    g.setColour (accent.brighter (0.3f));
    g.fillPath (pointer);
}

void CyberLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                             const juce::Colour& backgroundColour,
                                             bool shouldDrawButtonAsHighlighted,
                                             bool shouldDrawButtonAsDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (1.0f);
    bool isOn = button.getToggleState();

    auto baseCol = isOn ? button.findColour (juce::TextButton::buttonOnColourId) : backgroundColour;
    if (shouldDrawButtonAsDown)
        baseCol = baseCol.brighter (0.25f);
    else if (shouldDrawButtonAsHighlighted)
        baseCol = baseCol.brighter (0.12f);

    g.setColour (baseCol);
    g.fillRoundedRectangle (bounds, 6.0f);

    auto borderCol = isOn ? Palette::neonCyan : Palette::borderMetal;
    if (shouldDrawButtonAsHighlighted && ! isOn)
        borderCol = Palette::neonBlue.withAlpha (0.85f);

    g.setColour (borderCol);
    g.drawRoundedRectangle (bounds, 6.0f, isOn ? 1.8f : 1.1f);
}

void CyberLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                     int, int, int, int, juce::ComboBox&)
{
    auto bounds = juce::Rectangle<float> (0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)).reduced (1.0f);
    g.setColour (Palette::bgPanelDeep);
    g.fillRoundedRectangle (bounds, 5.0f);
    g.setColour (Palette::borderMetal);
    g.drawRoundedRectangle (bounds, 5.0f, 1.1f);

    juce::Path arrow;
    float cx = static_cast<float>(width) - 13.0f;
    float cy = static_cast<float>(height) * 0.5f;
    arrow.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.5f);
    g.setColour (Palette::neonCyan);
    g.fillPath (arrow);
}

juce::Font CyberLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return juce::Font (juce::FontOptions (13.0f).withStyle ("Bold"));
}

juce::Font CyberLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return juce::Font (juce::FontOptions (juce::jlimit (10.5f, 13.5f, static_cast<float>(buttonHeight) * 0.45f)).withStyle ("Bold"));
}

} // namespace cyber
