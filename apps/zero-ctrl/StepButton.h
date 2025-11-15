#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class StepButton : public juce::Component
{
public:
    StepButton(int stepNumber);

    void paint(juce::Graphics& g) override;
    void mouseEnter(const juce::MouseEvent& event) override;
    void mouseExit(const juce::MouseEvent& event) override;
    void mouseDown(const juce::MouseEvent& event) override;

    void setActive(bool active);
    void setCurrent(bool current);
    bool isActive() const { return isActive_; }

    std::function<void(int)> onClick;

private:
    int stepNumber_;
    bool isActive_ = true;
    bool isCurrent_ = false;
    bool isHovered_ = false;

    // Make Noise 0-CTRL color palette
    static const juce::Colour kPanelBackground;
    static const juce::Colour kTouchplateOff;
    static const juce::Colour kTouchplateActive;
    static const juce::Colour kTouchplateHover;
    static const juce::Colour kLedGold;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StepButton)
};
