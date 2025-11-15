#include "CvOutputRouter.h"

#include <algorithm>

namespace cvseq
{

CvOutputRouter::CvOutputRouter()
{
    // Factory default configuration (matches Phase 1 spec)
    setChannelConfig(0, {SignalSource::SequencerPitch, 1.0f, 0.0f, false});
    setChannelConfig(1, {SignalSource::SequencerGate, 1.0f, 0.0f, false});
    setChannelConfig(2, {SignalSource::SequencerTime, 1.0f, 0.0f, false});
    setChannelConfig(3, {SignalSource::SequencerStrength, 1.0f, 0.0f, false});
    setChannelConfig(4, {SignalSource::PressureCV, 1.0f, 0.0f, false});
    setChannelConfig(5, {SignalSource::MasterClock, 1.0f, 0.0f, false});
    setChannelConfig(6, {SignalSource::StepGate1, 1.0f, 0.0f, false});
    setChannelConfig(7, {SignalSource::StepGate5, 1.0f, 0.0f, false});
}

void CvOutputRouter::setChannelConfig(int channel, const ChannelConfig& config)
{
    if (channel < 0 || channel >= kMaxChannels)
        return;

    sources_[channel].store(config.source, std::memory_order_relaxed);
    gains_[channel].store(config.gain, std::memory_order_relaxed);
    offsets_[channel].store(config.offset, std::memory_order_relaxed);
    inverted_[channel].store(config.inverted, std::memory_order_relaxed);
}

CvOutputRouter::ChannelConfig CvOutputRouter::getChannelConfig(int channel) const
{
    if (channel < 0 || channel >= kMaxChannels)
        return ChannelConfig();

    return ChannelConfig{
        sources_[channel].load(std::memory_order_relaxed),
        gains_[channel].load(std::memory_order_relaxed),
        offsets_[channel].load(std::memory_order_relaxed),
        inverted_[channel].load(std::memory_order_relaxed)
    };
}

float CvOutputRouter::getChannelOutput(int channel,
                                       const ZeroCtrlModel& model,
                                       int currentStep) const noexcept
{
    if (channel < 0 || channel >= kMaxChannels)
        return 0.0f;

    // Load config atomically (each field separately)
    auto source = sources_[channel].load(std::memory_order_relaxed);
    auto gain = gains_[channel].load(std::memory_order_relaxed);
    auto offset = offsets_[channel].load(std::memory_order_relaxed);
    auto invert = inverted_[channel].load(std::memory_order_relaxed);

    // Get signal value
    float value = getSignalValue(source, model, currentStep);

    // Apply transformations
    if (invert)
    {
        value = -value;
    }

    return value * gain + offset;
}

float CvOutputRouter::getSignalValue(SignalSource source,
                                     const ZeroCtrlModel& model,
                                     int currentStep) const noexcept
{
    StepState state = model.getCurrentStepState();

    switch (source)
    {
        case SignalSource::None:
            return 0.0f;

        case SignalSource::SequencerPitch:
            return state.pitchCv;

        case SignalSource::SequencerGate:
            // Gate is generated in MainComponent, this returns 5V if step is active
            return state.active ? 5.0f : 0.0f;

        case SignalSource::SequencerTime:
            return state.timeCv;

        case SignalSource::SequencerStrength:
            return state.strengthCv;

        case SignalSource::PressureCV:
            // Phase 3 feature - return 0 for now
            return 0.0f;

        case SignalSource::MasterClock:
            // Clock is generated separately - return 0 (handled in MainComponent)
            return 0.0f;

        case SignalSource::StepGate1:
        case SignalSource::StepGate2:
        case SignalSource::StepGate3:
        case SignalSource::StepGate4:
        case SignalSource::StepGate5:
        case SignalSource::StepGate6:
        case SignalSource::StepGate7:
        case SignalSource::StepGate8:
        {
            // Individual step gates - check if this is the active step
            int stepIndex = static_cast<int>(source) - static_cast<int>(SignalSource::StepGate1);
            if (stepIndex == currentStep && model.isRunning())
            {
                StepState stepState = model.getStepState(stepIndex);
                return stepState.active ? 5.0f : 0.0f;
            }
            return 0.0f;
        }

        case SignalSource::LFO1:
        case SignalSource::LFO2:
        case SignalSource::RandomCV:
            // Phase 5 features - return 0 for now
            return 0.0f;

        default:
            return 0.0f;
    }
}

std::string CvOutputRouter::routingToJson() const
{
    // Simple JSON serialization
    std::string json = "{\n  \"channels\": [\n";

    for (int i = 0; i < kMaxChannels; ++i)
    {
        ChannelConfig config = getChannelConfig(i);

        json += "    {\n";
        json += "      \"source\": " + std::to_string(static_cast<int>(config.source)) + ",\n";
        json += "      \"gain\": " + std::to_string(config.gain) + ",\n";
        json += "      \"offset\": " + std::to_string(config.offset) + ",\n";
        json += "      \"inverted\": " + std::string(config.inverted ? "true" : "false") + "\n";
        json += "    }";

        if (i < kMaxChannels - 1)
            json += ",";
        json += "\n";
    }

    json += "  ]\n}\n";
    return json;
}

bool CvOutputRouter::routingFromJson(const std::string& json)
{
    // Simple JSON parsing (basic implementation for Phase 2)
    // A full implementation would use a JSON library
    // For now, return false (not implemented)
    (void)json;
    return false;
}

const char* CvOutputRouter::getSourceName(SignalSource source)
{
    switch (source)
    {
        case SignalSource::None:              return "None";
        case SignalSource::SequencerPitch:    return "Pitch CV";
        case SignalSource::SequencerGate:     return "Gate";
        case SignalSource::SequencerTime:     return "Time CV";
        case SignalSource::SequencerStrength: return "Strength CV";
        case SignalSource::PressureCV:        return "Pressure CV";
        case SignalSource::MasterClock:       return "Master Clock";
        case SignalSource::StepGate1:         return "Step Gate 1";
        case SignalSource::StepGate2:         return "Step Gate 2";
        case SignalSource::StepGate3:         return "Step Gate 3";
        case SignalSource::StepGate4:         return "Step Gate 4";
        case SignalSource::StepGate5:         return "Step Gate 5";
        case SignalSource::StepGate6:         return "Step Gate 6";
        case SignalSource::StepGate7:         return "Step Gate 7";
        case SignalSource::StepGate8:         return "Step Gate 8";
        case SignalSource::LFO1:              return "LFO 1";
        case SignalSource::LFO2:              return "LFO 2";
        case SignalSource::RandomCV:          return "Random CV";
        default:                              return "Unknown";
    }
}

} // namespace cvseq
