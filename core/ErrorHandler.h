#pragma once

#include <atomic>
#include <chrono>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

namespace cvseq
{

class ErrorHandler
{
public:
    enum class Severity
    {
        Info,
        Warning,
        Error,
        Critical
    };

    struct ErrorReport
    {
        Severity severity;
        std::string component;
        std::string message;
        std::chrono::system_clock::time_point timestamp;

        ErrorReport(Severity sev, const std::string& comp, const std::string& msg)
            : severity(sev)
            , component(comp)
            , message(msg)
            , timestamp(std::chrono::system_clock::now())
        {
        }
    };

    // Thread-safe error reporting
    static void reportError(Severity severity,
                          const std::string& component,
                          const std::string& message);

    // Get recent errors (UI thread)
    static std::vector<ErrorReport> getRecentErrors(int maxCount = 10);

    // Audio thread: Set error flag (lock-free)
    static void setAudioThreadError(bool hasError);
    static bool hasAudioThreadError();

    // Clear error flag
    static void clearAudioThreadError();

private:
    // Static members (defined in ErrorHandler.cpp)
    static std::atomic<bool> audioThreadError_;
    static std::mutex errorLogMutex_;
    static std::deque<ErrorReport> errorLog_;

    // Maximum errors to keep in log
    static constexpr int kMaxErrorLogSize = 100;
};

} // namespace cvseq
