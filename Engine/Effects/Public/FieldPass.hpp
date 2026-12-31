#pragma once

#include <span>
#include <vector>

#include "ComputeKernel.hpp"
#include "Cost.hpp"
#include "EffectConstants.h"
#include "FieldBuffer.hpp"
#include "Primitives.hpp"
#include "RHICommandList.hpp"
#include "RHIFWD.hpp"
#include "Semantics.hpp"

namespace Crowy
{
    using FieldBuffers = std::span<FieldBuffer* const>;
    // where a field sits in the list its pass began with
    enum class FieldIndex : u32 {};
    using FieldIndices = std::span<const FieldIndex>;

    // D3D12 dispatches at most 65535 groups in one dimension
    inline constexpr u32 MaxDispatchThreads = 65535u * CROWY_EFFECT_GROUP_WIDTH;

    class FieldKernels {
    private:
        ComputeKernel clear;

    public:
        ~FieldKernels();
        CROWY_DECLARE_PINNED(FieldKernels)

        explicit FieldKernels(RHIDevice& device);

        ComputeKernel& Clear() noexcept { return clear; }
    };

    class FieldPass {
    private:
        using Fields = std::vector<FieldBuffer*>;
        using Barriers = std::vector<RHIBufferBarrier>;
        using Flags = std::vector<bool>;

    private:
        RHICommandList& cmdList;
        FieldKernels& kernels;
        Fields fields;
        Flags pending;
        Barriers scratch;
        Barriers releases;
        bool open = false;

    public:
        ~FieldPass();
        CROWY_DECLARE_PINNED(FieldPass)

        FieldPass(RHICommandList& cmdList, FieldKernels& kernels);

        // every field is written in the pass
        void Begin(FieldBuffers fields) LINEAR;
        void Clear(FieldIndex field);
        // `touches`: the fields of this pass the kernel reads or writes
        template<typename Push>
        void Dispatch(
            ComputeKernel& kernel,
            const Push& push,
            Size3D threads,
            FieldIndices touches
        ) LINEAR_IN(touches) {
            dispatch(kernel, &push, sizeof(Push), threads, touches);
        }
        // what the readers acquire
        std::span<const RHIBufferBarrier> End() LINEAR_IN(fields);

    private:
        void dispatch(
            ComputeKernel& kernel,
            const void* push,
            u32 size,
            Size3D threads,
            FieldIndices touches
        ) LINEAR_IN(touches);
        FieldBuffer& at(FieldIndex field) const;
    };
}
