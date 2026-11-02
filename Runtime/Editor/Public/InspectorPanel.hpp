#pragma once

#include "UIRenderer.hpp"
#include "Widget.hpp"

namespace Crowy
{
    // The "Inspector" window: a widget tree that reads and, unless it is
    // read-only, writes.
    class InspectorPanel {
    public:
        void Draw(UIRenderer& ui, Widget& tree, bool readOnly) const;

        // lets go of the field being edited, so that none commits after the
        // tree turned read-only
        void CloseEdit() const;
    };
}
