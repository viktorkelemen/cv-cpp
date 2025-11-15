#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace cvseq
{

struct CalibrationData
{
    static constexpr int kMaxChannels = 8;

    // Per-channel calibration
    struct ChannelCalibration
    {
        float offsetVolts;       // DC offset (e.g., -0.003V)
        float scaleVperOct;      // Should be ~1.0 (e.g., 1.002)
        bool isCalibrated;       // Has been calibrated

        ChannelCalibration() noexcept
            : offsetVolts(0.0f)
            , scaleVperOct(1.0f)
            , isCalibrated(false)
        {
        }

        ChannelCalibration(float offset, float scale, bool calibrated) noexcept
            : offsetVolts(offset)
            , scaleVperOct(scale)
            , isCalibrated(calibrated)
        {
        }
    };

    std::array<ChannelCalibration, kMaxChannels> channels;

    // Metadata
    int version;                 // Calibration format version
    int64_t timestamp;           // Unix timestamp
    double sampleRate;           // Sample rate during calibration
    std::string deviceName;      // Audio device name

    CalibrationData() noexcept
        : version(1)
        , timestamp(0)
        , sampleRate(48000.0)
        , deviceName()
    {
    }

    // Serialization
    std::string toJson() const;
    static CalibrationData fromJson(const std::string& json);

    // Validation
    bool isValid() const noexcept;

    // Default values
    static CalibrationData createDefault() noexcept;
};

} // namespace cvseq
