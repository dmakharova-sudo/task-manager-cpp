#include "task_manager.h"
#include <algorithm>
#include <climits>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace {
bool validTitle(const std::string& title) {
    return title.find_first_not_of(" \t\r\n\v\f") != std::string::npos
        && title.find_first_of("\r\n") == std::string::npos;
}

bool validFields(const std::string& title, Priority p, const std::string& date) {
    return validTitle(title) && p >= Priority::low && p <= Priority::high
        && TaskManager::validDeadline(date);
}

bool readQuoted(std::istream& row, std::string& value) {
    row >> std::ws;
    return row.peek() == '"' && (row >> std::quoted(value));
}
}

bool TaskManager::validDeadline(const std::string& date) {
    if (date.empty()) return true;
    if (date.size() != 10 || date[4] != '-' || date[7] != '-') return false;
    for (int i = 0; i < 10; ++i) {
        if (i != 4 && i != 7 && (date[i] < '0' || date[i] > '9')) return false;
    }
    const int year = std::stoi(date.substr(0, 4));
    const int month = std::stoi(date.substr(5, 2));
    const int day = std::stoi(date.substr(8, 2));
    if (!year || month < 1 || month > 12) return false;
    const int days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    return day >= 1 && day <= days[month - 1] + (month == 2 && leap);
}

int TaskManager::addTask(const std::string& title, Priority priority, const std::string& deadline) {
    if (!validFields(title, priority, deadline) || nextId == INT_MAX) return 0;
    tasks.push_back({nextId, title, priority, Status::planned, deadline});
    return nextId++;
}

const Task* TaskManager::find(int id) const {
    for (const Task& task : tasks)
        if (task.id == id) return &task;
    return nullptr;
}

bool TaskManager::editTask(int id, const std::string& title, Priority priority,
                           const std::string& deadline) {
    if (!validFields(title, priority, deadline)) return false;
    for (Task& task : tasks) {
        if (task.id == id) {
            task = {id, title, priority, task.status, deadline};
            return true;
        }
    }
    return false;
}

bool TaskManager::removeTask(int id) {
    auto it = std::find_if(tasks.begin(), tasks.end(),
                           [id](const Task& task) { return task.id == id; });
    if (it == tasks.end()) return false;
    tasks.erase(it);
    return true;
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

bool PriorityOrder::before(const Task& a, const Task& b) const {
    return a.priority > b.priority;
}

bool DeadlineOrder::before(const Task& a, const Task& b) const {
    if (a.deadline.empty() != b.deadline.empty()) return !a.deadline.empty();
    if (a.deadline != b.deadline) return a.deadline < b.deadline;
    return a.priority > b.priority;
}

std::vector<Task> TaskManager::ordered(const TaskOrder& order) const {
    auto result = tasks;
    std::stable_sort(result.begin(), result.end(), [&order](const Task& a, const Task& b) {
        return order.before(a, b);
    });
    return result;
}

std::vector<Task> TaskManager::byPriority() const {
    return ordered(PriorityOrder{});
}

std::vector<Task> TaskManager::byStatus(Status status) const {
    auto result = byPriority();
    result.erase(std::remove_if(result.begin(), result.end(),
        [status](const Task& task) { return task.status != status; }), result.end());
    return result;
}

std::vector<Task> TaskManager::search(const std::string& query) const {
    if (!validTitle(query)) return {};
    auto result = byPriority();
    result.erase(std::remove_if(result.begin(), result.end(), [&query](const Task& t) {
        return t.title.find(query) == std::string::npos;
    }), result.end());
    return result;
}

int TaskManager::count() const {
    return static_cast<int>(tasks.size());
}

Statistics TaskManager::statistics() const {
    Statistics result;
    for (const Task& t : tasks) {
        switch (t.status) {
            case Status::planned: ++result.planned; break;
            case Status::active: ++result.active; break;
            case Status::done: ++result.done; break;
        }
    }
    return result;
}

double Statistics::completionPercent() const {
    const int total = planned + active + done;
    return total ? 100.0 * done / total : 0.0;
}

bool TaskManager::save(const std::string& path) const {
    const auto temp = path + ".tmp";
    std::error_code error;
    if (std::filesystem::exists(temp, error) || error) return false;
    std::ofstream out(temp);
    if (!out) return false;
    out << "TASKS2 " << count() << ' ' << nextId << '\n';
    for (const Task& task : tasks) {
        out << task.id << ' ' << static_cast<int>(task.priority) << ' '
            << static_cast<int>(task.status) << ' ' << std::quoted(task.title)
            << ' ' << std::quoted(task.deadline) << '\n';
    }
    out.close();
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
    int size, next;
    char extra;
    // Старый формат: только число записей, номера от 1 до size.
    const bool legacy = line.rfind("TASKS2 ", 0) != 0;
    if (legacy) {
        if (!(header >> size) || size < 0 || size == INT_MAX) return false;
        next = size + 1;
    } else {
        std::string version;
        if (!(header >> version >> size >> next) || size < 0 || next <= size) return false;
    }
    if (header >> extra) return false;

    std::vector<Task> loaded;
    for (int i = 0; i < size; ++i) {
        if (!std::getline(in, line)) return false;
        std::istringstream row(line);
        int id, priority, status;
        std::string title, date;
        if (!(row >> id >> priority >> status) || !readQuoted(row, title)
            || (!legacy && !readQuoted(row, date)) || (row >> extra)) return false;
        if (id <= 0 || id >= next || (!loaded.empty() && id <= loaded.back().id)
            || (legacy && id != i + 1) || status < 1 || status > 3
            || !validFields(title, static_cast<Priority>(priority), date)) return false;
        loaded.push_back({id, title, static_cast<Priority>(priority),
                          static_cast<Status>(status), date});
    }
    if (std::getline(in, line) || !in.eof() || in.bad()) return false;
    tasks.swap(loaded);
    nextId = next;
    return true;
}
