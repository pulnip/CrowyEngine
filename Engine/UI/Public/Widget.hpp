#pragma once

#include <functional>
#include <optional>
#include <type_traits>
#include <variant>
#include <vector>

#include "Primitives.hpp"

namespace Crowy
{
    struct IntField {
        Str label;
        std::function<void(int)> onChanged = [](int) {
        };
        int v = 0;
        std::optional<std::function<int()>> get = std::nullopt;

        void submit();
    };

    struct FloatField {
        Str label;
        std::function<void(float)> onChanged = [](float) {
        };
        float v = 0;
        std::optional<std::function<float()>> get = std::nullopt;

        void submit();
    };

    struct Float2Field {
        Str label;
        std::function<void(Vec2)> onChanged = [](Vec2) {
        };
        Vec2 v{0, 0};
        std::optional<std::function<Vec2()>> get = std::nullopt;

        void submit();
    };

    struct Float3Field {
        Str label;
        std::function<void(Vec3)> onChanged = [](Vec3) {
        };
        Vec3 v{0, 0, 0};
        std::optional<std::function<Vec3()>> get = std::nullopt;

        void submit();
    };

    struct Float4Field {
        Str label;
        std::function<void(Vec4)> onChanged = [](Vec4) {
        };
        Vec4 v{0, 0, 0, 0};
        std::optional<std::function<Vec4()>> get = std::nullopt;

        void submit();
    };

    struct Checkbox {
        Str label;
        std::function<void(bool)> onChanged = [](bool) {
        };
        bool v;

        void submit();
    };

    struct TextButton {
        Str label;
        std::function<void()> onPressed = []() {
        };

        void submit();
    };

    struct Slider {
        Str label;
        std::function<void(float)> onChanged = [](float) {
        };
        float v = 0.0f;
        float v_min = 0.0f, v_max = 1.0f;

        void submit();
    };

    struct DragFloat {
        Str label;
        std::function<void(float)> onChanged = [](float) {
        };
        float v = 0.0f;
        std::optional<std::function<float()>> get = std::nullopt;
        float v_speed = 0.01f;

        void submit();
    };

    // onChanged carries the index into entries: an enumerator's value is
    // neither its position nor contiguous
    struct Dropdown {
        Str label;
        std::function<void(usize)> onChanged = [](usize) {
        };
        std::vector<Str> entries;
        // nullopt when no entry matches the current value
        std::optional<usize> current = std::nullopt;

        void submit();
    };

    struct Text {
        Str data;

        void submit();
    };

    struct SearchBar {
        Str label;
        std::function<void(StrView)> onChanged = [](StrView) {
        };
        Str str;

        void submit();
    };

    struct Box {
    private:
        class IWidget {
        public:
            virtual ~IWidget() = default;

            virtual void submit() = 0;
            virtual RAII<IWidget> clone() const = 0;
        };

        template<typename T>
        class WidgetWrapper: public IWidget {
        private:
            T widget;

        public:
            WidgetWrapper(T widget)
                : widget(std::move(widget)) {}
            ~WidgetWrapper() = default;

            void submit() override { widget.submit(); }
            RAII<IWidget> clone() const override {
                return std::make_unique<WidgetWrapper>(widget);
            }
        };

        RAII<IWidget> ptr;

    public:
        template<typename T>
        Box(T&& widget)
            : ptr(std::make_unique<WidgetWrapper<std::decay_t<T>>>(
                  std::forward<T>(widget)
              )) {}
        ~Box() = default;
        Box(Box&&) = default;
        Box& operator=(Box&&) = default;
        Box(const Box& other)
            : ptr(other.ptr ? other.ptr->clone() : nullptr) {}
        Box& operator=(const Box& other) {
            ptr = other.ptr ? other.ptr->clone() : nullptr;
            return *this;
        }

        void submit() { ptr->submit(); }
    };

    struct Collapsing;

    using Widget = std::variant<
        IntField,
        FloatField,
        Float2Field,
        Float3Field,
        Float4Field,
        Checkbox,
        TextButton,
        Slider,
        DragFloat,
        Dropdown,
        Text,
        SearchBar,
        Collapsing,
        Box>;

    struct Collapsing {
        Str label;
        std::vector<Widget> children;
        bool defaultOpen = false;
        const void* scopeId = nullptr;

        void submit();
    };

    Widget Row(std::vector<Widget>&& children, double spacing = 0.0);

    Widget Column(std::vector<Widget>&& children, double spacing = 0.0);
}
