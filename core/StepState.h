#pragma once

#include <type_traits>

namespace cvseq
{

// Per-step parameters (thread-safe POD)
// This struct is designed to be atomically copied on 64-bit systems
struct StepState
{
    float pitchCv;      // -5V to +5V (10 octaves, 1V/oct standard)
    float timeCv;       // 0V to +5V (gate length modulation)
    float strengthCv;   // 0V to +5V (velocity/amplitude)
    bool active;        // Step on/off

    // Default constructor
    StepState() noexcept
        : pitchCv(0.0f)
        , timeCv(2.5f)      // Default to mid-range gate length
        , strengthCv(5.0f)  // Default to full strength
        , active(true)
    {
    }

    // Parameterized constructor
    StepState(float pitch, float time, float strength, bool isActive) noexcept
        : pitchCv(pitch)
        , timeCv(time)
        , strengthCv(strength)
        , active(isActive)
    {
    }
} __attribute__((aligned(16)));

// Compile-time checks to ensure thread safety
static_assert(std::is_trivially_copyable<StepState>::value,
              "StepState must be trivially copyable for thread-safe access");

static_assert(sizeof(StepState) == 16,
              "StepState size should be 16 bytes for optimal atomic access");

} // namespace cvseq
