#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <vector>

#include "ModelLoader.hpp"
#include "StageDocument.hpp"

namespace Crowy
{
    struct LoadedStage;
    struct StageMaterialPlan;

    using StageModelData = std::vector<ModelData>;
    using StageSprites = std::map<Str, StageSprite>;

    // the file that keeps the checkout at `root` from loading at all: no scene
    // file, or a palette still a Git LFS pointer
    std::optional<std::filesystem::path> missingStageContent(
        const std::filesystem::path& root
    );

    // the scene file, the models and the sprite manifests it names, on the
    // CPU; throws std::runtime_error naming the file or row it cannot use
    LoadedStage loadStage(const std::filesystem::path& root);

    // the palette and the channels a glowing model's instances name; throws
    // std::runtime_error when a model draws with a material the file does not
    // hold, or with none that does not glow
    StageMaterialPlan planStageMaterials(const LoadedStage& stage);

    // the palette, then an emissive palette per channel
    struct StageMaterialPlan {
        const StageMaterial* palette = nullptr;
        // parallel to the model table
        std::vector<bool> glowingModels;
        // the channels a glowing model's instances name
        std::set<Str> channels;
    };

    struct LoadedStage {
        StageDocument document;
        // parallel to document.models
        StageModelData models;
        // by the quad's sprite manifest path
        StageSprites sprites;
    };
}
