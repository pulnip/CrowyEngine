#include "ConsoleLog.hpp"

#include <utility>

#include "Log.hpp"
#include "Sink.hpp"

namespace Crowy
{
    namespace
    {
        class ConsoleLogSink: public Sink {
        private:
            std::shared_ptr<ConsoleLog> log;

        public:
            explicit ConsoleLogSink(std::shared_ptr<ConsoleLog> log)
                : log(std::move(log)) {}

            void Write(const LogMessage& message) override {
                log->Push(
                    ConsoleLog::Line{
                        .level = message.level,
                        .category = message.category,
                        .text = message.text
                    }
                );
            }
        };
    }

    std::shared_ptr<ConsoleLog> ConsoleLog::Attach() {
        auto log = std::make_shared<ConsoleLog>();
        AddSink(std::make_unique<ConsoleLogSink>(log));

        return log;
    }

    void ConsoleLog::Push(Line line) {
        const std::lock_guard guard(incomingMutex);
        incoming.push_back(std::move(line));
    }

    void ConsoleLog::Drain() {
        std::vector<Line> pending;
        {
            const std::lock_guard guard(incomingMutex);
            pending.swap(incoming);
        }
        for(auto& line: pending)
            Append(std::move(line));
    }

    void ConsoleLog::Append(Line line) {
        if(lines.size() == Capacity) {
            --counts[static_cast<usize>(lines.front().level)];
            lines.pop_front();
        }

        ++counts[static_cast<usize>(line.level)];
        lines.push_back(std::move(line));
        ++revision;
    }

    void ConsoleLog::Clear() {
        {
            const std::lock_guard guard(incomingMutex);
            incoming.clear();
        }
        lines.clear();
        counts.fill(0);
        ++revision;
    }

    usize ConsoleLog::Count(LogLevel level) const noexcept {
        return counts[static_cast<usize>(level)];
    }
}
