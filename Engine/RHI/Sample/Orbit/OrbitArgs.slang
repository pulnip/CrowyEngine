#include "OrbitCommon.slang"

// Apart from OrbitSample.slang: Metal compiles a module's entries together, and
// two push constants collide on buffer(0).

struct OrbitArgsPush{
    DescriptorHandle<StructuredBuffer<BodyDraw>> bodies;
    // RHIDrawArgs[bodyCount], four uints each
    DescriptorHandle<RWStructuredBuffer<uint>> args;
    DescriptorHandle<RWStructuredBuffer<uint>> segCounts;
    uint bodyCount;
    uint filled;
    uint enabledMask;
    float orbitTurns;
    float dayPerSample;
    uint _pad0;
};

[[vk::push_constant]]
ConstantBuffer<OrbitArgsPush> argsPush : register(b0);

static const uint TRAIL_VERTEX_COUNT = 4;

[shader("compute")]
[numthreads(64, 1, 1)]
void cs_trail_args(uint tid: SV_DispatchThreadID){
    if(tid >= argsPush.bodyCount)
        return;

    StructuredBuffer<BodyDraw> bodies = argsPush.bodies;
    RWStructuredBuffer<uint> segCounts = argsPush.segCounts;
    RWStructuredBuffer<uint> args = argsPush.args;

    const uint wanted = uint(max(0.0,
        bodies[tid].trailPeriodDays * argsPush.orbitTurns / argsPush.dayPerSample
    ));
    const uint usable = min(argsPush.filled, wanted);

    const bool enabled = (argsPush.enabledMask & (1u << tid)) != 0u;
    const uint segCount = (enabled && usable > 1) ? usable - 1 : 0;

    segCounts[tid] = segCount;

    args[tid * 4 + 0] = TRAIL_VERTEX_COUNT;
    args[tid * 4 + 1] = segCount;
    args[tid * 4 + 2] = 0;
    args[tid * 4 + 3] = tid;
}
