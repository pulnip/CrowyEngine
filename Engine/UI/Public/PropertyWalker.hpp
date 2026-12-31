#pragma once

#include <functional>
#include <unordered_map>

#include "ClassRegistry.hpp"
#include "Primitives.hpp"
#include "PropertyTarget.hpp"
#include "PropertyWrite.hpp"
#include "Widget.hpp"

namespace Crowy
{
    using ValueChange = std::function<void(void*)>;
    using ValueEdit = std::function<void(const ValueChange&)>;

    struct ValueSite {
        Str label;
        // as of the build
        const void* value = nullptr;
        // does nothing when the value is gone
        ValueEdit edit;
    };

    using ValueWidgetBuilder = std::function<Widget(const ValueSite&)>;
    // called at build only; what its widget captures is the caller's to keep
    // alive
    using ValueOverrides =
        std::unordered_map<const TypeOps*, ValueWidgetBuilder>;

    // a write that bypasses the tree shows once the caller rebuilds it
    Widget buildPropertyTree(
        CStr label,
        PropertyTarget target,
        DirtyCallback onDirty,
        const ValueOverrides& overrides = {}
    );
    Widget buildPropertyTree(
        CStr label,
        void* target,
        const TypeDesc& desc,
        DirtyCallback onDirty,
        const ValueOverrides& overrides = {}
    );
}
