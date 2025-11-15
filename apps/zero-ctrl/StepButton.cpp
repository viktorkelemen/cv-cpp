#include "StepButton.h"

// Define static colors
const juce::Colour StepButton::kPanelBackground{0xFF1A1A1A};
const juce::Colour StepButton::kTouchplateOff{0xFFE8E0D5};  // Cream
const juce::Colour StepButton::kTouchplateActive{0xFFFFFFFF};  // Bright white
const juce::Colour StepButton::kTouchplateHover{0xFFF5F0E8};
const juce::Colour StepButton::kLedGold{0xFFFFB000};

StepButton::StepButton(int stepNumber)
    : stepNumber_(stepNumber)
{
}

void StepButton::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    auto center = bounds.getCentre();
    auto radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.4f;

    // Determine color based on state
    juce::Colour buttonColor = kTouchplateOff;

    if (isCurrent_)
    {
        buttonColor = kTouchplateActive;
    }
    else if (isHovered_)
    {
        buttonColor = kTouchplateHover;
    }
    else if (!isActive_)
    {
        buttonColor = kTouchplateOff.withAlpha(0.3f);
    }

    // Draw outer glow for current step
    if (isCurrent_)
    {
        for (int i = 3; i > 0; --i)
        {
            float glowRadius = radius + (i * 4.0f);
            float alpha = 0.15f * (4 - i);
            g.setColour(kTouchplateActive.withAlpha(alpha));
            g.fillEllipse(center.x - glowRadius, center.y - glowRadius,
                         glowRadius * 2, glowRadius * 2);
        }
    }

    // Draw main touchplate circle
    g.setColour(buttonColor);
    g.fillEllipse(center.x - radius, center.y - radius, radius * 2, radius * 2);

    // Draw subtle shadow/depth
    g.setColour(juce::Colours::black.withAlpha(0.2f));
    g.drawEllipse(center.x - radius, center.y - radius, radius * 2, radius * 2, 1.5f);

    // Draw step number
    g.setColour(isCurrent_ ? juce::Colours::black : juce::Colours::black.withAlpha(0.6f));
    g.setFont(juce::FontOptions(16.0f).withStyle("Bold"));
    g.drawText(juce::String(stepNumber_),
               getLocalBounds(),
               juce::Justification::centred);

    // Draw small LED indicator below
    float ledSize = 6.0f;
    float ledY = center.y + radius + 15.0f;

    if (isActive_)
    {
        // Active step - show gold LED
        g.setColour(isCurrent_ ? kLedGold : kLedGold.withAlpha(0.3f));
        g.fillEllipse(center.x - ledSize / 2, ledY - ledSize / 2, ledSize, ledSize);

        // LED glow
        if (isCurrent_)
        {
            g.setColour(kLedGold.withAlpha(0.3f));
            g.fillEllipse(center.x - ledSize, ledY - ledSize, ledSize * 2, ledSize * 2);
        }
    }
    else
    {
        // Inactive step - dim LED
        g.setColour(juce::Colours::grey.withAlpha(0.2f));
        g.fillEllipse(center.x - ledSize / 2, ledY - ledSize / 2, ledSize, ledSize);
    }
}

void StepButton::mouseEnter(const juce::MouseEvent&)
{
    isHovered_ = true;
    repaint();
}

void StepButton::mouseExit(const juce::MouseEvent&)
{
    isHovered_ = false;
    repaint();
}

void StepButton::mouseDown(const juce::MouseEvent&)
{
    if (onClick)
        onClick(stepNumber_);
}

void StepButton::setActive(bool active)
{
    isActive_ = active;
    repaint();
}

void StepButton::setCurrent(bool current)
{
    isCurrent_ = current;
    repaint();
}
