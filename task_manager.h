#pragma once

#include <string>
#include <vector>

enum class Priority { low = 1, medium, high };
enum class Status { planned = 1, active, done };

struct Task {
    int id;
    std::string title;
    Priority priority;
    Status status = Status::planned;
    std::string deadline;  // ГГГГ-ММ-ДД или пустая строка
};

// Стратегия задаёт только порядок сравнения. Сам алгоритм общий.
class TaskOrder {
public:
    virtual bool before(const Task& a, const Task& b) const = 0;
    virtual ~TaskOrder() = default;
};

class PriorityOrder final : public TaskOrder {
public:
    bool before(const Task& a, const Task& b) const override;
};

class DeadlineOrder final : public TaskOrder {
public:
    bool before(const Task& a, const Task& b) const override;
};

struct Statistics {
    int planned = 0;
    int active = 0;
    int done = 0;
    double completionPercent() const;
};

class TaskManager {
public:
    int addTask(const std::string& title, Priority priority, const std::string& deadline = "");
    bool editTask(int id, const std::string& title, Priority priority, const std::string& deadline);
    bool removeTask(int id);
    bool changeStatus(int id, Status status);
    const Task* find(int id) const;
    std::vector<Task> ordered(const TaskOrder& order) const;
    std::vector<Task> byPriority() const;
    std::vector<Task> byStatus(Status status) const;
    std::vector<Task> search(const std::string& query) const;
    Statistics statistics() const;
    bool save(const std::string& path) const;
    bool load(const std::string& path);
    int count() const;
    static bool validDeadline(const std::string& date);

private:
    std::vector<Task> tasks;
    int nextId = 1;
};
