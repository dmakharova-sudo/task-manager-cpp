#include "menu.h"
#include "task_manager.h"
#include <iostream>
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

constexpr const char* fileName = "tasks.txt";

bool commit(TaskManager& manager, TaskManager& updated) {
    if (!updated.save(fileName)) {
        std::cerr << "Ошибка записи tasks.txt. Изменение отменено.\n";
        return false;
    }
    manager = std::move(updated);
    return true;
}

void show(const std::vector<Task>& tasks) {
    if (tasks.empty()) std::cout << "Список пуст.\n";
    for (const Task& t : tasks)
        std::cout << "#" << t.id << " | " << priorityLabel(t.priority) << " | "
                  << statusLabel(t.status) << " | " << t.title << '\n';
}

void promptAndAddTask(TaskManager& manager) {
    std::cout << "Название (Enter — отмена): ";
    std::string title;
    if (!std::getline(std::cin, title) || title.find_first_not_of(" \t\r") == std::string::npos) return;
    int choice;
    if (!readNumber("Приоритет: 1 — низкий, 2 — средний, 3 — высокий: ", 1, 3, choice)) return;
    TaskManager updated = manager;
    int id = updated.addTask(title, static_cast<Priority>(choice));
    if (!id || !commit(manager, updated)) return;
    std::cout << "Добавлена задача #" << id << ".\n";
}

void promptAndChangeStatus(TaskManager& manager) {
    if (manager.count() == 0) { show(manager.byPriority()); return; }
    int id, choice;
    if (!readNumber("Номер задачи: ", 1, manager.count(), id)) return;
    if (!readNumber("Статус: 1 — запланирована, 2 — в работе, 3 — выполнена: ", 1, 3, choice)) return;
    auto status = static_cast<Status>(choice);
    TaskManager updated = manager;
    if (!updated.changeStatus(id, status) || !commit(manager, updated)) return;
    std::cout << "Задача #" << id << ": " << statusLabel(status) << ".\n";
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
        std::cerr << "Не удалось прочитать tasks.txt. Проверьте формат и права доступа. Файл сохранён без изменений.\n";
        return;
    }
    int command;
    while (readNumber("\n1 — Добавить, 2 — Список, 3 — Изменить статус, 4 — По статусу, 0 — Выход\n> ", 0, 4, command)) {
        switch (command) {
            case 1: promptAndAddTask(manager); break;
            case 2: show(manager.byPriority()); break;
            case 3: promptAndChangeStatus(manager); break;
            case 4: {
                int choice;
                if (readNumber("Статус: 1 — запланирована, 2 — в работе, 3 — выполнена: ", 1, 3, choice))
                    show(manager.byStatus(static_cast<Status>(choice)));
                break;
            }
            case 0: return;
        }
    }
}
