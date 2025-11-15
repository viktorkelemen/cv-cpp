#include "CalibrationManager.h"

#include <fstream>
#include <cstdlib>

namespace cvseq
{

CalibrationManager::CalibrationManager()
    : cachedData_(CalibrationData::createDefault())
{
    // Initialize atomics with default values
    for (int i = 0; i < kMaxChannels; ++i)
    {
        offsets_[i].store(0.0f, std::memory_order_relaxed);
        scales_[i].store(1.0f, std::memory_order_relaxed);
        calibrated_[i].store(false, std::memory_order_relaxed);
    }

    // Try to load default calibration file
    std::string defaultPath = getDefaultCalibrationFile();
    loadFromFile(defaultPath);
}

bool CalibrationManager::loadFromFile(const std::string& filePath)
{
    std::ifstream file(filePath);
    if (!file.is_open())
    {
        return false;
    }

    // Read entire file
    std::string json((std::istreambuf_iterator<char>(file)),
                     std::istreambuf_iterator<char>());

    file.close();

    // Parse JSON
    CalibrationData data = CalibrationData::fromJson(json);

    if (!data.isValid())
    {
        return false;
    }

    // Update atomics for audio thread
    for (int i = 0; i < kMaxChannels; ++i)
    {
        offsets_[i].store(data.channels[i].offsetVolts, std::memory_order_relaxed);
        scales_[i].store(data.channels[i].scaleVperOct, std::memory_order_relaxed);
        calibrated_[i].store(data.channels[i].isCalibrated, std::memory_order_relaxed);
    }

    // Update cached data
    {
        std::lock_guard<std::mutex> lock(mutex_);
        cachedData_ = data;
    }

    return true;
}

bool CalibrationManager::saveToFile(const std::string& filePath) const
{
    CalibrationData data;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        data = cachedData_;
    }

    std::string json = data.toJson();

    std::ofstream file(filePath);
    if (!file.is_open())
    {
        return false;
    }

    file << json;
    file.close();

    return true;
}

std::string CalibrationManager::getDefaultCalibrationFile()
{
    // Platform-specific paths
#if defined(__APPLE__)
    const char* home = std::getenv("HOME");
    if (home)
    {
        return std::string(home) + "/Library/Application Support/cv-cpp/zero-ctrl-calibration.json";
    }
    return "/tmp/zero-ctrl-calibration.json";
#elif defined(_WIN32)
    const char* appdata = std::getenv("APPDATA");
    if (appdata)
    {
        return std::string(appdata) + "\\cv-cpp\\zero-ctrl-calibration.json";
    }
    return "zero-ctrl-calibration.json";
#else
    // Linux
    const char* home = std::getenv("HOME");
    if (home)
    {
        return std::string(home) + "/.config/cv-cpp/zero-ctrl-calibration.json";
    }
    return "/tmp/zero-ctrl-calibration.json";
#endif
}

float CalibrationManager::applyCalibratedCV(int channel, float rawCV) const noexcept
{
    if (channel < 0 || channel >= kMaxChannels)
        return rawCV;

    bool isCalib = calibrated_[channel].load(std::memory_order_relaxed);
    if (!isCalib)
        return rawCV;

    float offset = offsets_[channel].load(std::memory_order_relaxed);
    float scale = scales_[channel].load(std::memory_order_relaxed);

    // Apply calibration: output = (input * scale) + offset
    return (rawCV * scale) + offset;
}

void CalibrationManager::setChannelCalibration(int channel,
                                               float offsetVolts,
                                               float scaleVperOct)
{
    if (channel < 0 || channel >= kMaxChannels)
        return;

    // Update atomics
    offsets_[channel].store(offsetVolts, std::memory_order_relaxed);
    scales_[channel].store(scaleVperOct, std::memory_order_relaxed);
    calibrated_[channel].store(true, std::memory_order_relaxed);

    // Update cached data
    {
        std::lock_guard<std::mutex> lock(mutex_);
        cachedData_.channels[channel].offsetVolts = offsetVolts;
        cachedData_.channels[channel].scaleVperOct = scaleVperOct;
        cachedData_.channels[channel].isCalibrated = true;
    }
}

CalibrationData CalibrationManager::getCalibrationData() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return cachedData_;
}

bool CalibrationManager::isCalibrated(int channel) const
{
    if (channel < 0 || channel >= kMaxChannels)
        return false;

    return calibrated_[channel].load(std::memory_order_relaxed);
}

} // namespace cvseq
