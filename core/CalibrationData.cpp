#include "CalibrationData.h"

#include <chrono>
#include <sstream>

namespace cvseq
{

std::string CalibrationData::toJson() const
{
    std::ostringstream oss;

    oss << "{\n";
    oss << "  \"version\": " << version << ",\n";
    oss << "  \"timestamp\": " << timestamp << ",\n";
    oss << "  \"sampleRate\": " << sampleRate << ",\n";
    oss << "  \"deviceName\": \"" << deviceName << "\",\n";
    oss << "  \"channels\": [\n";

    for (size_t i = 0; i < channels.size(); ++i)
    {
        const auto& ch = channels[i];
        oss << "    {\n";
        oss << "      \"offsetVolts\": " << ch.offsetVolts << ",\n";
        oss << "      \"scaleVperOct\": " << ch.scaleVperOct << ",\n";
        oss << "      \"isCalibrated\": " << (ch.isCalibrated ? "true" : "false") << "\n";
        oss << "    }";

        if (i < channels.size() - 1)
            oss << ",";
        oss << "\n";
    }

    oss << "  ]\n";
    oss << "}\n";

    return oss.str();
}

CalibrationData CalibrationData::fromJson(const std::string& json)
{
    // Simple JSON parsing - basic implementation for Phase 2
    // A full implementation would use a JSON library
    // For now, return default calibration
    (void)json;
    return createDefault();
}

bool CalibrationData::isValid() const noexcept
{
    // Check version
    if (version < 1 || version > 100)
        return false;

    // Check sample rate
    if (sampleRate < 44100.0 || sampleRate > 192000.0)
        return false;

    // Check calibration values are reasonable
    for (const auto& ch : channels)
    {
        if (ch.isCalibrated)
        {
            // Offset should be within ±0.5V
            if (ch.offsetVolts < -0.5f || ch.offsetVolts > 0.5f)
                return false;

            // Scale should be close to 1.0 (0.9 to 1.1)
            if (ch.scaleVperOct < 0.9f || ch.scaleVperOct > 1.1f)
                return false;
        }
    }

    return true;
}

CalibrationData CalibrationData::createDefault() noexcept
{
    CalibrationData data;
    data.version = 1;
    data.timestamp = std::chrono::system_clock::now().time_since_epoch().count();
    data.sampleRate = 48000.0;
    data.deviceName = "Default";

    // All channels default to no calibration
    for (auto& ch : data.channels)
    {
        ch.offsetVolts = 0.0f;
        ch.scaleVperOct = 1.0f;
        ch.isCalibrated = false;
    }

    return data;
}

} // namespace cvseq
