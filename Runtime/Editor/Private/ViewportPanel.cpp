#include "ViewportPanel.hpp"

#include <imgui.h>

#include "DockLayout.hpp"

namespace Crowy
{
    namespace
    {
        constexpr CStr FullTitle = "Viewport##full";

        std::optional<SceneImage> drawIn(
            bool open,
            const ViewportPanel::Hooks& hooks
        ) {
            if(!open)
                return hooks.drawImage(std::nullopt);

            const auto size = ImGui::GetContentRegionAvail();

            return hooks.drawImage(Vec2{size.x, size.y});
        }

        void applySize(
            const std::optional<SceneImage>& image,
            const ViewportPanel::Hooks& hooks
        ) {
            if(image) {
                hooks.resize(
                    static_cast<u32>(image->size.x),
                    static_cast<u32>(image->size.y)
                );
            }
        }
    }

    std::optional<SceneImage> ViewportPanel::DrawFull(
        bool hasImage,
        const Hooks& hooks
    ) {
        if(!hasImage)
            return hooks.drawImage(std::nullopt);

        const auto* main = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(main->WorkPos);
        ImGui::SetNextWindowSize(main->WorkSize);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        constexpr auto Flags =
            ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings |
            ImGuiWindowFlags_NoBringToFrontOnFocus |
            ImGuiWindowFlags_NoBackground;
        const auto image =
            drawIn(ImGui::Begin(FullTitle, nullptr, Flags), hooks);
        ImGui::End();
        ImGui::PopStyleVar(2);

        applySize(image, hooks);

        return image;
    }

    std::optional<SceneImage> ViewportPanel::DrawDocked(
        bool hasImage,
        const ToolStrip::State& state,
        const ToolStrip::Actions& actions,
        const Hooks& hooks
    ) {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        constexpr auto Flags =
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
        const bool open = ImGui::Begin(PanelTitle::Viewport, nullptr, Flags);
        ImGui::PopStyleVar();

        std::optional<SceneImage> image;
        if(open && hasImage) {
            ImGui::SetCursorPos(ImVec2(4.0f, ImGui::GetCursorPosY() + 4.0f));
            toolStrip.Draw(state, actions);
            ImGui::SetCursorPosX(0.0f);
            image = drawIn(true, hooks);
        }
        else {
            image = drawIn(false, hooks);
        }
        ImGui::End();

        applySize(image, hooks);

        return image;
    }
}
