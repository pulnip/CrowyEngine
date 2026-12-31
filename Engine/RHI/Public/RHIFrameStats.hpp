#pragma once

#include "Primitives.hpp"

namespace Crowy
{
    struct RHIFrameStats {
        // on D3D12, also how often the descriptor heaps and root signatures are
        // rebound
        u32 commandListBeginCount = 0;
        // 0 in the steady state
        u32 commandListCreateCount = 0;

        u32 renderPassCount = 0;
        u32 computePassCount = 0;
        u32 blitPassCount = 0;

        u32 drawCount = 0;
        u32 indirectBatchCount = 0;
        u32 indirectDrawCount = 0;
        u32 dispatchCount = 0;
        u32 copyCount = 0;

        u32 pipelineSetCount = 0;
        u32 constantBufferSetCount = 0;
        u32 pushConstantSetCount = 0;

        // edges asked for, not the barriers a backend emits; should grow with
        // the passes, not the draws
        u32 barrierEdgeCount = 0;

        RHIFrameStats& operator+=(const RHIFrameStats& rhs) noexcept {
            commandListBeginCount += rhs.commandListBeginCount;
            commandListCreateCount += rhs.commandListCreateCount;

            renderPassCount += rhs.renderPassCount;
            computePassCount += rhs.computePassCount;
            blitPassCount += rhs.blitPassCount;

            drawCount += rhs.drawCount;
            indirectBatchCount += rhs.indirectBatchCount;
            indirectDrawCount += rhs.indirectDrawCount;
            dispatchCount += rhs.dispatchCount;
            copyCount += rhs.copyCount;

            pipelineSetCount += rhs.pipelineSetCount;
            constantBufferSetCount += rhs.constantBufferSetCount;
            pushConstantSetCount += rhs.pushConstantSetCount;

            barrierEdgeCount += rhs.barrierEdgeCount;

            return *this;
        }
    };
}

// every file that tests this must include this header
#if CROWY_BENCHMARK || CROWY_DEBUG_BUILD
#define CROWY_FRAME_STATS 1
#else
#define CROWY_FRAME_STATS 0
#endif

#if CROWY_FRAME_STATS
#define CROWY_STAT(field) (++(stats.field))
#define CROWY_STAT_ADD(field, n) ((stats.field) += static_cast<Crowy::u32>(n))
#else
#define CROWY_STAT(field) ((void)0)
#define CROWY_STAT_ADD(field, n) ((void)0)
#endif
