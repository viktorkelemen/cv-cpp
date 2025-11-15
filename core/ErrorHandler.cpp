#include "ErrorHandler.h"

#include <iostream>

namespace cvseq
{

// Static member definitions
std::atomic<bool> ErrorHandler::audioThreadError_{false};
std::mutex ErrorHandler::errorLogMutex_;
std::deque<ErrorHandler::ErrorReport> ErrorHandler::errorLog_;

void ErrorHandler::reportError(Severity severity,
                               const std::string& component,
                               const std::string& message)
{
    // Create error report
    ErrorReport report(severity, component, message);

    // Thread-safe log storage
    {
        std::lock_guard<std::mutex> lock(errorLogMutex_);

        errorLog_.push_back(report);

        // Limit log size
        while (errorLog_.size() > kMaxErrorLogSize)
        {
            errorLog_.pop_front();
        }
    }

    // Also log to console for debugging
    const char* severityStr;
    switch (severity)
    {
        case Severity::Info:     severityStr = "INFO"; break;
        case Severity::Warning:  severityStr = "WARNING"; break;
        case Severity::Error:    severityStr = "ERROR"; break;
        case Severity::Critical: severityStr = "CRITICAL"; break;
        default:                 severityStr = "UNKNOWN"; break;
    }

    std::cerr << "[" << severityStr << "] " << component << ": " << message << std::endl;
}

std::vector<ErrorHandler::ErrorReport> ErrorHandler::getRecentErrors(int maxCount)
{
    std::vector<ErrorReport> result;

    std::lock_guard<std::mutex> lock(errorLogMutex_);

    // Get last N errors
    int startIndex = std::max(0, static_cast<int>(errorLog_.size()) - maxCount);

    for (size_t i = static_cast<size_t>(startIndex); i < errorLog_.size(); ++i)
    {
        result.push_back(errorLog_[i]);
    }

    return result;
}

void ErrorHandler::setAudioThreadError(bool hasError)
{
    audioThreadError_.store(hasError, std::memory_order_seq_cst);
}

bool ErrorHandler::hasAudioThreadError()
{
    return audioThreadError_.load(std::memory_order_seq_cst);
}

void ErrorHandler::clearAudioThreadError()
{
    audioThreadError_.store(false, std::memory_order_seq_cst);
}

} // namespace cvseq
