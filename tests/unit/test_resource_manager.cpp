#include <retroforge/engine/resource_manager.hpp>
#include <retroforge/engine/window_system.hpp>

#include <retroforge/core/identifiers.hpp>

#include <SDL3/SDL.h>
#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <string>

using retroforge::engine::PixelArtRenderer;
using retroforge::engine::ResourceId;
using retroforge::engine::ResourceManager;
using retroforge::engine::WindowSystem;
namespace fs = std::filesystem;

namespace {

struct TempDir {
    // Unique, because CTest may run test cases in parallel.
    fs::path path = fs::temp_directory_path() /
        ("retroforge-res-" + retroforge::core::AssetId::generate().value().to_string());
    TempDir() { fs::create_directories(path); }
    ~TempDir() { std::error_code ec; fs::remove_all(path, ec); }

    fs::path png(const char* file) const
    {
        const auto result = path / file;
        SDL_Surface* surface = SDL_CreateSurface(3, 2, SDL_PIXELFORMAT_RGB24);
        REQUIRE(surface != nullptr);
        REQUIRE(SDL_SavePNG(surface, result.string().c_str()));
        SDL_DestroySurface(surface);
        return result;
    }
};

void start(WindowSystem& window, PixelArtRenderer& renderer)
{
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
    SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "software", SDL_HINT_OVERRIDE);
    REQUIRE(window.initialize());
    REQUIRE(renderer.initialize(window));
}

} // namespace

TEST_CASE("Repeated texture requests share one load and are reference counted")
{
    TempDir dir;
    WindowSystem window;
    PixelArtRenderer renderer;
    start(window, renderer);
    ResourceManager resources;
    REQUIRE(resources.initialize(renderer));
    const auto file = dir.png("a.png");

    const auto first = resources.load_texture("a", file);
    REQUIRE(first);
    const auto loaded = resources.texture(first.value());
    REQUIRE(loaded);
    REQUIRE(loaded.value().width == 3);
    REQUIRE(loaded.value().height == 2);

    // The file is gone, so success proves it was not read again.
    const auto spelled_differently = dir.path / "." / "a.png";
    fs::remove(file);
    const auto second = resources.load_texture("a", spelled_differently);
    REQUIRE(second);
    REQUIRE(second.value() == first.value());
    REQUIRE(resources.reference_count(first.value()) == 2);
    REQUIRE(resources.loaded_count() == 1);

    REQUIRE(resources.release(first.value()));
    REQUIRE(resources.texture(first.value()));
    REQUIRE(resources.release(first.value()));
    REQUIRE(resources.loaded_count() == 0);
    REQUIRE_FALSE(resources.texture(first.value()));
    REQUIRE_FALSE(resources.release(first.value()));
    REQUIRE_FALSE(renderer.destroy_texture(loaded.value().texture));

    dir.png("a.png");
    const auto again = resources.load_texture("a", file);
    REQUIRE(again);
    REQUIRE(again.value() == first.value());
    REQUIRE_FALSE(resources.texture(again.value()).value().texture ==
                  loaded.value().texture);
}

TEST_CASE("Resource errors name the resource and path")
{
    TempDir dir;
    WindowSystem window;
    PixelArtRenderer renderer;
    ResourceManager resources;
    REQUIRE_FALSE(resources.initialize(renderer));
    start(window, renderer);
    REQUIRE(resources.initialize(renderer));
    ResourceManager second;
    REQUIRE_FALSE(second.initialize(renderer));

    std::ofstream(dir.path / "bad.png") << "not a png";
    for (const auto* file : {"missing.png", "bad.png"}) {
        const auto result = resources.load_texture("hero", dir.path / file);
        REQUIRE_FALSE(result);
        REQUIRE(result.error().message.find("hero") != std::string::npos);
        REQUIRE(result.error().message.find(file) != std::string::npos);
    }
    REQUIRE(resources.loaded_count() == 0);

    const auto a = dir.png("a.png");
    const auto b = dir.png("b.png");
    REQUIRE(resources.load_texture("a", a));
    REQUIRE(resources.load_texture("a", b).error().code == "resource.conflict");
    REQUIRE(resources.load_texture("b", a).error().code == "resource.conflict");
}

TEST_CASE("A queued texture is not released, but shutdown still frees it")
{
    TempDir dir;
    WindowSystem window;
    PixelArtRenderer renderer;
    start(window, renderer);
    ResourceManager resources;
    REQUIRE(resources.initialize(renderer));
    const auto id = resources.load_texture("a", dir.png("a.png")).value();
    const auto texture = resources.texture(id).value().texture;

    REQUIRE(renderer.begin_frame());
    REQUIRE(renderer.draw_sprite({texture, {}, {0, 0, 3, 2}}));
    REQUIRE_FALSE(resources.release(id));
    REQUIRE(resources.reference_count(id) == 1);

    resources.shutdown();
    REQUIRE(renderer.present());
    REQUIRE_FALSE(renderer.destroy_texture(texture));
}

TEST_CASE("Renderer or window may shut down before the resource manager")
{
    TempDir dir;
    const auto file = dir.png("a.png");
    ResourceManager resources; // Declared first, so destroyed last.
    WindowSystem window;
    ResourceId previous;
    {
        PixelArtRenderer renderer;
        start(window, renderer);
        REQUIRE(resources.initialize(renderer));
        previous = resources.load_texture("a", file).value();
    } // Renderer destroyed.
    REQUIRE_FALSE(resources.is_initialized());
    REQUIRE(resources.reference_count(previous) == 0);
    window.shutdown();

    PixelArtRenderer renderer;
    start(window, renderer);
    REQUIRE(resources.initialize(renderer));
    REQUIRE(resources.load_texture("a", file).value() == previous);
    window.shutdown();
    REQUIRE_FALSE(resources.is_initialized());
    REQUIRE_FALSE(resources.load_texture("a", file));
}

TEST_CASE("A destroyed resource manager leaves the renderer usable")
{
    TempDir dir;
    WindowSystem window;
    PixelArtRenderer renderer;
    start(window, renderer);
    {
        ResourceManager resources;
        REQUIRE(resources.initialize(renderer));
        REQUIRE(resources.load_texture("a", dir.png("a.png")));
    }
    ResourceManager next;
    REQUIRE(next.initialize(renderer));
}
