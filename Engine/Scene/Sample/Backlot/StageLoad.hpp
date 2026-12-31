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

    // no scene file, or a palette still a Git LFS pointer; empty when it can
    // load
    std::optional<std::filesystem::path> missingStageContent(
        const std::filesystem::path& root
    );

    // throws std::runtime_error naming the file or row it cannot use
    LoadedStage loadStage(const std::filesystem::path& root);

    // throws std::runtime_error when a model draws with a material the file
    // does not hold, or with none that does not glow
    StageMaterialPlan planStageMaterials(const LoadedStage& stage);

    struct StageMaterialPlan {
        const StageMaterial* palette = nullptr;
        // parallel to the model table
        std::vector<bool> glowingModels;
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
