#include "ParameterQueue.h"
#include "ZeroCtrlModel.h"

namespace cvseq
{

ParameterQueue::ParameterQueue()
{
}

bool ParameterQueue::push(const ParameterChange& change)
{
    int currentWrite = writeIndex_.load(std::memory_order_relaxed);
    int nextWrite = (currentWrite + 1) % kQueueSize;

    // Check if queue is full
    if (nextWrite == readIndex_.load(std::memory_order_acquire))
    {
        return false;  // Queue full
    }

    // Write data
    buffer_[currentWrite] = change;

    // Update write index
    writeIndex_.store(nextWrite, std::memory_order_release);

    return true;
}

void ParameterQueue::applyPendingUpdates(ZeroCtrlModel& model) noexcept
{
    int currentRead = readIndex_.load(std::memory_order_relaxed);
    int currentWrite = writeIndex_.load(std::memory_order_acquire);

    // Process all available items
    while (currentRead != currentWrite)
    {
        const auto& change = buffer_[currentRead];
        model.applyParameterChange(change);

        currentRead = (currentRead + 1) % kQueueSize;
    }

    // Update read index
    readIndex_.store(currentRead, std::memory_order_release);
}

int ParameterQueue::getPendingCount() const noexcept
{
    int currentRead = readIndex_.load(std::memory_order_relaxed);
    int currentWrite = writeIndex_.load(std::memory_order_relaxed);

    if (currentWrite >= currentRead)
    {
        return currentWrite - currentRead;
    }
    else
    {
        return kQueueSize - currentRead + currentWrite;
    }
}

} // namespace cvseq
