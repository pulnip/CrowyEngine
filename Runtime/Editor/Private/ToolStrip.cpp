#include "ToolStrip.hpp"

#include <imgui.h>

#include "EnumUtil.hpp"
#include "ImGuiScope.hpp"

namespace Crowy
{
    namespace
    {
        // a button drawn pressed while its state holds
        bool toggleButton(CStr label, bool on) {
            if(on) {
                ImGui::PushStyleColor(
                    ImGuiCol_Button,
                    ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive)
                );
            }
            const bool pressed = ImGui::Button(label);
            if(on)
                ImGui::PopStyleColor();

            return pressed;
        }
    }

    void ToolStrip::Draw(const State& state, const Actions& actions) const {
        for(const auto& entry: EnumTraits<ViewTab>::entries) {
            if(toggleButton(entry.name, entry.value == state.tab))
                actions.showTab(entry.value);
            ImGui::SameLine();
        }
        ImGui::TextUnformatted("|");
        ImGui::SameLine();

        {
            const DisabledScope disabled(state.playing);
            if(ImGui::Button("Play"))
                actions.play();
        }
        ImGui::SameLine();
        {
            const DisabledScope disabled(!state.playing);
            if(toggleButton("Pause", state.paused))
                actions.togglePause();
            ImGui::SameLine();
            if(ImGui::Button("Stop"))
                actions.stop();
        }
    }
}
