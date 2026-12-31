#pragma once

#include <functional>
#include <span>

#include "CommandPort.hpp"
#include "FrameGraph.hpp"
#include "Primitives.hpp"
#include "RHIFWD.hpp"
#include "Semantics.hpp"
#include "TargetCapture.hpp"

namespace Crowy
{
    class FrameCaptures {
    public:
        using LastFrame = std::function<u64()>;

    private:
        RHIDevice& device;
        RHISwapchain& swapchain;
        const RAII<FrameGraph>& pipeline;
        LastFrame lastFrame;
        TargetCaptureQueue targets;
        TargetReadbacks due;
        u32 failures = 0;

    public:
        ~FrameCaptures() = default;
        CROWY_DECLARE_PINNED(FrameCaptures)

        FrameCaptures(
            RHIDevice& device,
            RHISwapchain& swapchain,
            const RAII<FrameGraph>& pipeline,
            LastFrame lastFrame
        );

        void RegisterVerbs(CommandPort& port);

        // one per target
        std::span<TargetReadback> TakeDue();
        // after the walker recorded what TakeDue gave it
        void HandOff();
        void Collect();

        usize Pending() const noexcept;
        u32 Failures() const noexcept { return failures; }

    private:
        // empty when it can
        Str refuseTarget(StrView name) const;
        // a path taken in either queue, or a frame taken in the one `target`
        // uses
        bool isQueued(u64 frame, StrView target, StrView path) const;
        // empty when every one can; an empty target is the back buffer
        Str refuse(
            StrView target,
            std::span<const u64> frames,
            std::span<const Str> paths
        ) const;
        void queue(
            StrView target,
            std::span<const u64> frames,
            std::span<const Str> paths
        );
    };
}
