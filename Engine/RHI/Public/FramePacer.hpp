#pragma once

#include <span>

#include "Primitives.hpp"
#include "RHIFWD.hpp"
#include "RHIFrameStats.hpp"
#include "Semantics.hpp"

namespace Crowy
{
    class FramePacer {
    private:
        RHIDevice& device;

        RHIFrameScopeRAII scope;
        // the one being recorded, or between frames the last one
        u64 frame = 0;

#if CROWY_FRAME_STATS
        f64 lastWaitSeconds = 0.0;
#endif

    public:
        FramePacer(RHIDevice&);
        ~FramePacer();
        CROWY_DECLARE_PINNED(FramePacer)

        // large when the GPU is the bottleneck, near zero when the CPU is
#if CROWY_FRAME_STATS
        f64 GetLastWaitTime() const noexcept { return lastWaitSeconds; }
#else
        constexpr f64 GetLastWaitTime() const noexcept { return 0.0; }
#endif

        // waits until frame N - FramesInFlight has completed; returns N,
        // counting from 1
        u64 BeginFrame();
        u64 CurrentFrame() const noexcept { return frame; }

        void EndFrame(std::span<RHICommandList*>, RHISwapchain& swapchain);

        void WaitForIdle();
    };
}
