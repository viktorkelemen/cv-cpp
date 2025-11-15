#pragma once

#include <array>
#include <atomic>
#include <cstdint>

namespace cvseq
{

// Forward declaration
class ZeroCtrlModel;

// Lock-free parameter updates for UI -> Audio thread
struct ParameterChange
{
    enum class ParamType : uint8_t
    {
        Pitch,
        Time,
        Strength,
        Active,
        Bpm,
        Direction,
        SequenceLength
    };

    int stepIndex;      // -1 for global parameters
    ParamType param;
    float value;

    ParameterChange() noexcept
        : stepIndex(0)
        , param(ParamType::Pitch)
        , value(0.0f)
    {
    }

    ParameterChange(int step, ParamType p, float v) noexcept
        : stepIndex(step)
        , param(p)
        , value(v)
    {
    }
};

class ParameterQueue
{
public:
    ParameterQueue();

    // UI thread: Push parameter change (lock-free)
    bool push(const ParameterChange& change);

    // Audio thread: Apply pending updates (lock-free)
    void applyPendingUpdates(ZeroCtrlModel& model) noexcept;

    // Get queue status
    int getPendingCount() const noexcept;

private:
    static constexpr int kQueueSize = 256;
    std::atomic<int> writeIndex_{0};
    std::atomic<int> readIndex_{0};
    std::array<ParameterChange, kQueueSize> buffer_;
};

} // namespace cvseq
