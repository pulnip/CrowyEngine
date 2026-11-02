#include <string>
#include <thread>

#include <gtest/gtest.h>

#include "ConsoleLog.hpp"
#include "Log.hpp"

using namespace Crowy;

TEST(ConsoleLog, KeepsTheNewestLinesAndTheirCounts) {
    ConsoleLog log;
    for(usize i = 0; i < ConsoleLog::Capacity + 10; ++i) {
        log.Append(
            {.level = i < 10 ? LogLevel::Error : LogLevel::Info,
             .category = "Test",
             .text = std::to_string(i)}
        );
    }

    EXPECT_EQ(log.Lines().size(), ConsoleLog::Capacity);
    EXPECT_EQ(log.Lines().front().text, "10");
    EXPECT_EQ(log.Count(LogLevel::Error), 0u);
    EXPECT_EQ(log.Count(LogLevel::Info), ConsoleLog::Capacity);

    log.Clear();
    EXPECT_TRUE(log.Lines().empty());
    EXPECT_EQ(log.Count(LogLevel::Info), 0u);
}

TEST(ConsoleLog, AnAttachedLogHearsTheLogger) {
    const auto log = ConsoleLog::Attach();

    LOG_ERROR("ConsoleLogTest", "a {}", 1);
    EXPECT_TRUE(log->Lines().empty());
    log->Drain();

    ASSERT_EQ(log->Lines().size(), 1u);
    EXPECT_EQ(log->Lines().front().category, "ConsoleLogTest");
    EXPECT_EQ(log->Lines().front().text, "a 1");
    EXPECT_EQ(log->Count(LogLevel::Error), 1u);
}

TEST(ConsoleLog, ClearDropsTheLinesStillWaiting) {
    ConsoleLog log;
    log.Push({.level = LogLevel::Info, .category = "Test", .text = "a"});
    log.Clear();
    log.Drain();

    EXPECT_TRUE(log.Lines().empty());
    EXPECT_EQ(log.Count(LogLevel::Info), 0u);
}

TEST(ConsoleLog, AThreadMayPushWhileTheMainThreadDrains) {
    constexpr usize Total = ConsoleLog::Capacity * 3;
    ConsoleLog log;

    std::thread producer([&log] {
        for(usize i = 0; i < Total; ++i) {
            log.Push(
                {.level = i % 2 == 0 ? LogLevel::Info : LogLevel::Warn,
                 .category = "Test",
                 .text = std::to_string(i)}
            );
        }
    });
    u64 revision = 0;
    for(usize i = 0; i < 200; ++i) {
        log.Drain();
        EXPECT_LE(log.Lines().size(), ConsoleLog::Capacity);
        EXPECT_GE(log.Revision(), revision);
        revision = log.Revision();
    }
    producer.join();
    log.Drain();

    EXPECT_EQ(log.Lines().size(), ConsoleLog::Capacity);
    EXPECT_EQ(log.Lines().back().text, std::to_string(Total - 1));
    EXPECT_EQ(
        log.Count(LogLevel::Info) + log.Count(LogLevel::Warn),
        ConsoleLog::Capacity
    );
}
