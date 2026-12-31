#pragma once

#include <span>
#include <vector>

#include <Metal/MTLComputeCommandEncoder.hpp>
#include <Metal/MTLRenderCommandEncoder.hpp>
#include <Metal/MTLSampler.hpp>

#include "MetalDefinitions.hpp"
#include "RHIDefinitions.hpp"
#include "RHIPipelineState.hpp"

namespace Crowy
{
    class MetalReservedSamplers;

    struct MetalSamplerBinding {
        NS::UInteger slot;
        // owned by MetalDevice's sampler table, which outlives every pipeline
        // state
        MTL::SamplerState* sampler;
    };

    struct MetalRasterState {
        MTL::CullMode cullMode = MTL::CullModeNone;
        MTL::Winding winding = MTL::WindingClockwise;
        MTL::TriangleFillMode fillMode = MTL::TriangleFillModeFill;
        float depthBias = 0.0f;
        float slopeScaledDepthBias = 0.0f;
        float depthBiasClamp = 0.0f;
        MTL::DepthClipMode depthClipMode = MTL::DepthClipModeClip;
    };

    class MetalGraphicsPipelineState final: public RHIGraphicsPipelineState {
    private:
        RefPtr<MTL::RenderPipelineState> pipeline;
        MetalRasterState rasterState{};
        // null without a depth attachment format
        RefPtr<MTL::DepthStencilState> depthStencilState;

        MTL::PrimitiveType topology =
            MTL::PrimitiveType::PrimitiveTypeTriangleStrip;

        std::vector<MetalSamplerBinding> vsSamplers;
        std::vector<MetalSamplerBinding> fsSamplers;

        // bit i = buffer index i
        u32 vsUsedBuffers = 0;
        u32 fsUsedBuffers = 0;

    public:
        MetalGraphicsPipelineState(
            MTL::Device&,
            MetalReservedSamplers&,
            const RHIGraphicsPipelineStateDesc&,
            StrView name = {}
        );

        ~MetalGraphicsPipelineState();

        auto GetNative() const noexcept { return pipeline.get(); }
        std::span<const MetalSamplerBinding> GetVSSamplers() const noexcept {
            return vsSamplers;
        }
        std::span<const MetalSamplerBinding> GetFSSamplers() const noexcept {
            return fsSamplers;
        }
        const MetalRasterState& GetRasterState() const noexcept {
            return rasterState;
        }
        auto GetDepthStencilState() const noexcept {
            return depthStencilState.get();
        }

        MTL::PrimitiveType GetTopology() const noexcept { return topology; }

        u32 GetVSUsedBufferMask() const noexcept { return vsUsedBuffers; }
        u32 GetFSUsedBufferMask() const noexcept { return fsUsedBuffers; }

    private:
        void createDepthStencilState(
            MTL::Device& device,
            const RHIDepthStencilState& desc
        );
    };

    class MetalComputePipelineState final: public RHIComputePipelineState {
    private:
        RefPtr<MTL::ComputePipelineState> pipeline;
        MTL::Size threadsPerThreadgroup = {0, 0, 0};

        std::vector<MetalSamplerBinding> samplers;

    public:
        MetalComputePipelineState(
            MTL::Device&,
            MetalReservedSamplers&,
            const RHIComputePipelineStateDesc&,
            StrView name = {}
        );

        ~MetalComputePipelineState();

        void Bind(MTL::ComputeCommandEncoder&);

        MTL::Size GetThreadsPerThreadgroup() const {
            return threadsPerThreadgroup;
        }
    };
}
