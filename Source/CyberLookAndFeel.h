#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace cyber
{

struct Palette
{
    static inline const juce::Colour bgDark       { 0xFF0A0D18 };
    static inline const juce::Colour bgPanel      { 0xFF111626 };
    static inline const juce::Colour bgPanelDeep  { 0xFF0B0F1C };
    static inline const juce::Colour borderMetal  { 0xFF28324F };
    static inline const juce::Colour neonCyan     { 0xFF22E4FF };
    static inline const juce::Colour neonBlue     { 0xFF3A7BFF };
    static inline const juce::Colour neonPurple   { 0xFFA84DFF };
    static inline const juce::Colour neonMagenta  { 0xFFFF2EA6 };
    static inline const juce::Colour neonGold     { 0xFFFFB020 };
    static inline const juce::Colour textPrimary  { 0xFFEAF2FF };
    static inline const juce::Colour textMuted    { 0xFF7D8CAE };
};

class CyberLookAndFeel : public juce::LookAndFeel_V4
{
public:
    CyberLookAndFeel();

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider& slider) override;

    void drawButtonBackground (juce::Graphics& g, juce::Button& button,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override;

    void drawComboBox (juce::Graphics& g, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox& box) override;

    juce::Font getComboBoxFont (juce::ComboBox& box) override;
    juce::Font getTextButtonFont (juce::TextButton& btn, int buttonHeight) override;
};

} // namespace cyber
