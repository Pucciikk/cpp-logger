// Консольное приложение для проверки библиотеки логирования.
// Схема работы:
//   - главный поток читает строки из stdin;
//   - разобранные записи передаются через потокобезопасную очередь
//     в рабочий поток, который выполняет запись в журнал;
//   - главный поток сразу готов принимать следующий ввод.
//
// Формат ввода:
//   [УРОВЕНЬ] сообщение     — уровень (DEBUG/INFO/ERROR) необязателен;
//   /level УРОВЕНЬ          — смена уровня важности по умолчанию;
//   /quit или Ctrl+D        — завершение работы.

#include "logger.h" //используем logger h 
#include <condition_variable> //механизм "усыпить поток, пока не случится событие"
#include <iostream>
#include <mutex>//замок: пока один поток держит, второй ждёт
#include <optional> //даёт optional<T>: коробочка, в которой либо лежит значение типа T, либо не лежит ничего
#include <queue> //даёт queue: очередь FIFO, первым вошёл — первым вышел
#include <sstream>//строковые потоки, у нас std::istringstream: заворачиваешь строку и читаешь из неё как из cin, слово за словом
#include <string> 
#include <thread> //про требование "передавать данные в отдельный поток"

namespace {
// Запрос, передаваемый из потока ввода в поток записи.
// Либо сообщение для журнала, либо команда смены уровня по умолчанию.
// Смена уровня идёт через ту же очередь, чтобы сохранялся порядок
// операций относительно уже принятых сообщений.
struct LogRequest {
    std::string message;
    std::optional<logging::Level> level;           // отсутствует => уровень по умолчанию
    std::optional<logging::Level> new_default_level; // задан => команда смены уровня
};

// Потокобезопасная очередь запросов на запись.
class LogQueue {
public:
    void push(LogRequest request) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            queue_.push(std::move(request));
        }
        cv_.notify_one();
    }

    // Блокируется до появления элемента или закрытия очереди.
    // Возвращает std::nullopt, если очередь закрыта и пуста.
    std::optional<LogRequest> pop() {
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait(lock, [this] { return !queue_.empty() || closed_; });

        if (queue_.empty()) {
            return std::nullopt;
        }
        LogRequest request = std::move(queue_.front());
        queue_.pop();
        return request;
    }

    // Закрытие очереди: рабочий поток дописывает остаток и завершается.
    void close() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            closed_ = true;
        }
        cv_.notify_all();
    }

private:
    std::queue<LogRequest> queue_;
    std::mutex mutex_;
    std::condition_variable cv_;
    bool closed_ = false;
};

// Рабочий поток: забирает запросы из очереди и пишет их в журнал.
void writer_loop(LogQueue& queue, logging::Logger& logger) {
    while (auto request = queue.pop()) {
        if (request->new_default_level) {
            logger.set_default_level(*request->new_default_level);
            continue;
        }

        const bool ok = request->level
            ? logger.log(request->message, *request->level)
            : logger.log(request->message);

        if (!ok) {
            std::cerr << "Ошибка записи в файл журнала\n";
        }
    }
}

// Разбор строки пользователя: необязательный уровень первым словом.
LogRequest parse_input(const std::string& line) {
    LogRequest request;

    std::istringstream stream(line);
    std::string first_word;
    stream >> first_word;

    logging::Level level;
    if (level_from_string(first_word, level)) {
        request.level = level;
        std::string rest;
        std::getline(stream, rest);
        const auto pos = rest.find_first_not_of(' ');
        request.message = (pos == std::string::npos) ? "" : rest.substr(pos);
    } else {
        request.message = line;
    }
    return request;
}

void print_usage(const char* program) {
    std::cerr << "Использование: " << program << " <файл_журнала> <уровень>\n"
              << "  уровень: DEBUG | INFO | ERROR\n";
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc != 3) {
        print_usage(argv[0]);
        return 1;
    }

    logging::Level default_level;
    if (!logging::level_from_string(argv[2], default_level)) {
        std::cerr << "Неизвестный уровень важности: " << argv[2] << '\n';
        print_usage(argv[0]);
        return 1;
    }

    std::optional<logging::Logger> logger;
    try {
        logger.emplace(argv[1], default_level);
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }

    LogQueue queue;
    std::thread writer(writer_loop, std::ref(queue), std::ref(*logger));

    std::cout << "Журнал: " << argv[1]
              << ", уровень по умолчанию: " << logging::to_string(default_level) << '\n'
              << "Ввод: [DEBUG|INFO|ERROR] сообщение. Команды: /level <уровень>, /quit\n";

    std::string line;
    while (true) {
        std::cout << "> " << std::flush;
        if (!std::getline(std::cin, line)) {
            break; // конец ввода (Ctrl+D)
        }
        if (line.empty()) {
            continue;
        }
        if (line == "/quit") {
            break;
        }

        if (line.rfind("/level", 0) == 0) {
            std::istringstream stream(line);
            std::string command, level_text;
            stream >> command >> level_text;

            logging::Level new_level;
            if (logging::level_from_string(level_text, new_level)) {
                LogRequest request;
                request.new_default_level = new_level;
                queue.push(std::move(request));
                std::cout << "Уровень по умолчанию: "
                          << logging::to_string(new_level) << '\n';
            } else {
                std::cerr << "Неизвестный уровень: " << level_text << '\n';
            }
            continue;
        }

        queue.push(parse_input(line));
    }

    queue.close();
    writer.join();
    return 0;
}
