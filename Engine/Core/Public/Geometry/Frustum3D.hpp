#pragma once

#include <array>

#include "GeoUtil.hpp"
#include "LinearAlgebra.hpp"
#include "Overlap3D.hpp"
#include "Primitives.hpp"

namespace Crowy
{
    struct Plane3D {
        Vec3 normal = unitY();
        f32 d = 0.0f;

        auto Distance(const Vec3 point) const noexcept {
            return dot(normal, point) + d;
        }
    };

    inline constexpr auto makePlane3D(Vec4 equation) noexcept {
        return Plane3D{.normal = static_cast<Vec3>(equation), .d = equation.w};
    }

    struct Frustum3D {
        // Left, Right, Bottom, Top, Near, Far
        std::array<Plane3D, 6> planes{};
    };

    // Gribb-Hartmann
    inline constexpr auto makeFrustum3D(const Mat4& viewProj) noexcept {
        const auto row = [&viewProj](usize i) constexpr noexcept {
            return Vec4{
                .x = viewProj[0][i],
                .y = viewProj[1][i],
                .z = viewProj[2][i],
                .w = viewProj[3][i]
            };
        };
        const auto x = row(0), y = row(1), z = row(2), w = row(3);

        return Frustum3D{
            .planes = {
                makePlane3D(w + x),
                makePlane3D(w - x),
                makePlane3D(w + y),
                makePlane3D(w - y),
                makePlane3D(z),
                makePlane3D(w - z)
            }
        };
    }

    inline constexpr bool OverlapFrustumAABB3D(
        const Frustum3D& frustum,
        const AABB3D& box
    ) noexcept {
        for(auto& plane: frustum.planes) {
            const auto absNormal = abs(plane.normal);

            const auto radius = dot(absNormal, box.halfScale);

            if(plane.Distance(box.center) < -radius)
                return false;
        }

        return true;
    }
}
