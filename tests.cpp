#include "task_manager.h"
#include <gtest/gtest.h>

TEST(TaskManagerTest, NewTaskStartsPlanned) {
    TaskManager manager;
    int id = manager.addTask("Report", Priority::medium);
    auto tasks = manager.byPriority();
    ASSERT_EQ(tasks.size(), 1u);
    EXPECT_EQ(tasks[0].id, id);
    EXPECT_EQ(tasks[0].title, "Report");
    EXPECT_EQ(tasks[0].priority, Priority::medium);
    EXPECT_EQ(tasks[0].status, Status::planned);
}

TEST(TaskManagerTest, HigherPriorityFirstAndTiesKeepTheirOrder) {
    TaskManager manager;
    int low = manager.addTask("Notes", Priority::low);
    int first = manager.addTask("Code", Priority::high);
    int second = manager.addTask("Demo", Priority::high);
    auto tasks = manager.byPriority();
    ASSERT_EQ(tasks.size(), 3u);
    EXPECT_EQ(tasks[0].id, first);
    EXPECT_EQ(tasks[1].id, second);
    EXPECT_EQ(tasks[2].id, low);
}

TEST(TaskManagerTest, ChangesOnlyTheTaskWithTheSelectedId) {
    TaskManager manager;
    manager.addTask("Notes", Priority::low);
    int id = manager.addTask("Demo", Priority::high);
    ASSERT_TRUE(manager.changeStatus(id, Status::active));
    EXPECT_FALSE(manager.changeStatus(99, Status::done));
    auto tasks = manager.byPriority();
    ASSERT_EQ(tasks.size(), 2u);
    EXPECT_EQ(tasks[0].id, id);
    EXPECT_EQ(tasks[0].status, Status::active);
    EXPECT_EQ(tasks[1].status, Status::planned);
}

#include <filesystem>
#include <fstream>
#include <chrono>

TEST(TaskManagerTest, FilterPreservesOrderAndAllTasks) {
    TaskManager m;
    m.addTask("A", Priority::low);
    m.addTask("B", Priority::high);
    m.addTask("C", Priority::medium);
    m.changeStatus(3, Status::done);
    auto result = m.byStatus(Status::planned);
    ASSERT_EQ(result.size(), 2u);
    EXPECT_EQ(result[0].id, 2);
    EXPECT_EQ(result[1].id, 1);
    EXPECT_TRUE(m.byStatus(Status::active).empty());
    EXPECT_EQ(m.count(), 3);
}

TEST(TaskManagerTest, RejectsInvalidInput) {
    TaskManager m;
    EXPECT_EQ(m.addTask(" \t", Priority::low), 0);
    EXPECT_EQ(m.addTask("A", static_cast<Priority>(4)), 0);
    EXPECT_EQ(m.addTask("B", Priority::medium), 1);
    EXPECT_FALSE(m.changeStatus(1, static_cast<Status>(0)));
    EXPECT_EQ(m.count(), 1);
}

class FileTest : public testing::Test {
protected:
    std::string path = "test_" + std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count()) + ".txt";
    void TearDown() override { std::filesystem::remove(path); }
};

TEST_F(FileTest, RoundTrip) {
    TaskManager m, restored;
    ASSERT_TRUE(m.save(path));
    ASSERT_TRUE(restored.load(path));
    EXPECT_EQ(restored.count(), 0);
    std::string title = R"(Проверить "отчёт" в D:\work)";
    m.addTask(title, Priority::medium);
    m.addTask("Demo", Priority::high);
    m.changeStatus(1, Status::done);
    ASSERT_TRUE(m.save(path));
    ASSERT_TRUE(restored.load(path));
    auto tasks = restored.byPriority();
    ASSERT_EQ(tasks.size(), 2u);
    EXPECT_EQ(tasks[1].title, title);
    EXPECT_EQ(tasks[1].priority, Priority::medium);
    EXPECT_EQ(tasks[1].status, Status::done);
    EXPECT_EQ(tasks[1].id, 1);
    EXPECT_EQ(restored.addTask("Next", Priority::low), 3);
}

TEST_F(FileTest, BadFileLeavesTasksIntact) {
    TaskManager m;
    m.addTask("Original", Priority::high);
    for (auto data : {"", "2\n1 1 1 \"A\"\n", "1\n2 1 1 \"A\"", "1\n1 9 2 \"A\"",
                      "1\n1 1 4 \"A\"", "1\n1 1 1 \" \"", "0\nextra"}) {
        std::ofstream(path) << data;
        EXPECT_FALSE(m.load(path));
        ASSERT_EQ(m.count(), 1);
        auto tasks = m.byPriority();
        EXPECT_EQ(tasks.front().title, "Original");
    }
}
