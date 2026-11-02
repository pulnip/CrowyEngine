#include "InspectorPanel.hpp"

#include <imgui.h>
#include <imgui_internal.h>

#include "DockLayout.hpp"
#include "ImGuiScope.hpp"

namespace Crowy
{
    void InspectorPanel::Draw(
        UIRenderer& ui,
        Widget& tree,
        bool readOnly
    ) const {
        const DisabledScope disabled(readOnly);
        ui.DrawPanel(PanelTitle::Inspector, tree);
    }

    void InspectorPanel::CloseEdit() const {
        ImGui::ClearActiveID();
    }
}
