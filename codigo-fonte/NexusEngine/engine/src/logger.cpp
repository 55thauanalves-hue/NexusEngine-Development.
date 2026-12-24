#include "nexus/core/logger.hpp"
#include <ctime>
#include <iostream>

namespace nexus {

Logger& Logger::instance() {
    static Logger s_logger;
    return s_logger;
}

const char* Logger::levelName(LogLevel level) {
    switch (level) {
        case LogLevel::Debug: return "DEBUG";
        case LogLevel::Info:  return "INFO";
        case LogLevel::Warn:  return "WARN";
        case LogLevel::Error: return "ERROR";
    }
    return "INFO";
}

std::string Logger::nowIso() {
    std::time_t t = std::time(nullptr);
    std::tm tmBuf{};
#if defined(_WIN32)
    gmtime_s(&tmBuf, &t);
#else
    gmtime_r(&t, &tmBuf);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tmBuf);
    return std::string(buf);
}

void Logger::log(LogLevel level, const std::string& category, const std::string& message) {
    if (static_cast<int>(level) < static_cast<int>(minLevel_)) return;
    if (entries_.size() >= maxEntries_) {
        entries_.erase(entries_.begin());
    }
    LogEntry entry{level, nowIso(), category, message};
    if (echo_) {
        std::ostream& os = (level == LogLevel::Error) ? std::cerr : std::cout;
        os << "[" << entry.timestamp << "] [" << levelName(level) << "] [" << category << "] " << message << "\n";
    }
    entries_.push_back(std::move(entry));
}

} // namespace nexus
