#include "StageScene.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

#include "Geometry/Overlap3D.hpp"
#include "StringUtil.hpp"

namespace Crowy
{
    namespace
    {
        usize modelIndex(const StageDocument& document, StrView id) {
            return static_cast<usize>(
                std::ranges::find(document.models, id, &StageModel::id) -
                document.models.begin()
            );
        }

        // the nearest any instance's box comes to `point`
        f32 nearestDistance(const LoadedStage& stage, Vec3 point) {
            auto nearest = 1e30f;
            const auto& document = stage.document;
            for(const auto& instance: document.instances) {
                const auto& local =
                    stage.models[modelIndex(document, instance.model)].bounds;
                const auto box =
                    transformAABB3D(instanceToWorld(instance), local);
                nearest = std::min(nearest, distanceToBox(point, box));
            }

            return nearest;
        }
    }

    usize stageKeyIndex(const StageDocument& document, StrView name) {
        const auto found = std::ranges::find(
            document.lightingKeys,
            name,
            &StageLightingKey::name
        );
        if(found == document.lightingKeys.end()) {
            throw std::runtime_error(
                std::format(
                    "no lighting key '{}'; there are {}",
                    name,
                    join(document.lightingKeys, ", ", &StageLightingKey::name)
                )
            );
        }

        return static_cast<usize>(found - document.lightingKeys.begin());
    }

    StageCuts makeStageCuts(const LoadedStage& stage) {
        StageCuts cuts;
        for(const auto& camera: stage.document.cameras) {
            // half the gap to the nearest thing, within Unity's 0.3 and a
            // 1 m that keeps 5 mm layers apart at the establishing distance
            const auto nearZ = std::clamp(
                0.5f * nearestDistance(stage, camera.position),
                0.3f,
                1.0f
            );
            cuts.push_back(
                StageCut{
                    .name = camera.name,
                    .position = camera.position,
                    .yaw = radiansOf(camera.yaw),
                    .pitch = -radiansOf(camera.pitch),
                    .fovY = radiansOf(camera.fov),
                    .orthographic = camera.orthographic,
                    .orthoHalfHeight = camera.orthoSize,
                    .nearZ = nearZ
                }
            );
        }

        return cuts;
    }
}
