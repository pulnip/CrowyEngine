#pragma once

#include <array>
#include <expected>
#include <memory>
#include <span>
#include <vector>

#include "IntMath.hpp"
#include "Primitives.hpp"
#include "RHICommandList.hpp"
#include "RHIDefinitions.hpp"
#include "RHIFWD.hpp"
#include "Semantics.hpp"
#include "Vertex.hpp"

namespace OffsetAllocator
{
    class Allocator;
}

namespace Crowy
{
    // nothing binds a view on the staging side, so it only has to be large
    // enough
    inline constexpr u64 GeometryStagingAlign = 16;
    // a slice of the device's transient ring, with room left for the rest of
    // the frame
    inline constexpr u64 GeometryStagingBudget = 24ull << 20;
    static_assert(GeometryStagingBudget < TransientStagingBytes);

    inline constexpr u64 geometryStagingBytes(
        usize vertexCount,
        usize indexCount
    ) {
        return nextMul<u64>(
                   vertexCount * sizeof(Vertex),
                   GeometryStagingAlign
               ) +
               nextMul<u64>(indexCount * sizeof(u32), GeometryStagingAlign);
    }

    // feeds RHIDrawIndexedArgs directly
    struct GeometryAllocation {
        u32 firstIndex = 0;
        u32 indexCount = 0;
        i32 baseVertex = 0;
        // only GeometryPool::Free reads these
        u32 vertexMetadata = 0;
        u32 indexMetadata = 0;
    };

    class GeometryPool {
    public:
        using AddResult = std::expected<GeometryAllocation, Str>;

    private:
        // held from Add until RecordUploads
        struct PendingUpload {
            std::vector<Vertex> vertices;
            std::vector<u32> indices;
            // in elements
            u32 vertexOffset = 0;
            u32 indexOffset = 0;
        };

        RHIDevice& device;
        RHIBufferRAII vertexBuffer, indexBuffer;
        RAII<OffsetAllocator::Allocator> vertexAllocator, indexAllocator;
        u32 vertexCapacity = 0, indexCapacity = 0;
        // between uploads
        RHIResourceUsage vertexRead = RHIResourceUsage::SampledVertex;
        u64 stagingBudget = GeometryStagingBudget;
        u64 vertexBufferID = 0;
        std::vector<PendingUpload> pendingUploads;
        u64 pendingStagingBytes = 0;
        // frees the device still holds, each reaching back into this pool
        u32 freesInFlight = 0;
        std::array<RHIBufferBarrier, 2> uploadReleases{};
        bool everRecorded = false;

    public:
        // capacities are element counts
        GeometryPool(
            RHIDevice&,
            u32 vertexCapacity,
            u32 indexCapacity,
            RHIResourceUsage vertexRead = RHIResourceUsage::SampledVertex,
            u64 stagingBudget = GeometryStagingBudget
        );
        ~GeometryPool();
        CROWY_DECLARE_PINNED(GeometryPool)

        // copies the data; refused when it fits neither the pool nor this
        // frame's staging budget
        [[nodiscard]] AddResult Add(
            std::span<const Vertex> vertices,
            std::span<const u32> indices
        );
        // the range comes back once the batch being recorded now has completed
        void Free(const GeometryAllocation&);

        // returns what each pass drawing from the pool must acquire this frame
        std::span<const RHIBufferBarrier> RecordUploads(RHICommandList&);

        RHIBuffer& GetVertexBuffer() { return *vertexBuffer; }
        RHIBuffer& GetIndexBuffer() { return *indexBuffer; }

        u64 GetVertexBufferID();

        u32 FreesInFlight() const noexcept { return freesInFlight; }

        void LogAllocationStats() const;
    };
}
