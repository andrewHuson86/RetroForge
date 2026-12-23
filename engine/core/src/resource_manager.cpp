#include <retroforge/engine/resource_manager.hpp>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <system_error>
#include <utility>

namespace retroforge::engine {
namespace {

// SDL expects UTF-8 paths on every platform.
std::string utf8(const std::filesystem::path& path)
{
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

core::Error resource_error(
    core::ErrorCategory category,
    std::string code,
    std::string_view name,
    const std::filesystem::path& path,
    std::string_view detail)
{
    std::string message = "Resource '";
    message.append(name).append("' (").append(utf8(path)).append("): ").append(detail);
    return {category, std::move(code), std::move(message)};
}

struct DecodedImage {
    int width{};
    int height{};
    std::vector<std::uint8_t> rgba;
};

core::Result<DecodedImage> load_png(
    std::string_view name, const std::filesystem::path& path)
{
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) {
        return core::Result<DecodedImage>::failure(resource_error(
            core::ErrorCategory::not_found, "resource.file_not_found",
            name, path, "file does not exist."));
    }

    using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;
    Surface source{SDL_LoadPNG(utf8(path).c_str()), &SDL_DestroySurface};
    Surface converted{
        source ? SDL_ConvertSurface(source.get(), SDL_PIXELFORMAT_RGBA32) : nullptr,
        &SDL_DestroySurface};
    if (!converted) {
        return core::Result<DecodedImage>::failure(resource_error(
            core::ErrorCategory::serialization, "resource.image_invalid",
            name, path, SDL_GetError()));
    }

    DecodedImage image{converted->w, converted->h, {}};
    const auto row = static_cast<std::size_t>(image.width) * 4U;
    image.rgba.resize(row * static_cast<std::size_t>(image.height));
    for (int y = 0; y < image.height; ++y) {
        std::memcpy(
            image.rgba.data() + row * static_cast<std::size_t>(y),
            static_cast<const std::uint8_t*>(converted->pixels) +
                static_cast<std::ptrdiff_t>(converted->pitch) * y,
            row);
    }
    return core::Result<DecodedImage>::success(std::move(image));
}

core::Error unknown_id()
{
    return {core::ErrorCategory::not_found, "resource.not_loaded",
            "The resource id does not name a loaded resource."};
}

} // namespace

ResourceManager::~ResourceManager()
{
    shutdown();
}

core::Result<void> ResourceManager::initialize(PixelArtRenderer& renderer)
{
    if (renderer_ != nullptr || renderer.resources_ != nullptr) {
        return core::Result<void>::failure({
            core::ErrorCategory::already_exists, "resource.already_initialized",
            "The ResourceManager or renderer is already in use."});
    }
    if (!renderer.is_initialized()) {
        return core::Result<void>::failure({
            core::ErrorCategory::invalid_argument, "resource.renderer_not_initialized",
            "ResourceManager requires an initialized PixelArtRenderer."});
    }
    renderer_ = &renderer;
    renderer.resources_ = this;
    return core::Result<void>::success();
}

void ResourceManager::shutdown() noexcept
{
    if (renderer_ == nullptr) {
        return;
    }
    for (const auto& entry : entries_) {
        if (entry.references > 0) {
            renderer_->discard_texture(entry.resource.texture);
        }
    }
    renderer_->resources_ = nullptr;
    detach_renderer();
}

void ResourceManager::detach_renderer() noexcept
{
    for (auto& entry : entries_) {
        entry.resource = {};
        entry.references = 0;
    }
    renderer_ = nullptr;
}

bool ResourceManager::is_initialized() const noexcept
{
    return renderer_ != nullptr;
}

core::Result<ResourceId> ResourceManager::load_texture(
    std::string_view name, const std::filesystem::path& path)
{
    if (renderer_ == nullptr) {
        return core::Result<ResourceId>::failure(resource_error(
            core::ErrorCategory::internal, "resource.not_initialized",
            name, path, "ResourceManager is not initialized."));
    }
    if (name.empty() || path.empty()) {
        return core::Result<ResourceId>::failure(resource_error(
            core::ErrorCategory::invalid_argument, "resource.request_invalid",
            name, path, "name and path must not be empty."));
    }

    std::error_code ec;
    auto resolved = std::filesystem::weakly_canonical(path, ec);
    if (ec) {
        resolved = path;
    }

    std::size_t index = entries_.size();
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        const Entry& entry = entries_[i];
        const bool same_name = entry.name == name;
        if (same_name) {
            index = i;
        }
        if (entry.references == 0) {
            continue;
        }
        std::error_code ignored;
        const bool same_file = entry.path == resolved ||
            std::filesystem::equivalent(entry.path, resolved, ignored);
        if (same_name != same_file) {
            return core::Result<ResourceId>::failure(resource_error(
                core::ErrorCategory::already_exists, "resource.conflict", name, path,
                same_name ? "the name is loaded from a different file."
                          : "the file is already loaded under another name."));
        }
        if (same_name) {
            ++entries_[i].references;
            return core::Result<ResourceId>::success({i + 1U});
        }
    }

    const auto image = load_png(name, resolved);
    if (!image) {
        return core::Result<ResourceId>::failure(image.error());
    }
    const auto created = renderer_->create_texture(
        image.value().width, image.value().height, image.value().rgba);
    if (!created) {
        return core::Result<ResourceId>::failure(resource_error(
            created.error().category, created.error().code,
            name, path, created.error().message));
    }

    Entry loaded{std::string{name}, std::move(resolved),
                 {created.value(), image.value().width, image.value().height}, 1};
    if (index == entries_.size()) {
        entries_.push_back(std::move(loaded));
    } else {
        entries_[index] = std::move(loaded);
    }
    return core::Result<ResourceId>::success({index + 1U});
}

core::Result<TextureResource> ResourceManager::texture(ResourceId id) const
{
    if (reference_count(id) == 0) {
        return core::Result<TextureResource>::failure(unknown_id());
    }
    return core::Result<TextureResource>::success(entries_[id.value - 1U].resource);
}

core::Result<void> ResourceManager::release(ResourceId id)
{
    if (reference_count(id) == 0) {
        return core::Result<void>::failure(unknown_id());
    }
    Entry& entry = entries_[id.value - 1U];
    if (entry.references == 1) {
        const auto destroyed = renderer_->destroy_texture(entry.resource.texture);
        // Not found means the caller destroyed the handle directly.
        if (!destroyed && destroyed.error().code != "renderer.texture_not_found") {
            return destroyed;
        }
        entry.resource = {};
    }
    --entry.references;
    return core::Result<void>::success();
}

std::size_t ResourceManager::reference_count(ResourceId id) const noexcept
{
    if (!id.is_valid() || id.value > entries_.size()) {
        return 0;
    }
    return entries_[id.value - 1U].references;
}

std::size_t ResourceManager::loaded_count() const noexcept
{
    return static_cast<std::size_t>(std::count_if(
        entries_.begin(), entries_.end(),
        [](const Entry& entry) { return entry.references > 0; }));
}

core::Result<std::filesystem::path> executable_directory()
{
    const char* base = SDL_GetBasePath();
    if (base == nullptr) {
        return core::Result<std::filesystem::path>::failure({
            core::ErrorCategory::io, "resource.base_path_unavailable",
            std::string{"Could not find the program directory: "} + SDL_GetError()});
    }
    const std::string_view text{base};
    return core::Result<std::filesystem::path>::success(
        std::filesystem::path{std::u8string{text.begin(), text.end()}});
}

} // namespace retroforge::engine
