#pragma once

#include <imgui.h>

#include "Primitives.hpp"
#include "Semantics.hpp"

namespace Crowy
{
    // `width` in points
    inline void drawErrorText(const Str& error, f32 width) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.4f, 0.4f, 1.0f));
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + width);
        ImGui::TextWrapped("%s", error.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
    }

    class DisabledScope {
    private:
        bool active = false;

    public:
        explicit DisabledScope(bool disabled)
            : active(disabled) {
            if(active)
                ImGui::BeginDisabled();
        }

        ~DisabledScope() {
            if(active)
                ImGui::EndDisabled();
        }

        CROWY_DECLARE_PINNED(DisabledScope)
    };
}
