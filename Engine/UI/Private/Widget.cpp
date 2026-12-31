#include "Widget.hpp"

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

#include "Primitives.hpp"

namespace
{
    enum class Axis { horizontal, vertical };

    struct Flex {
        Axis axis;
        std::vector<Crowy::Widget> children;
        double spacing = 0.0;

        void submit() {
            ImGui::BeginGroup();
            for(Crowy::usize i = 0; i < children.size(); ++i) {
                if(i > 0 && axis == Axis::horizontal)
                    ImGui::SameLine(0, spacing);
                if(i > 0 && axis == Axis::vertical && spacing > 0.0)
                    ImGui::Dummy(ImVec2(0.0f, static_cast<float>(spacing)));

                ImGui::PushID(static_cast<int>(i));
                std::visit([](auto& widget) { widget.submit(); }, children[i]);
                ImGui::PopID();
            }
            ImGui::EndGroup();
        }
    };
}

namespace Crowy
{
    void IntField::submit() {
        bool readonly = get.has_value();

        if(readonly) {
            ImGui::BeginDisabled();
            v = get.value()();
        }

        if(ImGui::InputInt(label.c_str(), &v)) {
            onChanged(v);
        }

        if(readonly) {
            ImGui::EndDisabled();
        }
    }

    void FloatField::submit() {
        bool readonly = get.has_value();

        if(readonly) {
            ImGui::BeginDisabled();
            v = get.value()();
        }

        if(ImGui::InputFloat(label.c_str(), &v)) {
            onChanged(v);
        }

        if(readonly) {
            ImGui::EndDisabled();
        }
    }

    void Float2Field::submit() {
        bool readonly = get.has_value();

        if(readonly) {
            ImGui::BeginDisabled();
            v = get.value()();
        }

        f32 arr[] = {v.x, v.y};

        if(ImGui::InputFloat2(label.c_str(), arr)) {
            v = {arr[0], arr[1]};
            onChanged(v);
        }

        if(readonly) {
            ImGui::EndDisabled();
        }
    }

    void Float3Field::submit() {
        bool readonly = get.has_value();

        if(readonly) {
            ImGui::BeginDisabled();
            v = get.value()();
        }

        f32 arr[] = {v.x, v.y, v.z};

        if(ImGui::InputFloat3(label.c_str(), arr)) {
            v = {arr[0], arr[1], arr[2]};
            onChanged(v);
        }

        if(readonly) {
            ImGui::EndDisabled();
        }
    }

    void Float4Field::submit() {
        bool readonly = get.has_value();

        if(readonly) {
            ImGui::BeginDisabled();
            v = (*get)();
        }

        f32 arr[] = {v.x, v.y, v.z, v.w};

        if(ImGui::InputFloat4(label.c_str(), arr)) {
            v = {arr[0], arr[1], arr[2], arr[3]};
            onChanged(v);
        }

        if(readonly) {
            ImGui::EndDisabled();
        }
    }

    void Checkbox::submit() {
        if(ImGui::Checkbox(label.c_str(), &v))
            onChanged(v);
    }

    void TextButton::submit() {
        if(ImGui::Button(label.c_str())) {
            onPressed();
        }
    }

    void Slider::submit() {
        if(ImGui::SliderFloat(label.c_str(), &v, v_min, v_max))
            onChanged(v);
    }

    void DragFloat::submit() {
        bool readonly = get.has_value();

        if(readonly) {
            ImGui::BeginDisabled();
            v = (*get)();
        }

        if(ImGui::DragFloat(label.c_str(), &v, v_speed)) {
            onChanged(v);
        }

        if(readonly) {
            ImGui::EndDisabled();
        }
    }

    void Dropdown::submit() {
        const auto preview =
            current.has_value() ? entries[*current].c_str() : "";

        if(!ImGui::BeginCombo(label.c_str(), preview))
            return;

        for(usize i = 0; i < entries.size(); ++i) {
            const bool selected = current == i;

            if(ImGui::Selectable(entries[i].c_str(), selected)) {
                current = i;
                onChanged(i);
            }
            if(selected) {
                ImGui::SetItemDefaultFocus();
            }
        }

        ImGui::EndCombo();
    }

    void Text::submit() {
        ImGui::Text("%s", data.c_str());
    }

    void SearchBar::submit() {
        if(ImGui::InputText(label.c_str(), &str))
            onChanged(str);
    }

    void Collapsing::submit() {
        if(scopeId != nullptr)
            ImGui::PushID(scopeId);

        const auto flags = defaultOpen ? ImGuiTreeNodeFlags_DefaultOpen
                                       : ImGuiTreeNodeFlags_None;
        if(ImGui::CollapsingHeader(label.c_str(), flags)) {
            for(usize i = 0; i < children.size(); ++i) {
                ImGui::PushID(static_cast<int>(i));
                std::visit([](auto& widget) { widget.submit(); }, children[i]);
                ImGui::PopID();
            }
        }

        if(scopeId != nullptr)
            ImGui::PopID();
    }

    Widget Row(std::vector<Widget>&& children, double spacing) {
        return Box(
            Flex{
                .axis = Axis::horizontal,
                .children = std::move(children),
                .spacing = spacing
            }
        );
    }

    Widget Column(std::vector<Widget>&& children, double spacing) {
        return Box(
            Flex{
                .axis = Axis::vertical,
                .children = std::move(children),
                .spacing = spacing
            }
        );
    }
}
