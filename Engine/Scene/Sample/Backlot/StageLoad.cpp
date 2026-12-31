#include "StageLoad.hpp"

#include <algorithm>
#include <format>
#include <set>
#include <stdexcept>
#include <string>

#include "FileUtil.hpp"
#include "PathUtil.hpp"

namespace Crowy
{
    namespace
    {
        void requireContent(const std::filesystem::path& file) {
            if(!std::filesystem::exists(file))
                throw std::runtime_error(
                    std::format("stage: no file {}", file)
                );
            if(isLfsPointer(file)) {
                throw std::runtime_error(
                    std::format(
                        "stage: {} is a Git LFS pointer; run git lfs pull in "
                        "the content repository",
                        file
                    )
                );
            }
        }

        StageSprites loadStageSprites(const StageDocument& document) {
            StageSprites sprites;
            for(const auto& quad: document.quads) {
                if(!quad.flipbook)
                    continue;
                if(!sprites.contains(quad.flipbook->sprite))
                    sprites.emplace(
                        quad.flipbook->sprite,
                        loadStageSprite(document, quad.flipbook->sprite)
                    );

                const auto& animations =
                    sprites.at(quad.flipbook->sprite).animations;
                if(!std::ranges::contains(
                       animations,
                       quad.flipbook->animation,
                       &StageSpriteAnimation::name
                   )) {
                    throw std::runtime_error(
                        std::format(
                            "stage: quad '{}' plays '{}', which {} does not "
                            "hold",
                            quad.name,
                            quad.flipbook->animation,
                            quad.flipbook->sprite
                        )
                    );
                }
            }

            return sprites;
        }
    }

    std::optional<std::filesystem::path> missingStageContent(
        const std::filesystem::path& root
    ) {
        if(const auto scene = root / StageScenePath;
           !std::filesystem::exists(scene))
            return scene;
        if(const auto palette = root / "Unity/Assets/Art/Textures/Palette.png";
           std::filesystem::exists(palette) && isLfsPointer(palette))
            return palette;

        return std::nullopt;
    }

    LoadedStage loadStage(const std::filesystem::path& root) {
        LoadedStage stage;

        requireContent(root / StageScenePath);
        stage.document = loadStageDocument(root);
        stage.sprites = loadStageSprites(stage.document);

        stage.models.reserve(stage.document.models.size());
        for(const auto& row: stage.document.models) {
            const auto file = resolveStagePath(stage.document, row.path);
            requireContent(file);
            stage.models.push_back(loadModel(file));
        }

        for(const auto& material: stage.document.materials)
            requireContent(resolveStagePath(stage.document, material.texture));

        return stage;
    }

    StageMaterialPlan planStageMaterials(const LoadedStage& stage) {
        const auto& document = stage.document;
        const auto& table = document.models;
        const auto& models = stage.models;
        const auto materialNamed = [&](StrView id) {
            return std::ranges::find(
                document.materials,
                id,
                &StageMaterial::id
            );
        };

        StageMaterialPlan plan;
        for(const auto& row: table) {
            for(const auto& id: row.materials) {
                const auto material = materialNamed(id);
                if(material == document.materials.end()) {
                    throw std::runtime_error(
                        std::format(
                            "stage: model '{}' draws with material '{}', which "
                            "the file does not hold",
                            row.id,
                            id
                        )
                    );
                }
                if(!material->emissive && plan.palette == nullptr)
                    plan.palette = &*material;
            }
        }
        if(plan.palette == nullptr)
            throw std::runtime_error(
                "stage: no model draws with a material that does not glow"
            );

        for(usize i = 0; i < table.size(); ++i) {
            bool glows = false;
            for(const auto& slot: models[i].slots) {
                const auto material = materialNamed(slot.material);
                if(material == document.materials.end()) {
                    throw std::runtime_error(
                        std::format(
                            "stage: model '{}' has a slot drawing with "
                            "material '{}', which the file does not hold",
                            table[i].id,
                            slot.material
                        )
                    );
                }
                glows = glows || material->emissive;
            }
            plan.glowingModels.push_back(glows);
        }
        for(const auto& instance: document.instances) {
            const auto row =
                std::ranges::find(table, instance.model, &StageModel::id);
            if(plan.glowingModels[static_cast<usize>(row - table.begin())])
                plan.channels.insert(instance.emissiveChannel);
        }

        return plan;
    }
}
