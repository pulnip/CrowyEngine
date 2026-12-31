#pragma once

#include <functional>
#include <span>
#include <vector>

#include "CommandPort.hpp"
#include "FrameGraph.hpp"
#include "FrameHistory.hpp"
#include "FrameProfiler.hpp"
#include "Primitives.hpp"
#include "Semantics.hpp"

namespace Crowy
{
    struct FrameStats {
        FrameReport report;
        usize primitives = 0;
        u32 visiblePrimitives = 0;
        u64 triangles = 0;
        u32 draws = 0;
        usize runs = 0;
        usize pipelines = 0;
        // in list order
        std::vector<PassStats> passes;
    };

    class FrameStatsLog {
    public:
        using LastFrame = std::function<u64()>;

        // how far back read_stats can name a frame
        static constexpr usize Depth = 64;

    private:
        using History = FrameHistory<FrameStats, Depth>;

        History history;
        FrameStats recorded;

    public:
        FrameStatsLog() = default;
        ~FrameStatsLog() = default;
        CROWY_DECLARE_PINNED(FrameStatsLog)

        // before the frame records
        void Begin(u32 visiblePrimitives);
        // after it recorded
        void AddPasses(std::span<const PassStats> passes);
        void End(
            u64 frame,
            const FrameReport& report,
            usize primitives,
            usize pipelines
        );

        void RegisterVerbs(CommandPort& port, LastFrame lastFrame);

        const FrameStats& Recorded() const noexcept { return recorded; }
        // empty before frame 1 has ended
        const FrameStats& Last() const noexcept;

    private:
        // the history's entry for the frame stats.report.gpu times, if kept
        const FrameStats* gpuFrameOf(const FrameStats& stats) const noexcept;
    };
}
