#pragma once

// Dear ImGui drawing of the shared widgets. Their logic is in editors/framework.

#include <optional>
#include <string>

#include <SDL3/SDL.h>
#include <imgui.h>

#include <retroforge/editor/widgets.hpp>

namespace retroforge::widgets {

inline void id_display(core::AssetId id) {
    const auto text = id.to_string();
    ImGui::Text("ID %s", text.c_str());
    ImGui::SameLine();
    if (ImGui::SmallButton("Copy")) ImGui::SetClipboardText(text.c_str());
}

// Returns the choice clicked this frame.
inline std::optional<core::AssetId> asset_list(
    const std::vector<editor::AssetChoice>& choices, std::optional<core::AssetId> selected) {
    std::optional<core::AssetId> clicked;
    for (const auto& choice : choices) {
        ImGui::PushID(choice.id.to_string().c_str());
        if (ImGui::Selectable(choice.label.c_str(), selected == choice.id)) clicked = choice.id;
        ImGui::SetItemTooltip("%s", choice.relative_path.c_str());
        ImGui::PopID();
    }
    return clicked;
}

// Returns the resolved reference clicked this frame.
inline std::optional<core::AssetId> reference_list(const std::vector<editor::Reference>& references) {
    std::optional<core::AssetId> clicked;
    int index = 0;
    for (const auto& reference : references) {
        ImGui::PushID(index++);
        ImGui::Bullet();
        const auto text = reference.role + ": " + reference.label;
        ImGui::BeginDisabled(reference.state == editor::ReferenceState::missing);
        if (ImGui::Selectable(text.c_str())) clicked = reference.id;
        ImGui::EndDisabled();
        ImGui::PopID();
    }
    return clicked;
}

// A loaded preview image. With no texture, sprites show as plain rectangles.
struct PreviewImage {
    SDL_Texture* texture{};
    int width{};
    int height{};
};

// Draws with sharp pixels; the renderer backend samples linearly by default.
inline void pixel_image(SDL_Texture* texture, ImVec2 at, ImVec2 end, ImVec2 uv0, ImVec2 uv1) {
    auto* draw = ImGui::GetWindowDrawList();
    const auto& platform = ImGui::GetPlatformIO();
    draw->AddCallback(platform.DrawCallback_SetSamplerNearest, nullptr);
    draw->AddImage(reinterpret_cast<ImTextureID>(texture), at, end, uv0, uv1);
    draw->AddCallback(platform.DrawCallback_SetSamplerLinear, nullptr);
}

inline void image_preview(const editor::SpriteLayout& sprite, const PreviewImage& image, float zoom) {
    const auto& data = sprite.data;
    ImGui::Text("Source %d,%d %dx%d  Flip %s%s", static_cast<int>(data.source.x),
                static_cast<int>(data.source.y), static_cast<int>(data.source.width),
                static_cast<int>(data.source.height),
                data.flip_horizontal ? "H" : "-", data.flip_vertical ? "V" : "-");
    const auto region = editor::image_region(data, image.width, image.height);
    if (image.texture && !region)
        ImGui::TextWrapped("The source rectangle does not fit the %dx%d image.", image.width, image.height);
    const bool textured = image.texture && region;
    const float width = textured ? region->width : static_cast<float>(sprite.width);
    const float height = textured ? region->height : static_cast<float>(sprite.height);
    if (width <= 0 || height <= 0) {
        ImGui::TextUnformatted("Whole image: size unknown.");
        return;
    }
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const ImVec2 size(width * zoom, height * zoom);
    const ImVec2 end(at.x + size.x, at.y + size.y);
    const ImVec2 origin(at.x + data.origin.x * zoom, at.y + data.origin.y * zoom);
    const ImU32 yellow = IM_COL32(255, 220, 0, 255);
    auto* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(at, end, IM_COL32(60, 90, 140, 255));
    if (textured)
        pixel_image(image.texture, at, end,
                    ImVec2(region->u0, region->v0), ImVec2(region->u1, region->v1));
    draw->AddRect(at, end, IM_COL32_WHITE);
    draw->AddLine(ImVec2(origin.x - 6, origin.y), ImVec2(origin.x + 6, origin.y), yellow);
    draw->AddLine(ImVec2(origin.x, origin.y - 6), ImVec2(origin.x, origin.y + 6), yellow);
    ImGui::Dummy(size);
}

} // namespace retroforge::widgets
