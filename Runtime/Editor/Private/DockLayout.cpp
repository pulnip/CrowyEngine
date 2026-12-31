#include "DockLayout.hpp"

#include <imgui.h>
#include <imgui_internal.h>

namespace Crowy
{
    namespace
    {
        constexpr CStr SpaceName = "EditorDockSpace";
        constexpr f32 HierarchyShare = 0.20f;
        constexpr f32 InspectorShare = 0.25f;
        constexpr f32 BottomShare = 0.28f;

        void buildDefaultLayout(ImGuiID space, const ImGuiViewport& viewport) {
            ImGui::DockBuilderAddNode(space, ImGuiDockNodeFlags_DockSpace);
            ImGui::DockBuilderSetNodeSize(space, viewport.WorkSize);

            auto center = space;
            const auto left = ImGui::DockBuilderSplitNode(
                center,
                ImGuiDir_Left,
                HierarchyShare,
                nullptr,
                &center
            );
            const auto right = ImGui::DockBuilderSplitNode(
                center,
                ImGuiDir_Right,
                InspectorShare / (1.0f - HierarchyShare),
                nullptr,
                &center
            );
            const auto bottom = ImGui::DockBuilderSplitNode(
                center,
                ImGuiDir_Down,
                BottomShare,
                nullptr,
                &center
            );

            ImGui::DockBuilderDockWindow(PanelTitle::Hierarchy, left);
            ImGui::DockBuilderDockWindow(PanelTitle::Inspector, right);
            ImGui::DockBuilderDockWindow(PanelTitle::Project, bottom);
            ImGui::DockBuilderDockWindow(PanelTitle::Console, bottom);
            ImGui::DockBuilderDockWindow(PanelTitle::Viewport, center);
            ImGui::DockBuilderFinish(space);
        }
    }

    void submitDockSpace(bool visible) {
        const auto* viewport = ImGui::GetMainViewport();
        const auto space = ImHashStr(SpaceName);
        if(ImGui::DockBuilderGetNode(space) == nullptr)
            buildDefaultLayout(space, *viewport);

        ImGui::DockSpaceOverViewport(
            space,
            viewport,
            visible ? ImGuiDockNodeFlags_None
                    : ImGuiDockNodeFlags_KeepAliveOnly |
                          ImGuiDockNodeFlags_PassthruCentralNode
        );
    }
}
