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

TEST(TaskManagerTest, CalendarDates) {
    for (auto d : {"", "2000-02-29", "2024-02-29", "2026-12-31"})
        EXPECT_TRUE(TaskManager::validDeadline(d));
    for (auto d : {"1900-02-29", "2026-02-29", "2026-04-31", "2026-1-01",
                   "0000-01-01", "2026-00-05", "2026-12-00", "2026-12-aa"})
        EXPECT_FALSE(TaskManager::validDeadline(d));
}

TEST(TaskManagerTest, StrategyUsesDatesThenPriorityAndKeepsTies) {
    TaskManager m;
    m.addTask("A", Priority::high);
    m.addTask("B", Priority::low, "2026-12-20");
    m.addTask("C", Priority::high, "2026-12-20");
    m.addTask("D", Priority::low, "2026-12-19");
    m.addTask("E", Priority::high, "2026-12-20");
    const auto sorted = m.ordered(DeadlineOrder{});
    ASSERT_EQ(sorted.size(), 5u);
    std::vector<int> ids;
    for (const Task& t : sorted) ids.push_back(t.id);
    EXPECT_EQ(ids, (std::vector<int>{4,3,5,2,1}));
    auto normal = m.byPriority();
    EXPECT_EQ(normal.front().id, 1);
}

TEST(TaskManagerTest, EditRetainsIdAndStatus) {
    TaskManager m;
    EXPECT_EQ(m.addTask("A", Priority::high, "2001-02-29"), 0);
    int id = m.addTask("A", Priority::medium);
    ASSERT_TRUE(m.changeStatus(id, Status::done));
    ASSERT_TRUE(m.editTask(id, "B", Priority::high, "2028-02-29"));
    EXPECT_FALSE(m.editTask(id, "", Priority::low, ""));
    EXPECT_FALSE(m.editTask(id, "X", Priority::low, "2027-02-29"));
    ASSERT_NE(m.find(id), nullptr);
    EXPECT_EQ(m.find(id)->status, Status::done);
    EXPECT_EQ(m.find(id)->priority, Priority::high);
    EXPECT_EQ(m.find(id)->title, "B");
    EXPECT_EQ(m.find(id)->deadline, "2028-02-29");
}

TEST(TaskManagerTest, SearchBySubstring) {
    TaskManager m;
    m.addTask("Сдать отчёт", Priority::low);
    m.addTask("Проверить отчёт", Priority::high);
    auto hits = m.search("отчёт");
    ASSERT_EQ(hits.size(), 2u);
    EXPECT_EQ(hits[0].id, 2);
    EXPECT_TRUE(m.search("Отчёт").empty());
    EXPECT_TRUE(m.search(" ").empty());
}

TEST(TaskManagerTest, StatisticsAfterChanges) {
    TaskManager m;
    EXPECT_DOUBLE_EQ(m.statistics().completionPercent(), 0.0);
    for (int i = 0; i < 3; ++i) m.addTask("T", Priority::medium);
    m.changeStatus(1, Status::done);
    m.changeStatus(2, Status::active);
    auto s = m.statistics();
    EXPECT_EQ(s.done, 1);
    EXPECT_EQ(s.planned, 1);
    EXPECT_EQ(s.active, 1);
    EXPECT_NEAR(s.completionPercent(), 33.3333, 0.001);
    m.removeTask(3);
    EXPECT_DOUBLE_EQ(m.statistics().completionPercent(), 50.0);
}

TEST_F(FileTest, RemovedIdsNeverReused) {
    TaskManager m, restored;
    m.addTask("A", Priority::medium);
    m.addTask("B", Priority::low, "2027-01-31");
    m.addTask("C", Priority::low);
    EXPECT_TRUE(m.removeTask(1));
    EXPECT_FALSE(m.removeTask(1));
    EXPECT_TRUE(m.removeTask(3));
    ASSERT_TRUE(m.save(path));
    ASSERT_TRUE(restored.load(path));
    ASSERT_NE(restored.find(2), nullptr);
    EXPECT_EQ(restored.find(2)->deadline, "2027-01-31");
    EXPECT_EQ(restored.addTask("D", Priority::medium), 4);
}

TEST_F(FileTest, EmptyListKeepsCounter) {
    TaskManager m, restored;
    m.addTask("A", Priority::medium);
    m.removeTask(1);
    ASSERT_TRUE(m.save(path));
    ASSERT_TRUE(restored.load(path));
    EXPECT_EQ(restored.addTask("B", Priority::medium), 2);
}

TEST_F(FileTest, LegacyDataMigration) {
    std::ofstream(path) << "1\n1 2 3 \"Мой отчёт\"\n";
    TaskManager m;
    ASSERT_TRUE(m.load(path));
    ASSERT_NE(m.find(1), nullptr);
    EXPECT_TRUE(m.find(1)->deadline.empty());
    EXPECT_EQ(m.find(1)->status, Status::done);
    EXPECT_EQ(m.addTask("B", Priority::medium), 2);
    ASSERT_TRUE(m.save(path));
    std::string header;
    std::ifstream in(path);
    std::getline(in, header);
    EXPECT_EQ(header, "TASKS2 2 3");
}

TEST_F(FileTest, DamagedNewFormat) {
    TaskManager m;
    m.addTask("A", Priority::low);
    for (auto bad : {"TASKS2 1 1\n1 2 1 \"A\" \"\"",
                     "TASKS2 2 4\n1 2 1 \"A\" \"\"\n1 2 1 \"B\" \"\"",
                     "TASKS2 1 4\n1 2 1 \"A\" \"2001-02-29\"",
                     "TASKS2 1 4\n1 2 1 \"A\""}) {
        std::ofstream(path) << bad;
        EXPECT_FALSE(m.load(path));
        EXPECT_EQ(m.count(), 1);
    }
    EXPECT_EQ(m.addTask("B", Priority::low), 2);
}

TEST_F(FileTest, BlockedTemporaryFile) {
    TaskManager m, restored;
    m.addTask("A", Priority::low);
    ASSERT_TRUE(m.save(path));
    std::ofstream(path + ".tmp") << "busy";
    m.removeTask(1);
    EXPECT_FALSE(m.save(path));
    std::filesystem::remove(path + ".tmp");
    ASSERT_TRUE(restored.load(path));
    EXPECT_EQ(restored.count(), 1);
}
