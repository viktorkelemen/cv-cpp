#pragma once

#include "CalibrationData.h"

#include <array>
#include <atomic>
#include <mutex>
#include <string>

namespace cvseq
{

class CalibrationManager
{
public:
    CalibrationManager();

    // Load/save calibration
    bool loadFromFile(const std::string& filePath);
    bool saveToFile(const std::string& filePath) const;

    // Get default calibration file path
    static std::string getDefaultCalibrationFile();

    // Apply calibration (audio thread - lock-free)
    float applyCalibratedCV(int channel, float rawCV) const noexcept;

    // UI thread: Update calibration
    void setChannelCalibration(int channel,
                              float offsetVolts,
                              float scaleVperOct);

    // Get current calibration (UI thread)
    CalibrationData getCalibrationData() const;

    // Check if calibration is loaded
    bool isCalibrated(int channel) const;

private:
    static constexpr int kMaxChannels = 8;

    // Atomic access for audio thread
    std::array<std::atomic<float>, kMaxChannels> offsets_;
    std::array<std::atomic<float>, kMaxChannels> scales_;
    std::array<std::atomic<bool>, kMaxChannels> calibrated_;

    // Cached data for UI thread
    mutable std::mutex mutex_;
    CalibrationData cachedData_;
};

} // namespace cvseq
