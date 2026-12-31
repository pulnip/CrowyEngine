#pragma once

#include <array>
#include <chrono>
#include <optional>
#include <vector>

#include "EnumUtil.hpp"
#include "Primitives.hpp"
#include "RHIFWD.hpp"
#include "RHIFrameStats.hpp"
#include "RuntimeConfig.hpp"
#include "Semantics.hpp"

namespace Crowy
{
    enum class FrameSection {
        Events,
        Update,
        FenceWait,
        Acquire,
        Record,
        Submit,
        Frame,
        Unknown
    };
    constexpr auto NUM_FRAME_SECTION =
        static_cast<usize>(FrameSection::Unknown);

    // clang-format off
    CROWY_ENUM_BEGIN(FrameSection)
        CROWY_ENUM_VALUE(Events)
        CROWY_ENUM_VALUE(Update)
        CROWY_ENUM_VALUE(FenceWait)
        CROWY_ENUM_VALUE(Acquire)
        CROWY_ENUM_VALUE(Record)
        CROWY_ENUM_VALUE(Submit)
        CROWY_ENUM_VALUE(Frame)
        CROWY_ENUM_VALUE(Unknown)
    CROWY_ENUM_END()
    // clang-format on

    static_assert(
        EnumTraits<FrameSection>::entries.size() == NUM_FRAME_SECTION + 1
    );

    Str ToString(FrameSection);

    // the GPU runs behind: `frame` is earlier than the one whose report has
    // this
    struct GPUFrameTime {
        u64 frame = 0;
        f64 seconds = 0.0;
    };

    struct FrameReport {
        // counted from 1
        u64 frame = 0;
        std::array<f64, NUM_FRAME_SECTION> seconds{};
        RHIFrameStats rhi;
        std::optional<GPUFrameTime> gpu;
    };

#if CROWY_FRAME_STATS
    class FrameProfiler {
    private:
        using Clock = std::chrono::steady_clock;

        const RHIDevice& device;
        BenchmarkConfig config;
        Str title;
        u32 width = 0, height = 0;
        bool vsync = true;

        std::vector<FrameReport> records;

        FrameReport current;
        Clock::time_point frameStart;

        u64 gpuPending = 1;
        std::optional<GPUFrameTime> newestGPU;

    public:
        FrameProfiler(const RuntimeConfig&, const RHIDevice&);
        ~FrameProfiler() = default;
        CROWY_DECLARE_PINNED(FrameProfiler)

        class Scope {
        private:
            FrameProfiler& owner;
            FrameSection section;
            Clock::time_point start;

        public:
            Scope(FrameProfiler& owner, FrameSection section) noexcept
                : owner(owner), section(section), start(Clock::now()) {}
            ~Scope() noexcept {
                owner.Accumulate(
                    section,
                    std::chrono::duration<f64>(Clock::now() - start).count()
                );
            }
            CROWY_DECLARE_PINNED(Scope)
        };

        void BeginFrame(u64 frame, f64 fenceWaitSeconds) noexcept;
        const FrameReport& EndFrame(const RHIFrameStats&) noexcept;
        // after the loop's last WaitForIdle
        void CollectGPUTimes() noexcept;

        bool ShouldStop() const noexcept;

        void WriteReport() const;

    private:
        void Accumulate(FrameSection, f64 seconds) noexcept;
        void readGPUTimesThrough(u64 last) noexcept;

        bool IsMeasuring() const noexcept {
            return config.enabled && current.frame > config.warmupFrames;
        }
    };
#else
    class FrameProfiler {
    public:
        class Scope {
        public:
            constexpr Scope(FrameProfiler&, FrameSection) noexcept {}
        };

        constexpr FrameProfiler(
            const RuntimeConfig&,
            const RHIDevice&
        ) noexcept {}

        constexpr void BeginFrame(u64, f64) noexcept {}
        const FrameReport& EndFrame(const RHIFrameStats&) noexcept {
            static constexpr FrameReport none;
            return none;
        }
        constexpr void CollectGPUTimes() noexcept {}
        constexpr bool ShouldStop() const noexcept { return false; }
        constexpr void WriteReport() const noexcept {}
    };
#endif
}
