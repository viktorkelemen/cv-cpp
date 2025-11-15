#include "LedMeter.h"

// Define static colors
const juce::Colour LedMeter::kLedGold{0xFFFFB000};
const juce::Colour LedMeter::kLedOff{0xFF3A3A3A};
const juce::Colour LedMeter::kLabelColor{0xFFCCCCCC};

LedMeter::LedMeter(const juce::String& label)
    : label_(label)
{
}

void LedMeter::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds();

    // Draw label at top
    auto labelArea = bounds.removeFromTop(20);
    g.setColour(kLabelColor);
    g.setFont(juce::FontOptions(10.0f).withStyle("Bold"));
    g.drawText(label_, labelArea, juce::Justification::centred);

    // Draw LED segments (bottom to top)
    auto meterArea = bounds.reduced(4);
    float segmentHeight = (meterArea.getHeight() - (kSegmentCount - 1) * kSegmentSpacing) / kSegmentCount;

    // Normalize value
    float normalizedValue = (value_ - minValue_) / (maxValue_ - minValue_);
    normalizedValue = std::clamp(normalizedValue, 0.0f, 1.0f);

    int litSegments = static_cast<int>(normalizedValue * kSegmentCount);

    for (int i = 0; i < kSegmentCount; ++i)
    {
        // Draw from bottom to top
        int segmentIndex = kSegmentCount - 1 - i;
        float y = meterArea.getY() + segmentIndex * (segmentHeight + kSegmentSpacing);

        juce::Rectangle<float> segmentRect(
            meterArea.getX(),
            y,
            meterArea.getWidth(),
            segmentHeight
        );

        // Determine if this segment should be lit
        bool isLit = i < litSegments;

        if (isLit)
        {
            // Lit segment with glow
            g.setColour(kLedGold);
            g.fillRect(segmentRect);

            // Add subtle glow
            g.setColour(kLedGold.withAlpha(0.3f));
            g.fillRect(segmentRect.expanded(2.0f, 1.0f));
        }
        else
        {
            // Unlit segment
            g.setColour(kLedOff);
            g.fillRect(segmentRect);
        }

        // Draw separator line
        g.setColour(juce::Colours::black.withAlpha(0.3f));
        g.drawRect(segmentRect, 0.5f);
    }

    // Draw outer border
    g.setColour(juce::Colours::black.withAlpha(0.5f));
    g.drawRect(meterArea, 1.0f);
}

void LedMeter::setValue(float value)
{
    if (value_ != value)
    {
        value_ = value;
        repaint();
    }
}

void LedMeter::setRange(float minV, float maxV)
{
    minValue_ = minV;
    maxValue_ = maxV;
}
