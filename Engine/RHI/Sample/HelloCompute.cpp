#include <array>
#include <print>

#include "RHIBuffer.hpp"
#include "RHICommandList.hpp"
#include "RHIDevice.hpp"
#include "RHIPipelineState.hpp"

namespace
{
    struct PushConstants {
        Crowy::u64 lhs;
        Crowy::u64 rhs;
        Crowy::u64 out;
    };
}

int main(void) {
    try {
        using namespace Crowy;

        auto device = createDevice();
        auto cmdList = device->CreateCommandList();

        constexpr size_t N = 1 << 20;
        std::vector<float> floats(N, 1.0f);
        RHIBufferCreateDesc desc{
            .size = sizeof(float) * N,
            .initialData = floats.data()
        };
        auto lhs = device->CreateBuffer(desc, "LHS");
        auto rhs = device->CreateBuffer(desc, "RHS");

        auto out = device->CreateBuffer(
            RHIBufferCreateDesc{.size = sizeof(float) * N, .shaderWrite = true},
            "OUT"
        );
        auto readback = device->CreateBuffer(
            RHIBufferCreateDesc{
                .size = sizeof(float) * N,
                .memory = RHIMemoryType::CPURead
            },
            "ReadBack"
        );

        auto addPipeline = device->CreatePipelineState(
            RHIComputePipelineStateDesc{
                .computeShader = {
                    .path = "Engine/RHI/Sample/HelloCompute.slang",
                    .entryPoint = "cs_main"
                }
            }
        );
        auto doublePipeline = device->CreatePipelineState(
            RHIComputePipelineStateDesc{
                .computeShader = {
                    .path = "Engine/RHI/Sample/HelloCompute.slang",
                    .entryPoint = "cs_double"
                }
            }
        );

        cmdList->Begin();

        const auto outEdge = makeBarrier(
            *out,
            RHIResourceUsage::StorageCompute,
            RHIResourceUsage::CopySrc
        );

        {
            const std::array acquires{makeBarrier(
                *out,
                RHIResourceUsage::Undefined,
                RHIResourceUsage::StorageCompute
            )};
            cmdList->BeginComputePass({}, acquires);

            const PushConstants pushConstants{
                .lhs = lhs->GetReadableID(sizeof(float)),
                .rhs = rhs->GetReadableID(sizeof(float)),
                .out = out->GetWritableID(sizeof(float))
            };

            cmdList->SetPipelineState(*addPipeline);
            cmdList->SetPushComputeConstants(pushConstants);
            cmdList->Dispatch({N, 1, 1});

            const std::array hazards{makeBarrier(
                *out,
                RHIResourceUsage::StorageCompute,
                RHIResourceUsage::StorageCompute
            )};
            cmdList->DispatchBarrier({}, hazards);

            cmdList->SetPipelineState(*doublePipeline);
            cmdList->SetPushComputeConstants(pushConstants);
            cmdList->Dispatch({N, 1, 1});

            const std::array releases{outEdge};
            cmdList->EndComputePass({}, releases);
        }

        {
            // readback-heap resources never transition
            const std::array acquires{outEdge};
            cmdList->BeginBlitPass({}, acquires);
            cmdList->Copy(*out, *readback, 0, 0, sizeof(float) * N);
            cmdList->EndBlitPass();
        }

        cmdList->Close();
        RHICommandList* cmdLists[] = {cmdList.get()};
        device->Submit(cmdLists, 1);

        device->WaitFrame(1);
        std::vector<float> result(N, 0.0f);
        readback->Download(result.data(), sizeof(float) * result.size());

        usize i = 0;
        for(; i < N; ++i) {
            if(std::abs(result[i] - 4.0f) > 1e-3) {
                std::println("wrong result: out[{}] = {}", i, result[i]);
                break;
            }
        }

        if(i != N) {
            return 1;
        }
        std::println("Succeed!");
    }
    catch(const std::exception& e) {
        std::println("Exception: {}", e.what());

        return 1;
    }

    return 0;
}
