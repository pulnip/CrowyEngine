#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "Primitives.hpp"
#include "RHIDefinitions.hpp"
#include "RHIFWD.hpp"
#include "Semantics.hpp"

namespace Crowy
{
    inline constexpr u32 MaxFrameDumps = 64;

    enum class FrameDumpState : u8 { Pending, Written, Failed };

    struct FrameDumpOutcome {
        // the frame written is a later one when the frame asked for presented
        // nothing
        u64 requested = 0;
        u64 presented = 0;
        Str path;
        bool written = false;
    };

    class RHISwapchain {
    protected:
        // completion may be called from any thread
        struct FrameDumpJob {
            Str path;
            std::function<void(bool written)> completion;
        };

    private:
        using FrameDumpSignal = std::shared_ptr<std::atomic<FrameDumpState>>;

        struct FrameDumpRequest {
            u64 frame = 0;
            Str path;
        };

        struct FrameDumpInFlight {
            FrameDumpOutcome outcome;
            FrameDumpSignal state;
        };

        // as requested; the actual format may differ
        RHIPixelFormat format;

        std::vector<FrameDumpRequest> dumpRequests;
        std::vector<FrameDumpInFlight> dumpsInFlight;

    public:
        RHISwapchain(RHIPixelFormat format);
        // joins the dumps still being written
        virtual ~RHISwapchain();
        CROWY_DECLARE_PINNED(RHISwapchain)

        virtual bool AcquireNextImage() = 0;

        virtual void Resize(u32 newWidth, u32 newHeight) = 0;

        RHIPixelFormat GetFormat() const noexcept { return format; }
        virtual u32 GetWidth() const noexcept = 0;
        virtual u32 GetHeight() const noexcept = 0;

        virtual RHITexture& GetCurrentTexture() = 0;

        bool IsFrameDumpQueued(u64 frame, StrView path) const noexcept;
        // the caller checks IsFrameDumpQueued and MaxFrameDumps first
        void RequestFrameDump(Str path, u64 frame);
        // queued, or finished but not yet taken
        u32 PendingFrameDumps() const noexcept;
        // since the last call, oldest first
        std::vector<FrameDumpOutcome> TakeFrameDumpOutcomes();

    protected:
        // every request due at or before `frame`: one without a drawable
        // presents nothing
        std::optional<FrameDumpJob> TakeFrameDump(u64 frame);
    };
}
