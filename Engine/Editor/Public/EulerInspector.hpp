#pragma once

#include <vector>

#include "Primitives.hpp"
#include "PropertyWalker.hpp"
#include "Semantics.hpp"

namespace Crowy
{
    // What was typed stays on show while the rotation is still the one it
    // produced.
    class EulerInspector {
    private:
        struct TypedEuler {
            Vec3 degrees{};
            Quat rotation{};
        };

        std::vector<TypedEuler> typed;

    public:
        EulerInspector() = default;
        ~EulerInspector() = default;
        CROWY_DECLARE_PINNED(EulerInspector)

        // the widgets it builds keep pointing at this inspector
        ValueOverrides Overrides();

    private:
        Vec3 degreesShown(Quat rotation) const;
        void remember(Vec3 degrees, Quat rotation);
        Widget rotationWidget(const ValueSite& site);
    };
}
