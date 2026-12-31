#pragma once

#include <optional>

#include "LinearAlgebra.hpp"
#include "Primitives.hpp"

namespace Crowy
{
    // where the view looked from
    struct ViewPose {
        Vec3 position{};
        f32 yaw = 0.0f;
        f32 pitch = 0.0f;

        bool operator==(const ViewPose&) const = default;
    };

    // When the crosshair's pick runs again: at most 15 times a second, and
    // only once the view moved or the last pick is half a second old.
    class ProbePacing {
    public:
        static constexpr f64 Interval = 1.0 / 15.0;
        static constexpr f64 StaleAfter = 0.5;

    private:
        f64 sinceProbe = StaleAfter;
        std::optional<ViewPose> probed;

    public:
        // `seconds` passed since the last call; whether to pick now
        [[nodiscard]] bool Due(f64 seconds, const ViewPose& pose) noexcept {
            sinceProbe += seconds;
            if(sinceProbe < Interval)
                return false;
            if(probed == pose && sinceProbe < StaleAfter)
                return false;

            probed = pose;
            sinceProbe = 0.0;

            return true;
        }

        // the next call picks
        void Reset() noexcept {
            probed.reset();
            sinceProbe = StaleAfter;
        }
    };
}
