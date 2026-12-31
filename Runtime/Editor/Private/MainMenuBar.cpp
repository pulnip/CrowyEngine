#include "MainMenuBar.hpp"

#include <imgui.h>

namespace Crowy
{
    void MainMenuBar::Draw(const Actions& actions) const {
        if(!ImGui::BeginMainMenuBar())
            return;

        if(ImGui::BeginMenu("File")) {
            if(ImGui::MenuItem("Save", "Ctrl+S"))
                actions.save();
            if(ImGui::MenuItem("Save As..."))
                actions.saveAs();
            ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
    }
}
