#include "StepStateManager.h"

namespace cvseq
{

StepStateManager::StepStateManager()
{
    // Initialize all buffers with default step states
    for (auto& buffer : buffers_)
    {
        for (auto& step : buffer)
        {
            step = StepState();
        }
    }
}

void StepStateManager::setStepState(int stepIndex, const StepState& state)
{
    // Bounds check (in debug builds this will assert in JUCE)
    if (stepIndex < 0 || stepIndex >= kStepCount)
        return;

    // Write to current write buffer
    int writeIdx = writeIndex_.load(std::memory_order_relaxed);
    buffers_[writeIdx][stepIndex] = state;

    // Swap buffers to make write visible to audio thread
    swapBuffers();
}

StepState StepStateManager::getStepState(int stepIndex) const noexcept
{
    // Bounds check
    if (stepIndex < 0 || stepIndex >= kStepCount)
        return StepState();

    // Read from current read buffer
    int readIdx = readIndex_.load(std::memory_order_acquire);
    return buffers_[readIdx][stepIndex];
}

void StepStateManager::setAllSteps(const std::array<StepState, kStepCount>& steps)
{
    // Write to current write buffer
    int writeIdx = writeIndex_.load(std::memory_order_relaxed);
    buffers_[writeIdx] = steps;

    // Swap buffers to make write visible to audio thread
    swapBuffers();
}

std::array<StepState, StepStateManager::kStepCount> StepStateManager::getAllSteps() const noexcept
{
    // Read from current read buffer
    int readIdx = readIndex_.load(std::memory_order_acquire);
    return buffers_[readIdx];
}

void StepStateManager::swapBuffers() noexcept
{
    // Triple-buffer swap algorithm:
    // - Buffer 0, 1, 2: One is being read (audio thread), one is being written (UI thread),
    //   one is pending (just written, waiting to be read)

    int currentWrite = writeIndex_.load(std::memory_order_relaxed);
    int currentRead = readIndex_.load(std::memory_order_acquire);

    // Find the pending buffer (not read, not write)
    // Since we have 3 buffers (0, 1, 2), pending = 3 - read - write
    int pending = 3 - currentRead - currentWrite;

    // Make the buffer we just wrote to visible to the audio thread
    // Use release semantics to ensure all writes complete before index update
    readIndex_.store(currentWrite, std::memory_order_release);

    // Update write index to pending buffer for next write
    // This can be relaxed since only UI thread writes
    writeIndex_.store(pending, std::memory_order_relaxed);
}

} // namespace cvseq
