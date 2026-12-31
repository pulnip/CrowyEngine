#include "OrbitCommon.slang"
#include "OrbitKepler.slang"

// Mirrors OrbitFillPush in OrbitFill.hpp.
struct OrbitFillPush{
    DescriptorHandle<StructuredBuffer<OrbitElements>> elements;
    DescriptorHandle<StructuredBuffer<OrbitPhase>> phases;
    DescriptorHandle<RWStructuredBuffer<float3>> output;
    uint bodyCount;
    uint sampleCount;
    uint firstSlot;
    uint capacity;
    uint phaseBase;
    uint _pad0;
};

[[vk::push_constant]]
ConstantBuffer<OrbitFillPush> push : register(b0);

[shader("compute")]
[numthreads(64, 1, 1)]
void cs_ring(uint tid: SV_DispatchThreadID){
    if(tid >= push.sampleCount * push.bodyCount)
        return;

    // sample-major
    const uint sampleOffset = tid / push.bodyCount;
    const uint bodyIdx = tid % push.bodyCount;
    const uint slot = (push.firstSlot + sampleOffset) % push.capacity;

    StructuredBuffer<OrbitElements> elements = push.elements;
    StructuredBuffer<OrbitPhase> phases = push.phases;
    RWStructuredBuffer<float3> output = push.output;

    output[slot * push.bodyCount + bodyIdx] = orbitKeplerPosition(
        elements[bodyIdx],
        phases[push.phaseBase + bodyIdx],
        sampleOffset
    );
}

[shader("compute")]
[numthreads(64, 1, 1)]
void cs_points(uint tid: SV_DispatchThreadID){
    if(tid >= push.bodyCount)
        return;

    StructuredBuffer<OrbitElements> elements = push.elements;
    StructuredBuffer<OrbitPhase> phases = push.phases;
    RWStructuredBuffer<float3> output = push.output;

    output[tid] = orbitKeplerPosition(
        elements[tid], phases[push.phaseBase + tid], 0
    );
}
