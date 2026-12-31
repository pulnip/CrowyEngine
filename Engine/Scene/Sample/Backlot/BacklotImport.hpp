#pragma once

#include <filesystem>
#include <map>
#include <vector>

#include "Primitives.hpp"
#include "StageLoad.hpp"

namespace Crowy
{
    struct BacklotImport;
    struct ImportedCopy;

    using ImportedCopies = std::vector<ImportedCopy>;
    using ImportedTexts = std::map<Str, Str>;

    inline constexpr CStr BacklotFolder = "Backlot";
    inline constexpr CStr BacklotSceneFile = "Backlot.json";
    inline constexpr CStr BacklotSourceFile = "Source/scene.json";

    // touches no file; throws when two quads would share a material file but
    // not its contents
    BacklotImport importBacklot(const LoadedStage& stage);
    void writeBacklotImport(
        const BacklotImport& import,
        const std::filesystem::path& out
    );

    struct ImportedCopy {
        Str from;
        Str to;
    };

    struct BacklotImport {
        std::filesystem::path root;
        ImportedTexts texts;
        ImportedCopies copies;
        Str report;
    };
}
