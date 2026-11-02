#include "UnsavedEditsPrompt.hpp"

#include <format>
#include <optional>
#include <utility>

#include <imgui.h>

#include "ImGuiScope.hpp"
#include "PathUtil.hpp"

namespace Crowy
{
    namespace
    {
        constexpr CStr Title = "Unsaved edits";
    }

    void UnsavedEditsPrompt::AskOpen(OpenScene open, Str document) {
        refused = std::move(open);
        this->document = std::move(document);
        error.clear();
        popupOwed = true;
    }

    void UnsavedEditsPrompt::AskQuit(Str document) {
        refused = Quit{};
        this->document = std::move(document);
        error.clear();
        popupOwed = true;
    }

    void UnsavedEditsPrompt::Resolve(Choice choice) {
        if(!Asking())
            return;

        switch(choice) {
        case Choice::Save:
            if(const auto saved = actions.save(); !saved) {
                error = saved.error();

                return;
            }
            run(false);
            break;
        case Choice::Discard:
            run(true);
            break;
        case Choice::Cancel:
            refused = {};
            break;
        }
        error.clear();
    }

    void UnsavedEditsPrompt::run(bool dropEdits) {
        const auto ask = std::exchange(refused, {});
        if(const auto* open = std::get_if<OpenScene>(&ask)) {
            auto request = *open;
            request.dropEdits = dropEdits;
            actions.open(std::move(request));
        }
        else {
            actions.quit();
        }
    }

    void UnsavedEditsPrompt::Draw(bool otherModalOpen) {
        if(popupOwed && !otherModalOpen) {
            popupOwed = false;
            ImGui::OpenPopup(Title);
        }
        ImGui::SetNextWindowPos(
            ImGui::GetMainViewport()->GetCenter(),
            ImGuiCond_Appearing,
            ImVec2(0.5f, 0.5f)
        );

        if(!ImGui::BeginPopupModal(
               Title,
               nullptr,
               ImGuiWindowFlags_AlwaysAutoResize
           ))
            return;

        const auto* open = std::get_if<OpenScene>(&refused);
        const auto loss = open != nullptr ? std::format(
                                                "Opening {} would lose them.",
                                                toUTF8String(open->path)
                                            )
                                          : Str("Quitting would lose them.");
        ImGui::Text("%s has unsaved edits.", document.c_str());
        ImGui::TextUnformatted(loss.c_str());
        if(!error.empty())
            drawErrorText(error, 480.0f);

        std::optional<Choice> chosen;
        if(ImGui::Button("Save"))
            chosen = Choice::Save;
        ImGui::SameLine();
        if(ImGui::Button("Discard"))
            chosen = Choice::Discard;
        ImGui::SameLine();
        if(ImGui::Button("Cancel"))
            chosen = Choice::Cancel;

        if(chosen) {
            Resolve(*chosen);
            if(!Asking())
                ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}
