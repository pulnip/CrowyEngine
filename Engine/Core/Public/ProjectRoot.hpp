#pragma once

#include <filesystem>
#include <optional>

namespace Crowy
{
    inline constexpr auto ProjectFileName = "Crowy.project";

    std::optional<std::filesystem::path> findProjectRoot(
        const std::filesystem::path& start
    );

    // found from the executable's folder, never from the cwd
    const std::filesystem::path& projectRoot();
    void setProjectRoot(const std::filesystem::path& folder);

    std::filesystem::path resolveProjectPath(const std::filesystem::path&);
}
