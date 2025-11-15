#pragma once

#include "StepState.h"

#include <array>
#include <atomic>

namespace cvseq
{

// Thread-safe state manager using triple buffering
// UI thread writes, audio thread reads - no locks needed
class StepStateManager
{
public:
    static constexpr int kStepCount = 8;

    StepStateManager();

    // UI thread: Update step state (non-blocking)
    void setStepState(int stepIndex, const StepState& state);

    // Audio thread: Read current state (lock-free)
    StepState getStepState(int stepIndex) const noexcept;

    // UI thread: Batch update all steps (atomic swap)
    void setAllSteps(const std::array<StepState, kStepCount>& steps);

    // Audio thread: Get all steps (lock-free)
    std::array<StepState, kStepCount> getAllSteps() const noexcept;

private:
    // Triple buffer: [read, write, pending]
    // One buffer is being read (audio thread), one is being written (UI thread),
    // one is pending (just written, waiting to be read)
    std::array<std::array<StepState, kStepCount>, 3> buffers_;

    std::atomic<int> readIndex_{0};
    std::atomic<int> writeIndex_{1};

    // Swap buffers (called by UI thread after write)
    void swapBuffers() noexcept;
};

} // namespace cvseq
