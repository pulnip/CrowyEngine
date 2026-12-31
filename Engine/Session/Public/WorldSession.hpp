#pragma once

#include <filesystem>

#include "DOM.hpp"
#include "PrimitiveActors.hpp"
#include "RenderCamera.hpp"
#include "RenderSession.hpp"
#include "Semantics.hpp"
#include "System.hpp"
#include "World.hpp"

namespace Crowy
{
    // Must die before the device and the pool the RenderSession was made on.
    class WorldSession {
    private:
        RAII<RenderSession> render;
        CameraSnapshot camera;
        PrimitiveActors primitiveActors;
        World world;

    public:
        virtual ~WorldSession() = default;
        CROWY_DECLARE_PINNED(WorldSession)

        WorldSession(RAII<RenderSession> render, const SystemRegistry& systems);

        // into the empty World, then runs one frame of zero time
        void Load(const std::filesystem::path& file);
        void Load(DOM::Value scene);

        virtual void Frame(f64 realSeconds) { world.Frame(realSeconds); }

        auto& GetWorld() noexcept { return world; }
        const auto& GetWorld() const noexcept { return world; }
        auto& Render() noexcept { return *render; }
        const auto& Render() const noexcept { return *render; }
        const auto& Camera() const noexcept { return camera; }
    };
}
