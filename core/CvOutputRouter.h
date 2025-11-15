#pragma once

#include "ZeroCtrlModel.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <string>

namespace cvseq
{

class CvOutputRouter
{
public:
    enum class SignalSource : uint8_t
    {
        None,
        SequencerPitch,      // Main sequence pitch CV
        SequencerGate,       // Main sequence gate
        SequencerTime,       // Time/length CV
        SequencerStrength,   // Strength/velocity CV
        PressureCV,          // Touch pressure (Phase 3)
        MasterClock,         // Clock output
        StepGate1,           // Individual step gates
        StepGate2,
        StepGate3,
        StepGate4,
        StepGate5,
        StepGate6,
        StepGate7,
        StepGate8,
        LFO1,                // Future: modulation sources
        LFO2,
        RandomCV
    };

    struct ChannelConfig
    {
        SignalSource source;
        float gain;          // Output gain (0.0 - 2.0)
        float offset;        // DC offset (-5V to +5V)
        bool inverted;       // Invert signal

        ChannelConfig() noexcept
            : source(SignalSource::None)
            , gain(1.0f)
            , offset(0.0f)
            , inverted(false)
        {
        }

        ChannelConfig(SignalSource src, float g, float off, bool inv) noexcept
            : source(src)
            , gain(g)
            , offset(off)
            , inverted(inv)
        {
        }
    };

    CvOutputRouter();

    // UI thread: Configure routing
    void setChannelConfig(int channel, const ChannelConfig& config);
    ChannelConfig getChannelConfig(int channel) const;

    // Audio thread: Get output value for channel (lock-free)
    float getChannelOutput(int channel,
                          const ZeroCtrlModel& model,
                          int currentStep) const noexcept;

    // Load/save routing presets
    std::string routingToJson() const;
    bool routingFromJson(const std::string& json);

    // Helper to get signal source name
    static const char* getSourceName(SignalSource source);

private:
    static constexpr int kMaxChannels = 8;

    // Store each config field separately as atomics for guaranteed lock-free access
    // Cannot use std::atomic<ChannelConfig> - struct atomics are not portable
    std::array<std::atomic<SignalSource>, kMaxChannels> sources_;
    std::array<std::atomic<float>, kMaxChannels> gains_;
    std::array<std::atomic<float>, kMaxChannels> offsets_;
    std::array<std::atomic<bool>, kMaxChannels> inverted_;

    // Internal signal getters (audio thread)
    float getSignalValue(SignalSource source,
                        const ZeroCtrlModel& model,
                        int currentStep) const noexcept;
};

} // namespace cvseq
