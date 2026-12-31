#include "ConsolePanel.hpp"

#include <algorithm>
#include <array>

#include <imgui.h>

#include "DockLayout.hpp"
#include "EnumUtil.hpp"

namespace Crowy
{
    namespace
    {
        constexpr auto LevelColors = std::to_array<ImVec4>({
            {0.55f, 0.55f, 0.55f, 1.0f},
            {0.70f, 0.70f, 0.70f, 1.0f},
            {0.90f, 0.90f, 0.90f, 1.0f},
            {1.00f, 0.80f, 0.30f, 1.0f},
            {1.00f, 0.40f, 0.40f, 1.0f},
            {1.00f, 0.25f, 0.55f, 1.0f},
        });
        static_assert(
            LevelColors.size() == EnumTraits<LogLevel>::entries.size()
        );

        // a row is one line high, so a multi-line message shows joined
        Str oneLine(const ConsoleLog::Line& line) {
            Str text = "[" + line.category + "] " + line.text;
            std::ranges::replace(text, '\n', ' ');

            return text;
        }
    }

    void ConsolePanel::Draw(ConsoleLog& log) {
        if(!ImGui::Begin(PanelTitle::Console)) {
            ImGui::End();

            return;
        }

        if(ImGui::SmallButton("Clear"))
            log.Clear();
        ImGui::SameLine();
        ImGui::SetNextItemWidth(100.0f);
        if(ImGui::BeginCombo("##minimum", enumName(minimum))) {
            for(const auto& entry: EnumTraits<LogLevel>::entries) {
                if(ImGui::Selectable(entry.name, entry.value == minimum))
                    minimum = entry.value;
            }
            ImGui::EndCombo();
        }

        if(!shownBuilt || shownRevision != log.Revision() ||
           shownMinimum != minimum)
            rebuild(log);

        ImGui::Separator();
        if(ImGui::BeginChild(
               "##lines",
               ImVec2(0.0f, 0.0f),
               ImGuiChildFlags_None,
               ImGuiWindowFlags_HorizontalScrollbar
           )) {
            // a window scrolled to its end is the one that follows
            follows = ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 1.0f;

            ImGuiListClipper clipper;
            clipper.Begin(static_cast<int>(shown.size()));
            while(clipper.Step()) {
                for(int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
                    const auto& line =
                        log.Lines()[shown[static_cast<usize>(i)]];
                    ImGui::PushStyleColor(
                        ImGuiCol_Text,
                        LevelColors[static_cast<usize>(line.level)]
                    );
                    ImGui::TextUnformatted(oneLine(line).c_str());
                    ImGui::PopStyleColor();
                }
            }
            if(follows)
                ImGui::SetScrollHereY(1.0f);
        }
        ImGui::EndChild();
        ImGui::End();
    }

    void ConsolePanel::rebuild(const ConsoleLog& log) {
        shown.clear();
        const auto& lines = log.Lines();
        for(usize i = 0; i < lines.size(); ++i) {
            if(lines[i].level >= minimum)
                shown.push_back(static_cast<u32>(i));
        }
        shownRevision = log.Revision();
        shownMinimum = minimum;
        shownBuilt = true;
    }
}
