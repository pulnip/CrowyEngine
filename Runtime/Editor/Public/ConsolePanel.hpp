#pragma once

#include <vector>

#include "ConsoleLog.hpp"
#include "LogDefinitions.hpp"
#include "Primitives.hpp"

namespace Crowy
{
    // The "Console" window: a ConsoleLog's lines at or above a minimum level,
    // following new ones unless the reader scrolled up.
    class ConsolePanel {
    private:
        LogLevel minimum = LogLevel::Trace;
        std::vector<u32> shown;
        u64 shownRevision = 0;
        LogLevel shownMinimum = LogLevel::Trace;
        bool shownBuilt = false;
        bool follows = true;

    public:
        void Draw(ConsoleLog& log);

        LogLevel Minimum() const noexcept { return minimum; }
        void SetMinimum(LogLevel level) noexcept { minimum = level; }

    private:
        void rebuild(const ConsoleLog& log);
    };
}
