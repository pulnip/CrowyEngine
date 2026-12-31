#pragma once

#include <deque>
#include <span>

#include "Function.hpp"
#include "Primitives.hpp"
#include "RHIDefinitions.hpp"
#include "RHIFWD.hpp"

namespace Crowy
{
    void uploadGPUOnlyBuffer(
        RHICommandList& cmdList,
        UploadRing& ring,
        u64 align,
        RHIBuffer& buffer,
        const RHISubresourceData& sub
    );

    void uploadTexture(
        RHICommandList& cmdList,
        UploadRing& ring,
        u64 align,
        RHITexture& texture,
        std::span<const RHISubresourceData> subs,
        std::span<const RHISubresourceLayout> layouts,
        const u64 totalBytes
    );

    // an allocation stays readable until the batch it was submitted with
    // completes
    class UploadRing {
    public:
        struct Allocation {
            RHIBuffer& buffer;
            u64 offset;
            void* cpuPtr;
        };

        // a ring filled from one unsubmitted command list has no serial to wait
        // on, and would block forever
        using Flush = std::move_only_function<void()>;

    private:
        struct InFlight {
            u64 head;
            u64 tag;
        };
        RHIFence* fence = nullptr;
        RHIBufferRAII staging;
        Flush flush;
        u64 capacity = 0;
        u64 head = 0, tail = 0;
        std::deque<InFlight> inFlight;

#if CROWY_DEBUG_BUILD
        // stamps freed bytes, so a copy still reading a retired range shows
        bool poisonMode = false;
#endif

    public:
        UploadRing() = default;
        // a multiple of 512
        UploadRing(
            RHIFence& serialFence,
            RHIBufferRAII stagingBuffer,
            Flush flush = {}
        );

        Allocation Allocate(u64 size, u64 align);

        // call once the batch's serial is final
        void OnSubmit(u64 tag);

    private:
        void retireCompleted();

#if CROWY_DEBUG_BUILD
        void poisonRange(u64 from, u64 to);
#endif
    };
}
