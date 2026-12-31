#pragma once

#include <array>
#include <optional>

#include "Primitives.hpp"
#include "RHIDefinitions.hpp"

namespace Crowy
{
    // frame N is submitted only once frame N - FramesInFlight has completed, so
    // anything older than the ring is complete
    class RHIFrameTimeline {
    private:
        struct Entry {
            u64 frame = 0;
            u64 serial = 0;
        };

        std::array<Entry, FramesInFlight> entries{};
        u64 lastFrame = 0;

    public:
        void OnSubmit(u64 frame, u64 serial, u64 completedSerial);

        // none when the frame is already complete by the contract
        std::optional<u64> SerialOf(u64 frame) const;

        // 0 before any
        u64 CompletedFrame(u64 completedSerial) const;
    };
}
