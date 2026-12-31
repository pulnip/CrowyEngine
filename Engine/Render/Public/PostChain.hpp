#pragma once

#include <span>
#include <vector>

#include "FrameGraph.hpp"
#include "Primitives.hpp"
#include "RHIDefinitions.hpp"

namespace Crowy
{
    struct PostPassDesc;

    enum class PostOutput : u8 {
        // linear radiance, in scene color's format
        Scene,
        // display values, RGBA8_UNORM
        Display,
    };

    // entry i reads the previous output, or scene color; a refused list throws
    // and leaves desc as it was
    void appendPostChain(
        FrameGraphDesc& desc,
        FrameTargetID sceneColor,
        std::span<const PostPassDesc> post,
        FrameTargetID output = BackBufferTarget
    );

    // linear radiance in, display values out
    PostPassDesc tonemapPass();
    // an exact copy, for a scene already in display values
    PostPassDesc presentPass();

    struct PostPassDesc {
        Str name;
        // the VS is Fullscreen.slang's
        RHIShaderDesc fragmentShader;
        PostOutput output = PostOutput::Display;
        std::vector<Str> inputs;
        Vec4 params{};

        friend bool operator==(const PostPassDesc&, const PostPassDesc&) =
            default;
    };
}
