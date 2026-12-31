#include "FieldPass.hpp"

#include <algorithm>
#include <utility>

#include "Assert.hpp"
#include "RHIBuffer.hpp"
#include "RHIDevice.hpp"

namespace Crowy
{
    namespace
    {
        struct ClearPush {
            u64 words = 0;
            u32 count = 0;
            u32 stride = 0;
        };
        static_assert(sizeof(ClearPush) == 16);
    }

    FieldKernels::~FieldKernels() = default;

    FieldKernels::FieldKernels(RHIDevice& device)
        : clear(
              device,
              RHIShaderDesc{
                  .path = "Engine/Effects/Shader/FieldClear.slang",
                  .entryPoint = "cs_clear"
              }
          ) {}

    FieldPass::~FieldPass() {
        CROWY_ASSERT(!open, "a field pass ends before it is destroyed");
    }

    FieldPass::FieldPass(RHICommandList& cmdList, FieldKernels& kernels)
        : cmdList(cmdList), kernels(kernels) {}

    void FieldPass::Begin(FieldBuffers fields) {
        CROWY_ASSERT(!open, "a field pass ends before it begins again");

        this->fields.assign(fields.begin(), fields.end());
        pending.assign(this->fields.size(), false);
        scratch.clear();
        for(const auto* field: this->fields)
            scratch.push_back(field->AcquireForWrite());
        cmdList.BeginComputePass({}, scratch);
        open = true;
    }

    void FieldPass::Clear(FieldIndex field) {
        auto& cleared = at(field);
        const auto words = cleared.Bytes() / 4;
        const ClearPush push{
            .words = cleared.Buffer().GetWritableID(4u),
            .count = words,
            .stride = std::min(words, MaxDispatchThreads)
        };
        const FieldIndex touches[] = {field};
        dispatch(
            kernels.Clear(),
            &push,
            sizeof(push),
            Size3D{push.stride, 1, 1},
            touches
        );
    }

    std::span<const RHIBufferBarrier> FieldPass::End() {
        CROWY_ASSERT(open, "a field pass begins before it ends");

        releases.clear();
        for(auto* field: fields)
            releases.push_back(field->Release());
        cmdList.EndComputePass({}, releases);
        open = false;

        return releases;
    }

    void FieldPass::dispatch(
        ComputeKernel& kernel,
        const void* push,
        u32 size,
        Size3D threads,
        FieldIndices touches
    ) {
        CROWY_ASSERT(open, "a dispatch runs inside its field pass");

        scratch.clear();
        for(usize t = 0; t < touches.size(); ++t) {
            CROWY_ASSERT(
                std::ranges::find(touches.first(t), touches[t]) ==
                    touches.first(t).end(),
                "a dispatch names each field it touches once"
            );
            auto& field = at(touches[t]);
            if(pending[std::to_underlying(touches[t])]) {
                scratch.push_back(makeBarrier(
                    field.Buffer(),
                    RHIResourceUsage::StorageCompute,
                    RHIResourceUsage::StorageCompute
                ));
            }
        }
        if(!scratch.empty())
            cmdList.DispatchBarrier({}, scratch);
        for(const auto field: touches)
            pending[std::to_underlying(field)] = true;

        cmdList.SetPipelineState(kernel.Pipeline());
        cmdList.SetPushComputeConstants(push, size);
        cmdList.Dispatch(threads);
    }

    FieldBuffer& FieldPass::at(FieldIndex field) const {
        const auto index = std::to_underlying(field);
        CROWY_ASSERT(
            index < fields.size(),
            "a dispatch touches its pass's fields"
        );

        return *fields[index];
    }
}
