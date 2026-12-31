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
        confirming = false;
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

        if(confirming)
            drawConfirmation();
        else
            drawField();

        ImGui::EndPopup();
    }

    void SaveAsDialog::drawField() {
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
            submit(false);
        ImGui::SameLine();
        if(ImGui::Button("Cancel"))
            ImGui::CloseCurrentPopup();
    }

    void SaveAsDialog::drawConfirmation() {
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + FieldWidth);
        ImGui::TextUnformatted(path.data());
        ImGui::TextUnformatted("already exists. Replace it?");
        ImGui::PopTextWrapPos();

        if(ImGui::Button("Replace"))
            submit(true);
        ImGui::SameLine();
        if(ImGui::Button("Back")) {
            confirming = false;
            error.clear();
        }
    }

    void SaveAsDialog::submit(bool overwrite) {
        if(path[0] == '\0') {
            error = "type a path";

            return;
        }

        const auto file = toPath(Str(path.data()));
        if(!overwrite && wouldOverwrite(file)) {
            confirming = true;
            error.clear();

            return;
        }

        const auto saved = saveTo(file, overwrite);
        if(!saved) {
            confirming = false;
            error = saved.error();

            return;
        }
        error.clear();
        ImGui::CloseCurrentPopup();
    }
}
