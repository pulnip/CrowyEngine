#pragma once

#include <array>
#include <vector>

#include "Primitives.hpp"
#include "RHIDefinitions.hpp"
#include "RHIFWD.hpp"
#include "RHIFrameStats.hpp"

namespace Crowy
{
    class CommandListPool {
    private:
        RHIDevice& device;
        struct FrameSlot {
            std::vector<RHICommandListRAII> cmdLists;
            usize nextIndex = 0;
        };
        std::array<FrameSlot, FramesInFlight> slots;
        u64 frame = 0;

#if CROWY_FRAME_STATS
        RHIFrameStats frameStats;
#endif

    public:
        CommandListPool(RHIDevice&);
        ~CommandListPool();

        void BeginFrame(u64 frame);
        std::vector<RHICommandList*> ExtractRecorded();

        RHICommandList& Acquire();

#if CROWY_FRAME_STATS
        // valid after ExtractRecorded()
        const RHIFrameStats& GetFrameStats() const noexcept {
            return frameStats;
        }
#else
        const RHIFrameStats& GetFrameStats() const noexcept {
            static constexpr RHIFrameStats none;
            return none;
        }
#endif

    private:
        u32 currentIndex() const noexcept {
            return static_cast<u32>(frame % FramesInFlight);
        }
    };
}
