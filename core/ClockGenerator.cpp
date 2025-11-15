#include "ClockGenerator.h"

#include <algorithm>
#include <cmath>

namespace cvseq
{

ClockGenerator::ClockGenerator()
{
    // Initialize with default 120 BPM
    setBpm(120.0);
}

void ClockGenerator::setBpm(double bpm)
{
    // Clamp to valid range (20-300 BPM)
    bpm = std::clamp(bpm, 20.0, 300.0);
    targetBpm_.store(bpm, std::memory_order_relaxed);
}

void ClockGenerator::setClockSource(ClockSource source)
{
    clockSource_.store(source, std::memory_order_relaxed);
}

void ClockGenerator::setDirection(Direction direction)
{
    direction_.store(direction, std::memory_order_relaxed);
}

void ClockGenerator::reset()
{
    resetRequested_.store(true, std::memory_order_seq_cst);
}

double ClockGenerator::getCurrentBpm() const noexcept
{
    return targetBpm_.load(std::memory_order_relaxed);
}

ClockGenerator::ClockSource ClockGenerator::getCurrentSource() const noexcept
{
    return clockSource_.load(std::memory_order_relaxed);
}

ClockGenerator::Direction ClockGenerator::getCurrentDirection() const noexcept
{
    return direction_.load(std::memory_order_relaxed);
}

void ClockGenerator::processBlock(
    const float* externalClockInput,
    int numSamples,
    double sampleRate,
    EventBuffer& outEvents) noexcept
{
    outEvents.clear();

    // Check for reset request
    if (resetRequested_.load(std::memory_order_seq_cst))
    {
        handleReset();
        resetRequested_.store(false, std::memory_order_seq_cst);
        outEvents.add(ClockEvent(0, false, true));
    }

    // Process based on clock source
    ClockSource source = clockSource_.load(std::memory_order_relaxed);

    if (source == ClockSource::Internal)
    {
        updateInternalClock(numSamples, sampleRate, outEvents);
    }
    else if (source == ClockSource::External && externalClockInput != nullptr)
    {
        // External clock detection
        for (int i = 0; i < numSamples; ++i)
        {
            if (detectExternalClock(externalClockInput, i))
            {
                outEvents.add(ClockEvent(i, true, false));
            }
            totalSampleCount_++;
        }
    }
    else
    {
        // Fallback to internal if external not available
        updateInternalClock(numSamples, sampleRate, outEvents);
    }
}

void ClockGenerator::updateInternalClock(int numSamples, double sampleRate, EventBuffer& outEvents) noexcept
{
    // Get current BPM
    double bpm = targetBpm_.load(std::memory_order_relaxed);

    // Calculate samples per clock tick
    // BPM = beats per minute, so beats per second = BPM / 60
    // Samples per beat = sampleRate / (BPM / 60)
    samplesPerClock_ = sampleRate / (bpm / 60.0);

    // Process each sample in the block
    for (int i = 0; i < numSamples; ++i)
    {
        // Increment phase
        phase_ += 1.0 / samplesPerClock_;

        // Check if we crossed a clock boundary
        if (phase_ >= 1.0)
        {
            // Generate clock event
            outEvents.add(ClockEvent(i, true, false));

            // Wrap phase, keeping fractional part for accuracy
            phase_ -= 1.0;
        }

        totalSampleCount_++;
    }
}

bool ClockGenerator::detectExternalClock(const float* input, int index) noexcept
{
    float currentValue = input[index];

    // Detect rising edge
    bool risingEdge = (lastExternalValue_ < kClockThreshold) && (currentValue >= kClockThreshold);

    if (risingEdge)
    {
        // Measure time since last clock
        int64_t samplesSinceLastClock = totalSampleCount_ - lastClockSample_;

        // Validate timing is within reasonable range
        if (samplesSinceLastClock >= kMinClockSamples && samplesSinceLastClock <= kMaxClockSamples)
        {
            // Update measured BPM for potential fallback
            double secondsSinceLastClock = static_cast<double>(samplesSinceLastClock) / 48000.0; // Assume 48kHz
            measuredBpm_ = 60.0 / secondsSinceLastClock;

            lastClockSample_ = totalSampleCount_;
        }
    }

    lastExternalValue_ = currentValue;

    return risingEdge;
}

void ClockGenerator::handleReset() noexcept
{
    phase_ = 0.0;
    totalSampleCount_ = 0;
    lastClockSample_ = 0;
}

} // namespace cvseq
