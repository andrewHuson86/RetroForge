#pragma once

#include <retroforge/core/result.hpp>
#include <retroforge/engine/pixel_art_renderer.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace retroforge::engine {

// Shared by every resource kind. An id stays bound to its name for the life of
// the manager, including across unload, reload and reinitialization.
struct ResourceId {
    std::uint64_t value{};

    [[nodiscard]] bool is_valid() const noexcept { return value != 0; }
    friend bool operator==(const ResourceId&, const ResourceId&) = default;
};

struct TextureResource {
    TextureHandle texture;
    int width{};
    int height{};
};

// Loads and reference-counts resources. Drawing stays in PixelArtRenderer.
// Either object may be shut down or destroyed first.
class ResourceManager {
public:
    ResourceManager() = default;
    ~ResourceManager();

    ResourceManager(const ResourceManager&) = delete;
    ResourceManager& operator=(const ResourceManager&) = delete;
    ResourceManager(ResourceManager&&) = delete;
    ResourceManager& operator=(ResourceManager&&) = delete;

    [[nodiscard]] core::Result<void> initialize(PixelArtRenderer& renderer);
    void shutdown() noexcept;
    [[nodiscard]] bool is_initialized() const noexcept;

    // Each success adds one reference. A loaded resource is not read again.
    [[nodiscard]] core::Result<ResourceId> load_texture(
        std::string_view name,
        const std::filesystem::path& path);
    [[nodiscard]] core::Result<TextureResource> texture(ResourceId id) const;
    // Removes one reference and unloads at zero. Fails, changing nothing, if
    // the last reference is queued for drawing in the open frame.
    [[nodiscard]] core::Result<void> release(ResourceId id);

    [[nodiscard]] std::size_t reference_count(ResourceId id) const noexcept;
    [[nodiscard]] std::size_t loaded_count() const noexcept;

private:
    friend class PixelArtRenderer;

    struct Entry {
        std::string name;
        std::filesystem::path path;
        TextureResource resource;
        std::size_t references{};
    };

    void detach_renderer() noexcept; // The renderer is destroying its textures.

    PixelArtRenderer* renderer_{};
    std::vector<Entry> entries_; // Never erased: id is index + 1.
};

// The directory holding the running program, for locating shipped assets.
[[nodiscard]] core::Result<std::filesystem::path> executable_directory();

} // namespace retroforge::engine
