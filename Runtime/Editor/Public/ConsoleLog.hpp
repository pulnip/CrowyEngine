#pragma once

#include <array>
#include <deque>
#include <memory>
#include <mutex>
#include <vector>

#include "LogDefinitions.hpp"
#include "Primitives.hpp"

namespace Crowy
{
    // The editor's bounded store of log lines; the Logger keeps its sink for
    // good, so the sink shares the store.
    class ConsoleLog {
    public:
        struct Line {
            LogLevel level = LogLevel::Info;
            Str category;
            Str text;
        };

        using LineList = std::deque<Line>;

        static constexpr usize Capacity = 4096;

    private:
        static constexpr usize LevelCount =
            EnumTraits<LogLevel>::entries.size();

        LineList lines;
        u64 revision = 0;
        std::array<usize, LevelCount> counts{};

        std::mutex incomingMutex;
        std::vector<Line> incoming;

    public:
        // adds the sink to the Logger, which has no lock: lines arrive on
        // the thread that logs and wait in a guarded queue for Drain
        [[nodiscard]] static std::shared_ptr<ConsoleLog> Attach();

        // any thread: the line joins the store at the next Drain
        void Push(Line line);
        // main thread: moves the pushed lines into the store
        void Drain();
        // main thread; lines pushed before it are dropped too
        void Clear();
        // main thread
        void Append(Line line);

        const LineList& Lines() const noexcept { return lines; }
        usize Count(LogLevel level) const noexcept;
        // moves whenever a line is added or the store is cleared
        u64 Revision() const noexcept { return revision; }
    };
}
