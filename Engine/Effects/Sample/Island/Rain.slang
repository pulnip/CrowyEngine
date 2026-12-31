#include "Effect.slang"
#include "IslandShapes.slang"
#include "Sea.slang"
#include "Weather.slang"

float3 boxCenter() { return effect.origin.xyz; }
float boxHalfHeight() { return effect.size; }
float2 boxHalfExtent() { return effect.params[0].xy; }
float fallSpeed() { return effect.params[0].z; }
float streakSeconds() { return effect.params[1].y; }
float streakBrightness() { return effect.params[1].z; }
float ringOpacity() { return effect.params[1].w; }

static const uint RingSteps = 36u;

float surfaceHeight(float2 xz, uint step) {
    float sea = seaHeight(xz, step, SEA_VERTEX_WAVES, true);
    return max(max(sea, islandCrown(xz)), tipiRoof(xz));
}

float3 dropPosition(uint slot, uint generation, bool anywhere) {
    float2 extent = boxHalfExtent();
    float x = (particleRandom(slot, generation, 1u) * 2.0 - 1.0) * extent.x;
    float z = (particleRandom(slot, generation, 2u) * 2.0 - 1.0) * extent.y;
    float y = anywhere
        ? (particleRandom(slot, generation, 3u) * 2.0 - 1.0) * boxHalfHeight()
        : boxHalfHeight();
    return boxCenter() + float3(x, y, z);
}

Particle spawn(uint slot, uint generation) {
    Particle p = (Particle)0;
    p.position = dropPosition(slot, generation, true);
    p.velocity = float3(0.0, -fallSpeed(), 0.0);
    // a drop is reborn where it lands, never by age
    p.lifeSteps = EventLife;
    p.generation = generation;
    p.size = 0.006;
    return p;
}

void update(inout Particle p, uint slot) {
    float2 wind = windAt(p.position.xz, effect.worldStep);
    p.velocity = float3(wind.x, -fallSpeed(), wind.y);
    float3 next = p.position + p.velocity * effect.dt;
    float ground = surfaceHeight(next.xz, effect.worldStep);
    if(next.y > ground) {
        p.position = next;
        return;
    }

    // where it landed and the step its fall began; its age from here on is its
    // ring's
    p.custom = float4(next.x, ground, next.z, float(effect.step - p.ageSteps));
    p.generation += 1u;
    p.position = dropPosition(slot, p.generation, false);
    p.ageSteps = 0u;
}

struct RainVertex {
    float4 position : SV_Position;
    float2 corner : TEXCOORD0;
    float fade : TEXCOORD1;
    float band : TEXCOORD2;
};

[shader("vertex")]
RainVertex vs_streaks(uint vertexID: SV_VertexID, uint slot: SV_InstanceID) {
    Particle p = loadParticle(slot);
    float2 corner = stripCorner(vertexID);
    float3 axis = normalize(p.velocity);
    float3 toCamera = cameraPosition.xyz - p.position;
    float away = length(toCamera);
    float3 side = normalize(cross(axis, toCamera));
    float streak = length(p.velocity) * streakSeconds();
    float halfWidth = max(p.size, 0.5 * ISLAND_PIXEL_ANGLE * away);
    float3 world = p.position + side * (corner.x * halfWidth) -
                   axis * ((corner.y * 0.5 + 0.5) * streak);

    RainVertex o;
    o.position = toClip(world);
    o.corner = corner;
    o.fade = (1.0 - smoothstep(6.0, 16.0, away)) * p.size / halfWidth;
    o.band = 0.0;
    return o;
}

[shader("fragment")]
float4 fs_streaks(RainVertex v) : SV_Target {
    float across = 1.0 - abs(v.corner.x);
    float along = 0.5 - 0.5 * v.corner.y;
    float3 color = float3(0.55, 0.62, 0.8) * streakBrightness();
    return float4(color * across * along * v.fade, 1.0);
}

[shader("vertex")]
RainVertex vs_ripples(uint vertexID: SV_VertexID, uint slot: SV_InstanceID) {
    Particle p = loadParticle(slot);
    float t = float(p.ageSteps) / float(RingSteps);
    float crown = islandCrown(p.custom.xz);
    float roof = tipiRoof(p.custom.xz);
    bool onTipi = roof > crown && abs(p.custom.y - roof) < 1e-3;
    bool onSand = !onTipi && abs(p.custom.y - crown) < 1e-3;
    bool showing = p.generation > 0u && t < 1.0 && !onTipi;
    float radius = showing ? lerp(0.02, onSand ? 0.3 : 0.2, t) : 0.0;
    float2 corner = stripCorner(vertexID);
    float3 world = p.custom.xyz +
                   float3(corner.x * radius, 0.012, corner.y * radius);
    if(onSand) {
        world.y = islandCrown(world.xz) + 0.012;
    } else {
        uint step = effect.worldStep;
        world.y = seaHeight(world.xz, step, SEA_VERTEX_WAVES, true) + 0.02;
    }

    RainVertex o;
    o.position = toClip(world);
    o.corner = corner;
    o.fade = showing ? (1.0 - t) * (1.0 - t) : 0.0;
    o.band = onSand ? 0.2 : 0.15;
    return o;
}

[shader("fragment")]
float4 fs_ripples(RainVertex v) : SV_Target {
    float reach = length(v.corner);
    float ring = saturate(1.0 - abs(reach - 0.8) / v.band);
    float alpha = ring * v.fade * ringOpacity();
    return float4(0.75, 0.82, 0.95, alpha);
}

#include "ParticleKernel.slang"
