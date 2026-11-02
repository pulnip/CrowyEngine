#include "SaveAsDialog.hpp"

#include <algorithm>
#include <utility>

#include <imgui.h>

#include "ImGuiScope.hpp"
#include "PathUtil.hpp"

namespace Crowy
{
    namespace
    {
        constexpr CStr Title = "Save As";
        constexpr f32 FieldWidth = 520.0f;
    }

    void SaveAsDialog::Open(const std::filesystem::path& current) {
        const auto text = toUTF8String(current);
        const auto length = std::min(text.size(), path.size() - 1);
        std::ranges::copy_n(text.begin(), length, path.begin());
        path[length] = '\0';
        error.clear();
        popupOwed = true;
    }

    void SaveAsDialog::Draw() {
        if(std::exchange(popupOwed, false)) {
            ImGui::OpenPopup(Title);
            ImGui::SetNextWindowPos(
                ImGui::GetMainViewport()->GetCenter(),
                ImGuiCond_Appearing,
                ImVec2(0.5f, 0.5f)
            );
        }

        showing = ImGui::BeginPopupModal(
            Title,
            nullptr,
            ImGuiWindowFlags_AlwaysAutoResize
        );
        if(!showing)
            return;

        if(ImGui::IsWindowAppearing())
            ImGui::SetKeyboardFocusHere();
        ImGui::SetNextItemWidth(FieldWidth);
        const bool entered = ImGui::InputText(
            "##path",
            path.data(),
            path.size(),
            ImGuiInputTextFlags_EnterReturnsTrue
        );
        if(!error.empty())
            drawErrorText(error, FieldWidth);

        if(ImGui::Button("Save") || entered)
            submit();
        ImGui::SameLine();
        if(ImGui::Button("Cancel"))
            ImGui::CloseCurrentPopup();

        ImGui::EndPopup();
    }

    void SaveAsDialog::submit() {
        if(path[0] == '\0') {
            error = "type a path";

            return;
        }

        const auto saved = saveTo(toPath(Str(path.data())));
        if(!saved) {
            error = saved.error();

            return;
        }
        error.clear();
        ImGui::CloseCurrentPopup();
    }
}
