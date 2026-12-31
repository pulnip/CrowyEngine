#pragma once

#include <unordered_map>

#include "DX12Definitions.hpp"
#include "Primitives.hpp"
#include "RHIDefinitions.hpp"
#include "Semantics.hpp"

namespace Crowy
{
    // Borrowed: DX12Allocator owns the resource until Free.
    struct DX12Allocation {
        Buffer* resource = nullptr;
    };

    class DX12Allocator {
    private:
        Device& device;
        const DX12Capabilities& capabilities;
        std::unordered_map<Buffer*, RefPtr<Buffer>> live;

    public:
        DX12Allocator(Device& device, const DX12Capabilities& capabilities);
        ~DX12Allocator();
        CROWY_DECLARE_PINNED(DX12Allocator)

        [[nodiscard]] DX12Allocation Allocate(
            const D3D12_RESOURCE_DESC1&,
            RHIMemoryType,
            const D3D12_CLEAR_VALUE* clearValue = nullptr,
            StrView name = {}
        );

        void Free(const DX12Allocation&);
    };
}
