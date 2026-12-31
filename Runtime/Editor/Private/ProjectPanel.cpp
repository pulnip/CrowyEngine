#include "ProjectPanel.hpp"

#include <imgui.h>

#include "DockLayout.hpp"
#include "PathUtil.hpp"
#include "StringUtil.hpp"

namespace Crowy
{
    namespace
    {
        bool isSceneFile(const std::filesystem::path& path) {
            return equalsIgnoringCase(toUTF8String(path.extension()), ".json");
        }
    }

    void ProjectPanel::Draw(const AssetRoots& roots, const OpenFile& open) {
        if(!ImGui::Begin(PanelTitle::Project)) {
            ImGui::End();

            return;
        }

        if(ImGui::SmallButton("Refresh"))
            listings.clear();

        listedThisFrame.clear();
        drawRoot("Content", roots.content, open);
        drawRoot("engine:", roots.engine, open);
        std::erase_if(listings, [&](const auto& listing) {
            return !listedThisFrame.contains(listing.first);
        });
        ImGui::End();
    }

    void ProjectPanel::drawRoot(
        CStr label,
        const std::filesystem::path& root,
        const OpenFile& open
    ) {
        if(ImGui::TreeNodeEx(label, ImGuiTreeNodeFlags_SpanFullWidth)) {
            drawDirectory(root, open);
            ImGui::TreePop();
        }
    }

    void ProjectPanel::drawDirectory(
        const std::filesystem::path& directory,
        const OpenFile& open
    ) {
        const auto key = toUTF8String(directory);
        listedThisFrame.insert(key);
        auto listing = listings.find(key);
        if(listing == listings.end())
            listing = listings.emplace(key, listDirectory(directory)).first;

        // a reference into the map stays valid while a child adds listings
        const auto& entries = listing->second;
        for(const auto& entry: entries) {
            if(!entry.isDirectory)
                continue;

            ImGui::PushID(entry.name.c_str());
            if(ImGui::TreeNodeEx(
                   entry.name.c_str(),
                   ImGuiTreeNodeFlags_SpanFullWidth
               )) {
                drawDirectory(entry.path, open);
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
        for(const auto& entry: entries) {
            if(!entry.isDirectory)
                drawFile(entry, open);
        }
    }

    void ProjectPanel::drawFile(
        const DirectoryEntry& entry,
        const OpenFile& open
    ) {
        const auto path = toUTF8String(entry.path);
        auto flags = ImGuiTreeNodeFlags_Leaf |
                     ImGuiTreeNodeFlags_SpanFullWidth |
                     ImGuiTreeNodeFlags_NoTreePushOnOpen;
        if(path == selected)
            flags |= ImGuiTreeNodeFlags_Selected;

        ImGui::PushID(entry.name.c_str());
        ImGui::TreeNodeEx(entry.name.c_str(), flags);
        if(ImGui::IsItemClicked(ImGuiMouseButton_Left))
            selected = path;
        if(ImGui::IsItemHovered() &&
           ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) &&
           isSceneFile(entry.path))
            open(entry.path);
        ImGui::PopID();
    }
}
