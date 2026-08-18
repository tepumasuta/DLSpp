#pragma once

#include "dls/model.hpp"

#include <string>
#include <vector>

namespace dls::app {

inline constexpr float topbar_height = 104.0F;
inline constexpr float sidebar_width = 220.0F;
inline constexpr float inspector_width = 360.0F;
inline constexpr float statusbar_height = 40.0F;

struct UiRect {
    float x{}, y{}, w{}, h{};
    [[nodiscard]] bool contains(Vec2 p) const noexcept {
        return p.x >= x && p.x <= x+w && p.y >= y && p.y <= y+h;
    }
    [[nodiscard]] bool overlaps(const UiRect& other, float epsilon = 0.01F) const noexcept {
        return x + w > other.x + epsilon && other.x + other.w > x + epsilon &&
               y + h > other.y + epsilon && other.y + other.h > y + epsilon;
    }
    [[nodiscard]] bool contains(const UiRect& other, float epsilon = 0.01F) const noexcept {
        return other.x >= x-epsilon && other.y >= y-epsilon &&
               other.x+other.w <= x+w+epsilon && other.y+other.h <= y+h+epsilon;
    }
};

struct ToolbarLayout {
    UiRect back, fit, add, explore, move, wire, compare;
    UiRect run, half, cycle, inst, reset, help, save;
    [[nodiscard]] std::vector<std::pair<std::string, UiRect>> named() const;
};

struct EditorLayout {
    int width{};
    int height{};
    UiRect sidebar;
    UiRect topbar;
    UiRect inspector;
    UiRect workspace;
    UiRect statusbar;
    ToolbarLayout toolbar;
};

struct InspectorExecutionLayout {
    bool compact{};
    UiRect summary;
    UiRect internal_state;
    UiRect program;
    UiRect memory;
};

struct LayoutIssue {
    std::string message;
};

[[nodiscard]] EditorLayout make_editor_layout(int width, int height);
[[nodiscard]] InspectorExecutionLayout make_execution_inspector_layout(int height, float execution_heading_y = topbar_height+170.0F);
[[nodiscard]] std::vector<LayoutIssue> audit_editor_layout(const EditorLayout& layout);

} // namespace dls::app
