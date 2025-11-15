#pragma once

#include "ClockGenerator.h"
#include "ParameterQueue.h"
#include "StepStateManager.h"

#include <atomic>
#include <random>

namespace cvseq
{

class ZeroCtrlModel
{
public:
    ZeroCtrlModel();

    // UI thread: Start/stop sequencer
    void start() noexcept;
    void stop() noexcept;
    bool isRunning() const noexcept;

    // UI thread: Set global parameters
    void setBpm(double bpm);
    void setDirection(ClockGenerator::Direction direction);
    void setSequenceLength(int length);  // 1-8 steps

    // UI thread: Set per-step parameters
    void setStepPitch(int stepIndex, float pitchCv);
    void setStepTime(int stepIndex, float timeCv);
    void setStepStrength(int stepIndex, float strengthCv);
    void setStepActive(int stepIndex, bool active);

    // UI thread: Batch update
    void setStepState(int stepIndex, const StepState& state);
    void setAllSteps(const std::array<StepState, 8>& steps);

    // UI thread: Reset to step 0
    void reset();

    // Audio thread: Process audio block
    void processBlock(
        const float* externalClockInput,
        int numSamples,
        double sampleRate
    ) noexcept;

    // Audio thread: Get current state (lock-free)
    int getCurrentStep() const noexcept;
    StepState getCurrentStepState() const noexcept;
    bool isStepActive() const noexcept;

    // Audio thread: Get step state for any step
    StepState getStepState(int stepIndex) const noexcept;

    // Internal use by ParameterQueue
    void applyParameterChange(const ParameterChange& change) noexcept;

private:
    // Components
    StepStateManager stepStateManager_;
    ClockGenerator clockGenerator_;
    ParameterQueue parameterQueue_;

    // State
    std::atomic<bool> isRunning_{false};
    std::atomic<int> sequenceLength_{8};

    // Audio thread state (not atomic - only accessed by audio thread)
    int currentStep_{0};
    int pingPongDirection_{1};  // 1 for forward, -1 for backward
    std::mt19937 rng_;

    // Step advancement
    void advanceStep(ClockGenerator::Direction direction) noexcept;
    int getNextStep(ClockGenerator::Direction direction) noexcept;
};

} // namespace cvseq
