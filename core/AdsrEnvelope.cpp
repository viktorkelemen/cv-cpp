#include "AdsrEnvelope.h"

#include <algorithm>
#include <cmath>

namespace cvseq
{

void AdsrEnvelope::setSampleRate(double sampleRate) noexcept
{
    if (sampleRate > 0.0)
        sampleRate_ = sampleRate;
}

void AdsrEnvelope::setParameters(const AdsrParameters& params) noexcept
{
    params_ = params;
    params_.attack = std::max(0.0f, params_.attack);
    params_.decay = std::max(0.001f, params_.decay);
    params_.sustain = std::clamp(params_.sustain, 0.0f, 1.0f);
    params_.release = std::max(0.001f, params_.release);

    attackIncrement_ = calculateAttackIncrement();
    decayIncrement_ = calculateDecayIncrement();
    releaseIncrement_ = calculateReleaseIncrement();
}

void AdsrEnvelope::noteOn() noexcept
{
    if (params_.attack <= 0.0001f)
    {
        // Instant attack
        currentLevel_ = 1.0f;
        state_ = State::Decay;
    }
    else
    {
        state_ = State::Attack;
        attackIncrement_ = calculateAttackIncrement();
    }
}

void AdsrEnvelope::noteOff() noexcept
{
    if (state_ != State::Idle)
    {
        releaseStartLevel_ = currentLevel_;
        releaseIncrement_ = calculateReleaseIncrement();
        state_ = State::Release;
    }
}

void AdsrEnvelope::reset() noexcept
{
    state_ = State::Idle;
    currentLevel_ = 0.0f;
    releaseStartLevel_ = 0.0f;
}

float AdsrEnvelope::getNextSample() noexcept
{
    switch (state_)
    {
        case State::Idle:
            return 0.0f;

        case State::Attack:
            currentLevel_ += attackIncrement_;
            if (currentLevel_ >= 1.0f)
            {
                currentLevel_ = 1.0f;
                state_ = State::Decay;
                decayIncrement_ = calculateDecayIncrement();
            }
            return currentLevel_;

        case State::Decay:
            currentLevel_ -= decayIncrement_;
            if (currentLevel_ <= params_.sustain)
            {
                currentLevel_ = params_.sustain;
                state_ = State::Sustain;
            }
            return currentLevel_;

        case State::Sustain:
            return currentLevel_;

        case State::Release:
            currentLevel_ -= releaseIncrement_;
            if (currentLevel_ <= 0.0f)
            {
                currentLevel_ = 0.0f;
                state_ = State::Idle;
            }
            return currentLevel_;
    }

    return 0.0f;
}

float AdsrEnvelope::calculateAttackIncrement() const noexcept
{
    if (params_.attack <= 0.0001f)
        return 1.0f;

    const float attackSamples = static_cast<float>(sampleRate_ * params_.attack);
    return 1.0f / attackSamples;
}

float AdsrEnvelope::calculateDecayIncrement() const noexcept
{
    const float decaySamples = static_cast<float>(sampleRate_ * params_.decay);
    const float decayRange = 1.0f - params_.sustain;
    return decayRange / decaySamples;
}

float AdsrEnvelope::calculateReleaseIncrement() const noexcept
{
    const float releaseSamples = static_cast<float>(sampleRate_ * params_.release);
    return releaseStartLevel_ / releaseSamples;
}

} // namespace cvseq
