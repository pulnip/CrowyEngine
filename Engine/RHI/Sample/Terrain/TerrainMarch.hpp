#pragma once

#include "RHICommandList.hpp"
#include "RHIFWD.hpp"
#include "Terrain.hpp"

namespace Crowy
{
    // Soup emits three unindexed vertices per triangle; Welded one indexed
    // vertex per crossing edge
    enum class TerrainMarchMode : u8 { Soup, Welded };

    struct TerrainMarchTargets {
        RHIResourceUsage vertices = RHIResourceUsage::SampledVertex;
        RHIResourceUsage counter = RHIResourceUsage::StorageCompute;
        RHIResourceUsage args = RHIResourceUsage::IndirectArgs;
        // Welded mode only
        RHIResourceUsage indices = RHIResourceUsage::IndexBuffer;
    };

    // the consuming pass acquires with these same values
    struct TerrainMarchEdges {
        RHIBufferBarrier vertices;
        RHIBufferBarrier counter;
        RHIBufferBarrier args;
        // Welded mode only
        RHIBufferBarrier indices;
    };

    class TerrainMarcher {
    private:
        u32 triangleCapacity;

        RHIComputePipelineStateRAII clearPSO, densityPSO;
        RHIComputePipelineStateRAII marchPSO, argsPSO;
        RHIComputePipelineStateRAII edgesPSO, indicesPSO, argsIndexedPSO;

        RHITextureRAII densityTexture;
        RHIBufferRAII vertexBuffer;
        RHIBufferRAII counterBuffer;
        RHIBufferRAII triTableBuffer;
        RHIBufferRAII argsBuffer;
        RHIBufferRAII edgeVertexBuffer;
        RHIBufferRAII indexBuffer;
        RHIBufferRAII argsIndexedBuffer;

        // where the previous submission left each resource
        RHIResourceUsage densityResting = RHIResourceUsage::Undefined;
        RHIResourceUsage vertexResting = RHIResourceUsage::Undefined;
        RHIResourceUsage counterResting = RHIResourceUsage::Undefined;
        RHIResourceUsage argsResting = RHIResourceUsage::Undefined;
        RHIResourceUsage argsIndexedResting = RHIResourceUsage::Undefined;
        RHIResourceUsage indexResting = RHIResourceUsage::Undefined;
        RHIResourceUsage edgeVertexResting = RHIResourceUsage::Undefined;

    public:
        TerrainMarcher(RHIDevice&, u32 triangleCapacity);
        ~TerrainMarcher();

        u32 TriangleCapacity() const noexcept { return triangleCapacity; }
        u32 VertexCapacity() const noexcept { return triangleCapacity * 3; }

        RHIBuffer& Vertices() noexcept { return *vertexBuffer; }
        RHIBuffer& Counter() noexcept { return *counterBuffer; }
        RHIBuffer& Indices() noexcept { return *indexBuffer; }

        RHIBuffer& Args(TerrainMarchMode mode) noexcept {
            return mode == TerrainMarchMode::Soup ? *argsBuffer
                                                  : *argsIndexedBuffer;
        }

        TerrainMarchEdges Record(
            RHICommandList&,
            const TerrainParams&,
            TerrainMarchMode = TerrainMarchMode::Soup,
            TerrainMarchTargets = {}
        );
    };

    // mirrors the four slots cs_clear sets in TerrainMarch.slang
    struct TerrainMarchCounter {
        // runs past capacity once it overflows
        u32 triangleCount = 0;
        u32 overflowed = 0;
        // the soup is contiguous below it; all ones while nothing was dropped
        u32 firstDropped = 0;
        // Welded mode only
        u32 vertexCount = 0;

        u32 DrawableTriangles() const noexcept {
            return triangleCount < firstDropped ? triangleCount : firstDropped;
        }
    };
    static_assert(sizeof(TerrainMarchCounter) == 16);
}
