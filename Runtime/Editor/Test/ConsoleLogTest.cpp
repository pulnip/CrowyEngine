#include <string>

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

    ASSERT_EQ(log->Lines().size(), 1u);
    EXPECT_EQ(log->Lines().front().category, "ConsoleLogTest");
    EXPECT_EQ(log->Lines().front().text, "a 1");
    EXPECT_EQ(log->Count(LogLevel::Error), 1u);
}
