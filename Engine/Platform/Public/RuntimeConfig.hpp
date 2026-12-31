#pragma once

#include <filesystem>
#include <optional>
#include <span>
#include <vector>

#include "DOM.hpp"
#include "DomTraits.hpp"
#include "Primitives.hpp"
#include "RHIDefinitions.hpp"

namespace Crowy
{
    struct WindowConfig {
        Str title = "DefaultWindow";
        u32 width = 800, height = 600;
        RHIPixelFormat format = RHIPixelFormat::RGBA8_UNORM_SRGB;

        bool fullscreen = false;
        bool resizable = false;
        bool borderless = false;
        bool always_on_top = false;
        bool focusable = true;

        bool vsync = true;
    };

    template<>
    struct DomTraits<WindowConfig> {
        static WindowConfig from(const DOM::Value&);
    };

    // needs CROWY_FRAME_STATS: Debug, or CROWY_BENCHMARK
    struct BenchmarkConfig {
        bool enabled = false;
        u32 warmupFrames = 400;
        u32 measureFrames = 1000;

        Str reportPath; // percentile summary, for reading
        Str framePath;  // one row per frame, for regressing against draw counts
    };

    // frames count from 1
    struct FrameCaptureConfig {
        u64 frame = 0;
        Str path;
    };

    struct RuntimeConfig {
        Str name = "AnonymousApp";
        Str version = "v0.0.1";
        Str identifier = "AnonymousIdentifier";

        WindowConfig window;
        BenchmarkConfig benchmark;

        // --hold: only the command port releases it
        bool hold = false;
        // --capture-frame: every frame then takes a fixed step
        std::vector<FrameCaptureConfig> captures;
        std::optional<u64> exitAfterFrame;
        // --port-input: input comes from the port's push_input alone
        bool portInput = false;
        std::optional<std::filesystem::path> project;
        std::optional<std::filesystem::path> scene;
    };

    template<>
    struct DomTraits<RuntimeConfig> {
        static RuntimeConfig from(const DOM::Value&, const DocMetadata&);
    };

    enum class SceneArgument : u8 {
        None,
        Required,
    };

    // a --config document replaces the app's benchmark and window.vsync
    void applyCommandLine(
        RuntimeConfig&,
        std::span<char* const> args,
        SceneArgument scene = SceneArgument::None
    );
}
