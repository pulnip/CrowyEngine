#pragma once

#include <filesystem>
#include <limits>
#include <memory>
#include <span>
#include <vector>

#include "Primitives.hpp"
#include "RHIDefinitions.hpp"
#include "Semantics.hpp"
#include "StringUtil.hpp"

namespace slang
{
    struct IComponentType;
    struct ISession;
}

namespace Crowy
{
    // call once per program
    void initGlobalSession();

    struct RHISamplerUse {
        // [[sampler(n)]] on Metal
        u32 slot = 0;
        // index into StaticSamplers
        u32 samplerIndex = 0;
    };

    struct RHIShaderReflection {
        u64 entryPointIndex = std::numeric_limits<u64>::max();
        // (0, 0, 0) unless compute
        Size3D threadGroupSize{0, 0, 0};

        std::vector<RHISamplerUse> usedSamplers;
    };
    struct RHIProgramReflection {
        StringHashMap<RHIShaderReflection> shaderRefl;
    };

    class RHIShader {
    private:
        // so this header does not see slang.h
        struct SlangRelease {
            void operator()(slang::ISession*) const noexcept;
            void operator()(slang::IComponentType*) const noexcept;
        };
        using SlangSession = std::unique_ptr<slang::ISession, SlangRelease>;
        using SlangProgram =
            std::unique_ptr<slang::IComponentType, SlangRelease>;

        Str path;
        // declared first, so the program is released before its session
        SlangSession session;
        SlangProgram program;

        RHIProgramReflection reflection;

    public:
        ~RHIShader() = default;
        CROWY_DECLARE_MOVE_ONLY_NOEXCEPT(RHIShader)

        RHIShader(
            const std::filesystem::path&,
            RHIBackend backend,
            CStr profile = nullptr,
            // each exports a link-time type the file declares extern; none may
            // declare a shader parameter
            std::span<const std::filesystem::path> linkedModules = {},
            // every entry the file defines when empty; Metal hands each entry
            // every entry's globals
            StrView onlyEntryPoint = {}
        );

        Size3D GetThreadGroupSize(StrView entryPoint);

        std::span<const RHISamplerUse> GetUsedSamplers(StrView entryPoint);

        std::vector<u8> GetEntryPointCode(StrView entryPoint);
        std::vector<u8> GetTargetCode();

    private:
        const RHIShaderReflection& findEntryPoint(StrView entryPoint) const;
    };
}
