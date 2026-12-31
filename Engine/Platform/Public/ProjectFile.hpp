#pragma once

#include <filesystem>

#include "DOM.hpp"
#include "DomTraits.hpp"

namespace Crowy
{
    struct ProjectFile {
        std::filesystem::path content;
    };

    template<>
    struct DomTraits<ProjectFile> {
        static ProjectFile from(const DOM::Value&);
    };

    const ProjectFile& projectFile();
    std::filesystem::path resolveContentPath(const std::filesystem::path&);
}
