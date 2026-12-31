#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "LinearAlgebra.hpp"
#include "StageLoad.hpp"

namespace Crowy
{
    struct StageCut;

    using StageCuts = std::vector<StageCut>;

    // Unity's preview draws every surface at smoothness 0.1
    inline constexpr f32 StageRoughness = 0.9f;

    inline Mat4 instanceToWorld(const StageInstance& instance) {
        return translateMat(instance.position) *
               rotateYMat(static_cast<f32>(toRadian(instance.yaw))) *
               scaleMat(instance.scale);
    }

    // moved by whole cells to its flipbook's frame at `seconds`
    inline Vec4 stageQuadRect(
        const StageQuad& quad,
        const StageSprites& sprites,
        f64 seconds
    ) {
        auto offset = quad.uv0;
        if(quad.flipbook) {
            const auto& sprite = sprites.at(quad.flipbook->sprite);
            const auto& animation = *std::ranges::find(
                sprite.animations,
                quad.flipbook->animation,
                &StageSpriteAnimation::name
            );
            // whole microseconds, rounded: a seek to n frame lengths lands on
            // frame n
            const auto micros =
                std::isfinite(seconds) && seconds > 0.0
                    ? static_cast<u64>(std::min(seconds, 1.0e9) * 1.0e6 + 0.5)
                    : u64{0};
            const auto frame = micros /
                               (u64{animation.frameDurationMs} * 1000) %
                               animation.frameCount;
            const auto cell = u64{animation.startRow} * sprite.columns +
                              animation.startColumn + frame;
            const auto columns = static_cast<f32>(sprite.columns);
            const auto rows = static_cast<f32>(sprite.rows);
            offset.x += (static_cast<f32>(cell % sprite.columns) -
                         static_cast<f32>(animation.startColumn)) /
                        columns;
            offset.y += (static_cast<f32>(cell / sprite.columns) -
                         static_cast<f32>(animation.startRow)) /
                        rows;
        }

        return Vec4{
            quad.uv1.x - quad.uv0.x,
            quad.uv1.y - quad.uv0.y,
            offset.x,
            offset.y
        };
    }

    // throws std::runtime_error naming the keys there are
    usize stageKeyIndex(const StageDocument& document, StrView name);
    StageCuts makeStageCuts(const LoadedStage& stage);

    struct StageCut {
        Str name;
        Vec3 position{};
        // radians, the engine's signs: yaw clockwise from +Z, pitch down
        f32 yaw = 0.0f;
        f32 pitch = 0.0f;
        f32 fovY = 1.0f;
        bool orthographic = false;
        f32 orthoHalfHeight = 0.0f;
        f32 nearZ = 0.3f;
        f32 farZ = 1000.0f;
    };
}
