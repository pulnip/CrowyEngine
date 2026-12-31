#pragma once

#include "UIRenderer.hpp"
#include "Widget.hpp"

namespace Crowy
{
    class InspectorPanel {
    public:
        void Draw(UIRenderer& ui, Widget& tree, bool readOnly) const;

        // so that no edit commits after the tree turned read-only
        void CloseEdit() const;
    };
}
