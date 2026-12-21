#include "menu.h"
#include "task_manager.h"
#include <iostream>
#include <climits>
#include <iomanip>
#include <filesystem>
#include <utility>
#include <sstream>
#ifdef _WIN32
#include <windows.h>
#endif

namespace {
const char* priorityLabel(Priority p) {
    if (p == Priority::high) return "Высокий";
    if (p == Priority::medium) return "Средний";
    return "Низкий";
}

const char* statusLabel(Status s) {
    if (s == Status::active) return "В работе";
    if (s == Status::done) return "Выполнена";
    return "Запланирована";
}

bool readNumber(const char* prompt, int min, int max, int& value) {
    std::string line;
    while (std::cout << prompt && std::getline(std::cin, line)) {
        std::istringstream input(line);
        char extra;
        if ((input >> value) && !(input >> extra) && value >= min && value <= max)
            return true;
        std::cout << "Введите целое число от " << min << " до " << max << ".\n";
    }
    return false;
}

constexpr const char* fileName = "data/tasks.txt";

bool commit(TaskManager& manager, TaskManager& updated) {
    if (!updated.save(fileName)) {
        std::cerr << "Ошибка записи data/tasks.txt. Изменение отменено.\n";
        return false;
    }
    manager = std::move(updated);
    return true;
}

void show(const std::vector<Task>& tasks) {
    if (tasks.empty()) std::cout << "Список пуст.\n";
    for (const Task& t : tasks) {
        std::cout << "#" << t.id << " | " << priorityLabel(t.priority) << " | "
                  << statusLabel(t.status) << " | " << t.title;
        if (!t.deadline.empty()) std::cout << " | до " << t.deadline;
        std::cout << '\n';
    }
}

bool readDeadline(std::string& date) {
    while (std::cout << "Срок ГГГГ-ММ-ДД (Enter — без срока): "
           && std::getline(std::cin, date)) {
        if (TaskManager::validDeadline(date)) return true;
        std::cout << "Проверьте дату и формат.\n";
    }
    return false;
}

void promptTask(TaskManager& manager, int id = 0) {
    std::cout << "Название (Enter — отмена): ";
    std::string title, date;
    if (!std::getline(std::cin, title) || title.find_first_not_of(" \t\r") == std::string::npos) return;
    int choice;
    if (!readNumber("Приоритет: 1 — низкий, 2 — средний, 3 — высокий: ", 1, 3, choice)
        || !readDeadline(date)) return;
    auto priority = static_cast<Priority>(choice);
    TaskManager updated = manager;
    if (!id) id = updated.addTask(title, priority, date);
    else if (!updated.editTask(id, title, priority, date)) return;
    if (id && commit(manager, updated)) std::cout << "Сохранена задача #" << id << ".\n";
    if (!id) std::cerr << "Не удалось создать задачу.\n";
}

const char* statusPrompt = "Статус: 1 — запланирована, 2 — в работе, 3 — выполнена: ";

void changeTask(TaskManager& manager, int command) {
    if (!manager.count()) { show({}); return; }
    int id, choice;
    if (!readNumber("Номер задачи: ", 1, INT_MAX, id)) return;
    const Task* task = manager.find(id);
    if (!task) {
        std::cout << "Задача не найдена.\n";
        return;
    }
    show({*task});
    if (command == 5) { promptTask(manager, id); return; }
    TaskManager updated = manager;
    if (command == 6) {
        if (!readNumber("Удалить задачу? 1 — да, 0 — отмена: ", 0, 1, choice) || !choice) return;
        if (updated.removeTask(id) && commit(manager, updated)) std::cout << "Задача удалена.\n";
    } else {
        if (!readNumber(statusPrompt, 1, 3, choice)) return;
        auto status = static_cast<Status>(choice);
        if (updated.changeStatus(id, status) && commit(manager, updated))
            std::cout << "Задача #" << id << ": " << statusLabel(status) << ".\n";
    }
}

void showStatistics(const TaskManager& manager) {
    const auto stats = manager.statistics();
    std::cout << "Всего: " << manager.count() << ", запланировано: " << stats.planned
              << ", в работе: " << stats.active << ", выполнено: " << stats.done
              << " (" << std::fixed << std::setprecision(1) << stats.completionPercent() << "%)\n";
}
} // namespace

void runMenu() {
#ifdef _WIN32
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);
#endif
    TaskManager manager;
    std::error_code error;
    bool exists = std::filesystem::exists(fileName, error);
    if (error || (exists && !manager.load(fileName))) {
        std::cerr << "Не удалось прочитать data/tasks.txt. Проверьте формат и права доступа. Файл сохранён без изменений.\n";
        return;
    }
    const char* menu =
        "\n1 — Добавить        2 — По приоритету   3 — Изменить статус\n"
        "4 — По статусу      5 — Редактировать   6 — Удалить\n"
        "7 — Поиск           8 — По сроку        9 — Статистика\n0 — Выход\n> ";
    int command;
    while (readNumber(menu, 0, 9, command)) {
        switch (command) {
            case 1: promptTask(manager); break;
            case 2: show(manager.byPriority()); break;
            case 3: case 5: case 6: changeTask(manager, command); break;
            case 4: {
                int choice;
                if (readNumber(statusPrompt, 1, 3, choice))
                    show(manager.byStatus(static_cast<Status>(choice)));
                break;
            }
            case 7: {
                std::string query;
                std::cout << "Часть названия с учётом регистра: ";
                if (std::getline(std::cin, query)) show(manager.search(query));
                break;
            }
            case 8: show(manager.ordered(DeadlineOrder{})); break;
            case 9: showStatistics(manager); break;
            case 0: return;
        }
    }
}
