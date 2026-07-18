#include "logger.h"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace logging {

std::string to_string(Level level) {
    switch (level) {
        case Level::Debug: return "DEBUG";
        case Level::Info:  return "INFO";
        case Level::Error: return "ERROR";
    }
    return "UNKNOWN";
}

bool level_from_string(const std::string& text, Level& out) {
    std::string upper = text;
    std::transform(upper.begin(), upper.end(), upper.begin(),
                   [](unsigned char c) { return std::toupper(c); });

    if (upper == "DEBUG") { out = Level::Debug; return true; }
    if (upper == "INFO")  { out = Level::Info;  return true; }
    if (upper == "ERROR") { out = Level::Error; return true; }
    return false;
}

Logger::Logger(const std::string& filename, Level default_level)
    : default_level_(default_level) {
    file_.open(filename, std::ios::app);
    if (!file_.is_open()) {
        throw std::runtime_error("Logger: cannot open log file '" + filename + "'");
    }
}

Logger::~Logger() = default;

void Logger::set_default_level(Level level) {
    std::lock_guard<std::mutex> lock(mutex_);
    default_level_ = level;
}

Level Logger::default_level() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return default_level_;
}

bool Logger::log(const std::string& message, Level level) {
    std::lock_guard<std::mutex> lock(mutex_);

    if (level < default_level_) {
        return true; // сообщение отфильтровано, это не ошибка
    }

    file_ << format_entry(message, level) << '\n';
    file_.flush();

    if (!file_.good()) {
        file_.clear(); // сбрасываем флаги ошибок, чтобы не блокировать дальнейшую работу
        return false;
    }
    return true;
}

bool Logger::log(const std::string& message) {
    std::lock_guard<std::mutex> lock(mutex_);

    file_ << format_entry(message, default_level_) << '\n';
    file_.flush();

    if (!file_.good()) {
        file_.clear();
        return false;
    }
    return true;
}

std::string Logger::format_entry(const std::string& message, Level level) const {
    const auto now = std::chrono::system_clock::now();
    const std::time_t time = std::chrono::system_clock::to_time_t(now);

    std::tm tm_buf{};
    localtime_r(&time, &tm_buf);

    std::ostringstream out;
    out << std::put_time(&tm_buf, "%Y-%m-%d %H:%M:%S")
        << " [" << to_string(level) << "] "
        << message;
    return out.str();
}

} // namespace logging
