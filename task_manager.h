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
};

class TaskManager {
public:
    int addTask(const std::string& title, Priority priority);
    bool changeStatus(int id, Status status);
    std::vector<Task> byPriority() const;
    std::vector<Task> byStatus(Status status) const;
    bool save(const std::string& path) const;
    bool load(const std::string& path);
    int count() const;

private:
    std::vector<Task> tasks;
};
