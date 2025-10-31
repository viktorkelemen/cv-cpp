#pragma once

namespace cvseq
{

struct AdsrParameters
{
    float attack = 0.0f;   // Attack time in seconds
    float decay = 0.1f;    // Decay time in seconds
    float sustain = 0.0f;  // Sustain level (0.0-1.0)
    float release = 0.1f;  // Release time in seconds
};

class AdsrEnvelope
{
public:
    enum class State
    {
        Idle,
        Attack,
        Decay,
        Sustain,
        Release
    };

    AdsrEnvelope() = default;

    void setSampleRate(double sampleRate) noexcept;
    void setParameters(const AdsrParameters& params) noexcept;

    void noteOn() noexcept;
    void noteOff() noexcept;
    void reset() noexcept;

    float getNextSample() noexcept;
    bool isActive() const noexcept { return state_ != State::Idle; }
    State getState() const noexcept { return state_; }

private:
    float calculateAttackIncrement() const noexcept;
    float calculateDecayIncrement() const noexcept;
    float calculateReleaseIncrement() const noexcept;

    AdsrParameters params_;
    State state_ = State::Idle;
    double sampleRate_ = 48000.0;
    float currentLevel_ = 0.0f;
    float attackIncrement_ = 0.0f;
    float decayIncrement_ = 0.0f;
    float releaseIncrement_ = 0.0f;
    float releaseStartLevel_ = 0.0f;
};

} // namespace cvseq
