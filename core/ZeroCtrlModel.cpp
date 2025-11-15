#include "ZeroCtrlModel.h"

#include <algorithm>

namespace cvseq
{

ZeroCtrlModel::ZeroCtrlModel()
    : rng_(std::random_device{}())
{
    // Initialize with default step states
    std::array<StepState, 8> defaultSteps;
    for (int i = 0; i < 8; ++i)
    {
        defaultSteps[i] = StepState();
    }
    stepStateManager_.setAllSteps(defaultSteps);
}

void ZeroCtrlModel::start() noexcept
{
    isRunning_.store(true, std::memory_order_relaxed);
}

void ZeroCtrlModel::stop() noexcept
{
    isRunning_.store(false, std::memory_order_relaxed);
}

bool ZeroCtrlModel::isRunning() const noexcept
{
    return isRunning_.load(std::memory_order_relaxed);
}

void ZeroCtrlModel::setBpm(double bpm)
{
    clockGenerator_.setBpm(bpm);
}

void ZeroCtrlModel::setDirection(ClockGenerator::Direction direction)
{
    clockGenerator_.setDirection(direction);
}

void ZeroCtrlModel::setSequenceLength(int length)
{
    // Clamp to valid range
    length = std::clamp(length, 1, 8);
    sequenceLength_.store(length, std::memory_order_relaxed);
}

void ZeroCtrlModel::setStepPitch(int stepIndex, float pitchCv)
{
    ParameterChange change(stepIndex, ParameterChange::ParamType::Pitch, pitchCv);
    parameterQueue_.push(change);
}

void ZeroCtrlModel::setStepTime(int stepIndex, float timeCv)
{
    ParameterChange change(stepIndex, ParameterChange::ParamType::Time, timeCv);
    parameterQueue_.push(change);
}

void ZeroCtrlModel::setStepStrength(int stepIndex, float strengthCv)
{
    ParameterChange change(stepIndex, ParameterChange::ParamType::Strength, strengthCv);
    parameterQueue_.push(change);
}

void ZeroCtrlModel::setStepActive(int stepIndex, bool active)
{
    ParameterChange change(stepIndex, ParameterChange::ParamType::Active, active ? 1.0f : 0.0f);
    parameterQueue_.push(change);
}

void ZeroCtrlModel::setStepState(int stepIndex, const StepState& state)
{
    stepStateManager_.setStepState(stepIndex, state);
}

void ZeroCtrlModel::setAllSteps(const std::array<StepState, 8>& steps)
{
    stepStateManager_.setAllSteps(steps);
}

void ZeroCtrlModel::reset()
{
    clockGenerator_.reset();
    currentStep_ = 0;
    pingPongDirection_ = 1;
}

void ZeroCtrlModel::processBlock(
    const float* externalClockInput,
    int numSamples,
    double sampleRate) noexcept
{
    // Apply pending parameter changes
    parameterQueue_.applyPendingUpdates(*this);

    // Only process if running
    if (!isRunning_.load(std::memory_order_relaxed))
    {
        return;
    }

    // Generate clock events
    ClockGenerator::EventBuffer events;
    clockGenerator_.processBlock(externalClockInput, numSamples, sampleRate, events);

    // Process clock events
    for (const auto& event : events)
    {
        if (event.isReset)
        {
            currentStep_ = 0;
            pingPongDirection_ = 1;
        }
        else if (event.isClockTick)
        {
            // Advance to next step
            ClockGenerator::Direction dir = clockGenerator_.getCurrentDirection();
            advanceStep(dir);
        }
    }
}

int ZeroCtrlModel::getCurrentStep() const noexcept
{
    return currentStep_;
}

StepState ZeroCtrlModel::getCurrentStepState() const noexcept
{
    return stepStateManager_.getStepState(currentStep_);
}

bool ZeroCtrlModel::isStepActive() const noexcept
{
    return getCurrentStepState().active;
}

StepState ZeroCtrlModel::getStepState(int stepIndex) const noexcept
{
    return stepStateManager_.getStepState(stepIndex);
}

void ZeroCtrlModel::applyParameterChange(const ParameterChange& change) noexcept
{
    if (change.stepIndex >= 0 && change.stepIndex < 8)
    {
        // Per-step parameter
        StepState state = stepStateManager_.getStepState(change.stepIndex);

        switch (change.param)
        {
            case ParameterChange::ParamType::Pitch:
                state.pitchCv = change.value;
                break;
            case ParameterChange::ParamType::Time:
                state.timeCv = change.value;
                break;
            case ParameterChange::ParamType::Strength:
                state.strengthCv = change.value;
                break;
            case ParameterChange::ParamType::Active:
                state.active = (change.value > 0.5f);
                break;
            default:
                break;
        }

        stepStateManager_.setStepState(change.stepIndex, state);
    }
    else
    {
        // Global parameter
        switch (change.param)
        {
            case ParameterChange::ParamType::Bpm:
                clockGenerator_.setBpm(static_cast<double>(change.value));
                break;
            case ParameterChange::ParamType::SequenceLength:
                setSequenceLength(static_cast<int>(change.value));
                break;
            default:
                break;
        }
    }
}

void ZeroCtrlModel::advanceStep(ClockGenerator::Direction direction) noexcept
{
    currentStep_ = getNextStep(direction);
}

int ZeroCtrlModel::getNextStep(ClockGenerator::Direction direction) noexcept
{
    int length = sequenceLength_.load(std::memory_order_relaxed);

    switch (direction)
    {
        case ClockGenerator::Direction::Forward:
            return (currentStep_ + 1) % length;

        case ClockGenerator::Direction::Backward:
            return (currentStep_ - 1 + length) % length;

        case ClockGenerator::Direction::Random:
        {
            std::uniform_int_distribution<int> dist(0, length - 1);
            return dist(rng_);
        }

        case ClockGenerator::Direction::PingPong:
        {
            int next = currentStep_ + pingPongDirection_;

            if (next >= length)
            {
                next = length - 2;
                pingPongDirection_ = -1;
                if (next < 0) next = 0;
            }
            else if (next < 0)
            {
                next = 1;
                pingPongDirection_ = 1;
                if (next >= length) next = 0;
            }

            return next;
        }

        default:
            return (currentStep_ + 1) % length;
    }
}

} // namespace cvseq
