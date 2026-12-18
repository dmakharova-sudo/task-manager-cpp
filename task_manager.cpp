#include "task_manager.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace {
bool validTitle(const std::string& title) {
    return title.find_first_not_of(" \t\r\n") != std::string::npos
        && title.find_first_of("\r\n") == std::string::npos;
}
}

int TaskManager::addTask(const std::string& title, Priority priority) {
    if (!validTitle(title) || priority < Priority::low || priority > Priority::high) return 0;
    int id = count() + 1;
    tasks.push_back({id, title, priority});
    return id;
}

bool TaskManager::changeStatus(int id, Status status) {
    if (status < Status::planned || status > Status::done) return false;
    for (Task& task : tasks) {
        if (task.id == id) {
            task.status = status;
            return true;
        }
    }
    return false;
}

std::vector<Task> TaskManager::byPriority() const {
    // Сортируем копию; при равном приоритете сохраняем порядок добавления.
    auto sorted = tasks;
    std::stable_sort(sorted.begin(), sorted.end(), [](const Task& a, const Task& b) {
        return a.priority > b.priority;
    });
    return sorted;
}

int TaskManager::count() const {
    return static_cast<int>(tasks.size());
}

std::vector<Task> TaskManager::byStatus(Status status) const {
    auto result = byPriority();
    result.erase(std::remove_if(result.begin(), result.end(),
        [status](const Task& task) { return task.status != status; }), result.end());
    return result;
}

bool TaskManager::save(const std::string& path) const {
    const auto temp = path + ".tmp";
    std::ofstream out(temp);
    if (!out) return false;
    out << count() << '\n';
    for (const Task& task : tasks) {
        out << task.id << ' ' << static_cast<int>(task.priority) << ' '
            << static_cast<int>(task.status) << ' ' << std::quoted(task.title) << '\n';
    }
    out.close();
    std::error_code error;
    if (out) {
        std::filesystem::rename(temp, path, error);
        if (!error) return true;
    }
    std::filesystem::remove(temp, error);
    return false;
}

bool TaskManager::load(const std::string& path) {
    std::ifstream in(path);
    std::string line;
    if (!std::getline(in, line)) return false;
    std::istringstream header(line);
    int size;
    char extra;
    if (!(header >> size) || size < 0 || (header >> extra)) return false;

    // Заменяем список только после проверки всех записей.
    std::vector<Task> loaded;
    for (int i = 0; i < size; ++i) {
        if (!std::getline(in, line)) return false;
        std::istringstream row(line);
        int id, priority, status;
        std::string title;
        if (!(row >> id >> priority >> status >> std::ws) || row.peek() != '"'
            || !(row >> std::quoted(title)) || (row >> extra)
            || id != i + 1 || priority < 1 || priority > 3
            || status < 1 || status > 3 || !validTitle(title)) return false;
        loaded.push_back({id, title, static_cast<Priority>(priority), static_cast<Status>(status)});
    }
    if (std::getline(in, line) || !in.eof() || in.bad()) return false;
    tasks.swap(loaded);
    return true;
}
