#pragma once

#include <array>
#include <atomic>
#include <cstdint>

namespace cvseq
{

class ClockGenerator
{
public:
    enum class ClockSource : uint8_t
    {
        Internal,   // BPM-based internal clock
        External    // Audio input clock sync
    };

    enum class Direction : uint8_t
    {
        Forward,
        Backward,
        Random,
        PingPong
    };

    struct ClockEvent
    {
        int64_t samplePosition;  // Position in current block
        bool isClockTick;        // Rising edge
        bool isReset;            // Reset pulse

        ClockEvent() noexcept
            : samplePosition(0)
            , isClockTick(false)
            , isReset(false)
        {
        }

        ClockEvent(int64_t pos, bool tick, bool reset) noexcept
            : samplePosition(pos)
            , isClockTick(tick)
            , isReset(reset)
        {
        }
    };

    // Pre-allocated buffer for clock events (no heap allocation in audio thread)
    // Buffer size calculated for worst case: 512 samples @ 96kHz, 600 BPM = ~7 events max
    static constexpr int kMaxEventsPerBlock = 8;

    struct EventBuffer
    {
        std::array<ClockEvent, kMaxEventsPerBlock> events;
        int count{0};

        void clear() noexcept { count = 0; }

        void add(const ClockEvent& event) noexcept
        {
            if (count < kMaxEventsPerBlock)
            {
                events[count++] = event;
            }
            // Silently drop events if buffer full (shouldn't happen with proper sizing)
        }

        const ClockEvent* begin() const noexcept { return events.data(); }
        const ClockEvent* end() const noexcept { return events.data() + count; }
    };

    ClockGenerator();

    // UI thread: Set parameters (with bounds checking)
    void setBpm(double bpm);
    void setClockSource(ClockSource source);
    void setDirection(Direction direction);
    void reset();

    // Audio thread: Process block and generate clock events
    // Uses pre-allocated buffer - NO heap allocation
    void processBlock(
        const float* externalClockInput,  // nullptr if not using external
        int numSamples,
        double sampleRate,
        EventBuffer& outEvents            // Pre-allocated output buffer
    ) noexcept;

    // Audio thread: Get current state
    double getCurrentBpm() const noexcept;
    ClockSource getCurrentSource() const noexcept;
    Direction getCurrentDirection() const noexcept;

private:
    // Internal clock state
    std::atomic<double> targetBpm_{120.0};
    std::atomic<ClockSource> clockSource_{ClockSource::Internal};
    std::atomic<Direction> direction_{Direction::Forward};
    std::atomic<bool> resetRequested_{false};

    // Audio thread state (not atomic - only accessed by audio thread)
    double phase_{0.0};              // Current phase (0.0 - 1.0)
    double samplesPerClock_{0.0};    // Computed from BPM
    int64_t totalSampleCount_{0};    // For sample-accurate timing

    // External clock sync
    float lastExternalValue_{0.0f};
    int64_t lastClockSample_{0};
    double measuredBpm_{120.0};

    // Clock detection thresholds
    static constexpr float kClockThreshold = 0.5f;
    static constexpr int64_t kMinClockSamples = 2400;  // 50ms @ 48kHz
    static constexpr int64_t kMaxClockSamples = 144000; // 3s @ 48kHz

    // Internal methods (audio thread only)
    void updateInternalClock(int numSamples, double sampleRate, EventBuffer& outEvents) noexcept;
    bool detectExternalClock(const float* input, int index) noexcept;
    void handleReset() noexcept;
};

} // namespace cvseq
