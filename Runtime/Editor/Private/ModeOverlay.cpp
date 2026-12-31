#include "ModeOverlay.hpp"

#include <algorithm>
#include <format>
#include <vector>

#include <imgui.h>

#include "StringUtil.hpp"

namespace Crowy
{
    namespace
    {
        constexpr ImU32 TextColor = IM_COL32(255, 255, 255, 240);
        constexpr ImU32 DimColor = IM_COL32(200, 200, 210, 220);
        constexpr ImU32 BackColor = IM_COL32(20, 22, 28, 215);
        constexpr ImU32 PlayColor = IM_COL32(120, 230, 140, 255);
        constexpr f32 Pad = 6.0f;

        void drawBox(
            ImDrawList& draw,
            ImVec2 corner,
            const std::vector<Str>& lines,
            ImVec2 inside
        ) {
            ImVec2 size(0.0f, 0.0f);
            for(const auto& line: lines) {
                const auto extent = ImGui::CalcTextSize(line.c_str());
                size.x = std::max(size.x, extent.x);
                size.y += extent.y;
            }
            size.x += Pad * 2.0f;
            size.y += Pad * 2.0f;
            // nothing leaves the image's far edges
            corner.x = std::min(corner.x, inside.x - size.x);
            corner.y = std::min(corner.y, inside.y - size.y);
            draw.AddRectFilled(
                corner,
                ImVec2(corner.x + size.x, corner.y + size.y),
                BackColor,
                4.0f
            );
            auto y = corner.y + Pad;
            for(usize i = 0; i < lines.size(); ++i) {
                draw.AddText(
                    ImVec2(corner.x + Pad, y),
                    i == 0 ? TextColor : DimColor,
                    lines[i].c_str()
                );
                y += ImGui::CalcTextSize(lines[i].c_str()).y;
            }
        }

        Str componentNames(const World& world, ActorId actor) {
            std::vector<StrView> names;
            world.EachComponent(
                actor,
                [&](const ComponentInfo& info, const void*) {
                    names.push_back(info.desc->name);
                }
            );

            return names.empty() ? Str("no components") : join(names, ", ");
        }
    }

    void ModeOverlay::Probe(f64 seconds, SceneViewEditor& sceneView) {
        const auto& image = sceneView.Image();
        if(!image) {
            Forget();

            return;
        }

        const auto& camera = sceneView.Camera();
        const ViewPose pose{
            .position = camera.position,
            .yaw = camera.yaw,
            .pitch = camera.pitch
        };
        if(pacing.Due(seconds, pose))
            underCrosshair = sceneView.Editor().ActorAt(image->size * 0.5f);
    }

    void ModeOverlay::OpenCard(Vec2 at, std::optional<ActorId> picked) {
        if(!picked) {
            card.reset();

            return;
        }
        card = Card{at, *picked};
    }

    void ModeOverlay::Forget() noexcept {
        underCrosshair.reset();
        card.reset();
        pacing.Reset();
    }

    void ModeOverlay::DrawOnImage(
        const SceneViewEditor& sceneView,
        const World& world,
        EditorMode mode
    ) const {
        const auto& image = sceneView.Image();
        auto* draw = sceneView.ImageDraw();
        if(!image || draw == nullptr)
            return;

        const ImVec2 origin(image->origin.x, image->origin.y);
        const ImVec2 end(origin.x + image->size.x, origin.y + image->size.y);
        draw->PushClipRect(origin, end, true);

        if(mode == EditorMode::Explore) {
            const ImVec2 center(
                origin.x + image->size.x * 0.5f,
                origin.y + image->size.y * 0.5f
            );
            draw->AddLine(
                ImVec2(center.x - 8.0f, center.y),
                ImVec2(center.x + 8.0f, center.y),
                TextColor
            );
            draw->AddLine(
                ImVec2(center.x, center.y - 8.0f),
                ImVec2(center.x, center.y + 8.0f),
                TextColor
            );
            if(underCrosshair && world.IsValid(*underCrosshair)) {
                drawBox(
                    *draw,
                    ImVec2(center.x + 14.0f, center.y + 14.0f),
                    {world.DisplayName(*underCrosshair)},
                    end
                );
            }
        }
        if(mode == EditorMode::Peek && card && world.IsValid(card->actor) &&
           sceneView.Editor().Selection() == card->actor) {
            const auto position = world.WorldPosition(card->actor);
            drawBox(
                *draw,
                ImVec2(card->at.x + 14.0f, card->at.y + 14.0f),
                {world.DisplayName(card->actor),
                 std::format(
                     "position {:.2f}, {:.2f}, {:.2f}",
                     position.x,
                     position.y,
                     position.z
                 ),
                 componentNames(world, card->actor)},
                end
            );
        }
        draw->PopClipRect();
    }

    void drawModeLabel(const SceneImage& image, EditorMode mode, bool playing) {
        auto& draw = *ImGui::GetForegroundDrawList();
        const ImVec2 origin(image.origin.x, image.origin.y);
        draw.PushClipRect(
            origin,
            ImVec2(origin.x + image.size.x, origin.y + image.size.y),
            true
        );
        const auto name = Str(enumName(mode));
        const auto text =
            playing ? std::format("{} | Play running", name) : name;
        const auto extent = ImGui::CalcTextSize(text.c_str());
        const ImVec2 corner(origin.x + 8.0f, origin.y + 8.0f);
        draw.AddRectFilled(
            corner,
            ImVec2(corner.x + extent.x + Pad * 2.0f, corner.y + extent.y + Pad),
            BackColor,
            4.0f
        );
        draw.AddText(
            ImVec2(corner.x + Pad, corner.y + Pad * 0.5f),
            playing ? PlayColor : TextColor,
            text.c_str()
        );
        draw.PopClipRect();
    }
}
