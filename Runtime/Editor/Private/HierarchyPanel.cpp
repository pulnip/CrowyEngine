#include "HierarchyPanel.hpp"

#include <imgui.h>

#include "DockLayout.hpp"

namespace Crowy
{
    namespace
    {
        constexpr f32 IndentStep = 16.0f;
    }

    void HierarchyPanel::Draw(
        const World& world,
        std::optional<ActorId> selection,
        const SelectActor& select
    ) {
        if(!ImGui::Begin(PanelTitle::Hierarchy)) {
            ImGui::End();

            return;
        }

        if(selection != shownSelection) {
            shownSelection = selection;
            if(selection && world.IsValid(*selection)) {
                model.Reveal(world, *selection);
                revealOwed = true;
            }
        }

        const auto& rows = model.Update(world);
        std::optional<usize> revealIndex;
        if(revealOwed && selection)
            revealIndex = model.IndexOf(*selection);

        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(rows.size()));
        if(revealIndex)
            clipper.IncludeItemByIndex(static_cast<int>(*revealIndex));
        while(clipper.Step()) {
            for(int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
                const auto& row = rows[static_cast<usize>(i)];

                ImGui::PushID(static_cast<int>(row.actor.GetIndex()));
                // Indent(0) means the default spacing
                if(row.depth > 0)
                    ImGui::Indent(static_cast<f32>(row.depth) * IndentStep);

                auto flags = ImGuiTreeNodeFlags_SpanFullWidth |
                             ImGuiTreeNodeFlags_OpenOnArrow |
                             ImGuiTreeNodeFlags_NoTreePushOnOpen;
                if(!row.hasChildren)
                    flags |= ImGuiTreeNodeFlags_Leaf;
                if(selection == row.actor)
                    flags |= ImGuiTreeNodeFlags_Selected;
                ImGui::SetNextItemOpen(row.expanded);
                ImGui::TreeNodeEx(row.label.c_str(), flags);

                if(ImGui::IsItemToggledOpen()) {
                    model.Toggle(row.actor);
                }
                else if(ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
                    shownSelection = row.actor;
                    select(row.actor);
                }
                if(revealIndex && static_cast<usize>(i) == *revealIndex &&
                   !ImGui::IsItemVisible())
                    ImGui::SetScrollHereY(0.5f);

                if(row.depth > 0)
                    ImGui::Unindent(static_cast<f32>(row.depth) * IndentStep);
                ImGui::PopID();
            }
        }
        revealOwed = false;
        ImGui::End();
    }

    void HierarchyPanel::Reset() {
        model.Reset();
        shownSelection.reset();
        revealOwed = false;
    }
}
