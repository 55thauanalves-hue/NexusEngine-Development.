#pragma once
#include <string>
#include <vector>

namespace nexus {

enum class LogLevel {
    Debug = 0,
    Info = 1,
    Warn = 2,
    Error = 3
};

struct LogEntry {
    LogLevel level{LogLevel::Info};
    std::string timestamp;
    std::string category;
    std::string message;
};

class Logger {
public:
    static Logger& instance();

    void log(LogLevel level, const std::string& category, const std::string& message);
    void debug(const std::string& cat, const std::string& msg) { log(LogLevel::Debug, cat, msg); }
    void info(const std::string& cat, const std::string& msg)  { log(LogLevel::Info, cat, msg); }
    void warn(const std::string& cat, const std::string& msg)  { log(LogLevel::Warn, cat, msg); }
    void error(const std::string& cat, const std::string& msg) { log(LogLevel::Error, cat, msg); }

    void setMinLevel(LogLevel level) { minLevel_ = level; }
    void setEchoToConsole(bool echo) { echo_ = echo; }
    void clear() { entries_.clear(); }

    const std::vector<LogEntry>& entries() const { return entries_; }
    static const char* levelName(LogLevel level);

private:
    Logger() = default;
    static std::string nowIso();

    LogLevel minLevel_{LogLevel::Info};
    bool echo_{false};
    std::size_t maxEntries_{500};
    std::vector<LogEntry> entries_;
};

} // namespace nexus
