#pragma once

#include <fstream>
#include <mutex>
#include <string>

namespace logging {

// Уровни важности сообщений (по возрастанию).
enum class Level {
    Debug = 0,
    Info  = 1,
    Error = 2
};

// Строковое представление уровня для записи в журнал.
std::string to_string(Level level);

// Разбор уровня из строки (без учёта регистра).
// Возвращает false, если строка не является допустимым уровнем.
bool level_from_string(const std::string& text, Level& out);

// Потокобезопасный журнал сообщений на основе текстового файла.
class Logger {
public:
    // Открывает файл журнала в режиме дозаписи.
    // Бросает std::runtime_error, если файл открыть не удалось.
    Logger(const std::string& filename, Level default_level);
    ~Logger();

    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    // Смена уровня важности по умолчанию после инициализации.
    void set_default_level(Level level);
    Level default_level() const;

    // Запись сообщения с указанным уровнем важности.
    // Сообщения с уровнем ниже уровня по умолчанию не записываются
    // (возвращается true, т.к. это не ошибка).
    // Возвращает false при ошибке записи в файл.
    bool log(const std::string& message, Level level);

    // Запись сообщения с уровнем важности по умолчанию.
    bool log(const std::string& message);

private:
    std::string format_entry(const std::string& message, Level level) const;

    std::ofstream file_;
    Level default_level_;
    mutable std::mutex mutex_;
};

} // namespace logging
