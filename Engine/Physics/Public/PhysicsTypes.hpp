#pragma once

#include <numbers>
#include <optional>
#include <variant>
#include <vector>

#include "GenericHandle.hpp"
#include "Primitives.hpp"

namespace Crowy
{
    struct BodyTag;
    struct HingeTag;
    struct BoxShape;
    struct SphereShape;
    struct CompoundShape;

    using BodyHandle = GenericHandle<BodyTag>;
    using HingeHandle = GenericHandle<HingeTag>;
    using BodyHandles = std::vector<BodyHandle>;
    using BodyShape = std::variant<BoxShape, SphereShape, CompoundShape>;

    inline constexpr f32 PhysicsTickSeconds = 1.0f / 60.0f;

    enum class BodyMotion : u8 {
        Static,
        Kinematic,
        Dynamic,
    };

    struct BoxShape {
        Vec3 halfExtent{0.5f, 0.5f, 0.5f};
    };

    struct SphereShape {
        f32 radius = 0.5f;
    };

    // the body origin, not the center of mass
    struct BodyPose {
        Vec3 position = zeros();
        Vec4 rotation = unitQuat();
    };

    // in its body's frame
    struct CompoundPart {
        Vec3 halfExtent{0.5f, 0.5f, 0.5f};
        BodyPose pose;
        // the body's when empty
        std::optional<f32> friction;
    };

    // the origin is the pivot; the parts may sit off it
    struct CompoundShape {
        std::vector<CompoundPart> parts;
    };

    struct BodyDesc {
        BodyShape shape = BoxShape{};
        BodyPose pose;
        BodyMotion motion = BodyMotion::Dynamic;
        // 0 takes 1000 kg/m^3
        f32 mass = 0.0f;
        f32 friction = 0.2f;
        f32 restitution = 0.0f;
        f32 linearDamping = 0.05f;
        f32 angularDamping = 0.05f;
    };

    struct WaterDesc {
        Vec3 center = zeros();
        Vec3 halfExtent{0.5f, 0.5f, 0.5f};
        f32 density = 1000.0f;
        // quadratic, over the body's whole bounds face at any depth
        f32 linearDrag = 0.05f;
        f32 angularDrag = 0.01f;
    };

    // in world space; the angle reads 0 at creation, minAngle is in [-pi, 0]
    // and maxAngle in [0, pi]
    struct HingeDesc {
        BodyHandle body;
        Vec3 pivot = zeros();
        Vec3 axis = unitY();
        // perpendicular to axis
        Vec3 normal = unitX();
        f32 minAngle = -std::numbers::pi_v<f32>;
        f32 maxAngle = std::numbers::pi_v<f32>;
        f32 maxFrictionTorque = 0.0f;
    };
}
