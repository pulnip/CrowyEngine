#pragma once

#include <optional>
#include <variant>
#include <vector>

#include "Geometry/Overlap3D.hpp"
#include "PhysicsTypes.hpp"
#include "PhysicsWorld.hpp"
#include "Primitives.hpp"
#include "RenderScene.hpp"

namespace Crowy
{
    struct BodyBinding;
    struct TetherBinding;

    using BodyBindings = std::vector<BodyBinding>;
    using TetherBindings = std::vector<TetherBinding>;

    // the builtin Box and Sphere are unit-sized: a shape's scale stretches them
    inline constexpr AABB3D UnitMeshBounds{.halfScale = {0.5f, 0.5f, 0.5f}};

    // a compound's parts carry their own scale
    inline constexpr Vec3 unitMeshScaleOf(const BodyShape& shape) noexcept {
        if(const auto* box = std::get_if<BoxShape>(&shape))
            return 2.0f * box->halfExtent;
        if(const auto* sphere = std::get_if<SphereShape>(&shape))
            return 2.0f * sphere->radius * ones();

        return ones();
    }

    struct BodyBinding {
        BodyHandle body;
        PrimitiveHandle primitive;
        // where a compound's part sits in its body; empty for a plain body
        std::optional<BodyPose> part;
        // before meshScale
        AABB3D localBounds = UnitMeshBounds;
        Vec3 meshScale = ones();
    };

    struct TetherBinding {
        HingeHandle hinge;
        BodyHandle body;
        PrimitiveHandle primitive;
        // in the world's frame, as the hinge's pivot
        Vec3 anchor = zeros();
        // unit
        Vec3 axis = unitZ();
        f32 thickness = 0.03f;
    };

    // The only writer of a bound primitive.
    class BodyPrimitiveSync {
    private:
        Vec3 placement = zeros();
        BodyBindings bindings;
        TetherBindings tethers;

    public:
        explicit BodyPrimitiveSync(Vec3 placement)
            : placement(placement) {}

        // a primitive is bound once, by either kind
        void Bind(const BodyBinding& binding);
        void Bind(const TetherBinding& tether);
        // after the frame's ticks
        void Sync(const PhysicsWorld& world, RenderScene& scene) const;

    private:
        bool isBound(PrimitiveHandle primitive) const;
        void syncTether(
            const TetherBinding& tether,
            const PhysicsWorld& world,
            RenderScene& scene
        ) const;
    };
}
