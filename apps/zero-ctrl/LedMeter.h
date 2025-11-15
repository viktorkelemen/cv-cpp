#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class LedMeter : public juce::Component
{
public:
    LedMeter(const juce::String& label);

    void paint(juce::Graphics& g) override;

    void setValue(float value);  // 0.0 to 1.0
    void setRange(float minV, float maxV);
    float getValue() const { return value_; }

private:
    juce::String label_;
    float value_ = 0.0f;
    float minValue_ = 0.0f;
    float maxValue_ = 1.0f;

    static constexpr int kSegmentCount = 12;
    static constexpr float kSegmentSpacing = 2.0f;

    // LED colors
    static const juce::Colour kLedGold;
    static const juce::Colour kLedOff;
    static const juce::Colour kLabelColor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LedMeter)
};
