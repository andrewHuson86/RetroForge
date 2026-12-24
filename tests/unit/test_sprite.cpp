#include <retroforge/engine/sprite.hpp>
#include <retroforge/engine/window_system.hpp>

#include <SDL3/SDL.h>
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace retroforge;
using core::SpriteData;
using core::SpriteDefinition;
using engine::make_sprite_command;
using engine::TextureResource;

namespace {

core::AssetMetadata metadata(const core::AssetId& texture)
{
    core::AssetMetadata result;
    result.id = core::AssetId::generate().value();
    result.kind = core::AssetKind::sprite;
    result.display_name = "Hero";
    result.dependencies = {{texture, "texture"}};
    return result;
}

SpriteDefinition sprite(const SpriteData& data)
{
    return {metadata(core::AssetId::generate().value()), data};
}

const TextureResource sheet{{1}, 32, 16};

} // namespace

TEST_CASE("A sprite selects the whole image or a sheet region")
{
    const auto whole = make_sprite_command(sprite({}), sheet, {10, 20}, 4);
    REQUIRE(whole);
    REQUIRE(whole.value().source == core::RectI{0, 0, 32, 16});
    REQUIRE(whole.value().destination == core::RectI{10, 20, 32, 16});
    REQUIRE(whole.value().layer == 4);

    const auto region = make_sprite_command(sprite({{16, 0, 16, 16}}), sheet, {0, 0});
    REQUIRE(region.value().source == core::RectI{16, 0, 16, 16});
    REQUIRE(region.value().destination == core::RectI{0, 0, 16, 16});

    for (const core::RectI source : {core::RectI{17, 0, 16, 16}, core::RectI{0, 1, 16, 16}}) {
        REQUIRE(make_sprite_command(sprite({source}), sheet, {}).error().code ==
                "sprite.source_out_of_bounds");
    }
    REQUIRE_FALSE(make_sprite_command(sprite({}), {}, {}));
}

TEST_CASE("Sprite size, origin, offset and flip decide the destination")
{
    SpriteData data{{0, 0, 16, 16}, {48, 32}, {8, 30}, {3, -2}};
    const auto plain = make_sprite_command(sprite(data), sheet, {100, 90});
    REQUIRE(plain.value().destination == core::RectI{95, 58, 48, 32});
    REQUIRE_FALSE(plain.value().flip_horizontal);

    data.flip_horizontal = true;
    const auto mirrored = make_sprite_command(sprite(data), sheet, {100, 90});
    REQUIRE(mirrored.value().destination == core::RectI{57, 58, 48, 32});
    REQUIRE(mirrored.value().flip_horizontal);

    data.flip_vertical = true;
    const auto both = make_sprite_command(sprite(data), sheet, {100, 90});
    REQUIRE(both.value().destination == core::RectI{57, 90, 48, 32});
    REQUIRE(both.value().flip_vertical);
}

TEST_CASE("Invalid sprite definitions are rejected")
{
    REQUIRE_FALSE(sprite({{0, 0, 16, 0}}).validate());
    REQUIRE_FALSE(sprite({{-1, 0, 16, 16}}).validate());
    REQUIRE_FALSE(sprite({{}, {16, 0}}).validate());
    REQUIRE_FALSE(sprite({{}, {-1, -1}}).validate());

    auto no_texture = metadata(core::AssetId::generate().value());
    no_texture.dependencies.clear();
    REQUIRE_FALSE(SpriteDefinition{no_texture, {}}.validate());

    auto two = metadata(core::AssetId::generate().value());
    two.dependencies.push_back({core::AssetId::generate().value(), "texture"});
    REQUIRE_FALSE(SpriteDefinition{two, {}}.validate());
}

TEST_CASE("Sprite problems are reported by the validation framework")
{
    const std::vector<std::shared_ptr<const core::IObjectValidator>> validators{
        std::make_shared<core::SpriteDefinitionValidator>()};
    const auto check = [&](const SpriteDefinition& definition) {
        return core::ValidationRunner::validate_asset(
            std::make_shared<SpriteDefinition>(definition), validators);
    };

    REQUIRE(check(sprite({})).empty());

    const auto bad = sprite({{0, 0, 16, 0}});
    const auto result = check(bad);
    REQUIRE(result.size() == 1);
    REQUIRE_FALSE(result.can_compile());
    REQUIRE(result.messages()[0].code == "asset.sprite.invalid_sprite_source");
    REQUIRE(result.messages()[0].asset_id == bad.id());

    // Left to AssetMetadataValidator, so it is not reported twice.
    auto unnamed = metadata(core::AssetId::generate().value());
    unnamed.display_name.clear();
    REQUIRE(check({unnamed, {}}).empty());
}

TEST_CASE("Serializing text that is not UTF-8 fails without throwing")
{
    auto invalid = metadata(core::AssetId::generate().value());
    invalid.display_name = "Hero \xff";
    const auto written = core::JsonSpriteDefinitionCodec{}.serialize(
        SpriteDefinition{invalid, {}});
    REQUIRE_FALSE(written);
    REQUIRE(written.error().code == "invalid_text");
}

TEST_CASE("Sprite definitions round trip through JSON")
{
    const SpriteData data{{16, 0, 16, 16}, {32, 32}, {16, 31}, {-2, 5}, true, true};
    const auto original = sprite(data);
    const core::JsonSpriteDefinitionCodec codec;

    const auto text = codec.serialize(original);
    REQUIRE(text);
    const auto restored = codec.deserialize(text.value());
    REQUIRE(restored);
    const auto loaded = std::dynamic_pointer_cast<const SpriteDefinition>(restored.value());
    REQUIRE(loaded);
    REQUIRE(loaded->metadata() == original.metadata());
    REQUIRE(loaded->data() == data);

    auto broken = text.value();
    broken.replace(broken.find("\"origin\""), 8, "\"origni\"");
    REQUIRE_FALSE(codec.deserialize(broken));
    REQUIRE_FALSE(codec.deserialize("not json"));
}

TEST_CASE("Drawn sprites show the selected region, flipping, scaling and transparency")
{
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
    SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "software", SDL_HINT_OVERRIDE);
    engine::WindowSystem window;
    REQUIRE(window.initialize());
    int count = 0;
    SDL_Window** windows = SDL_GetWindows(&count);
    REQUIRE(count == 1);
    SDL_Renderer* sdl = SDL_GetRenderer(windows[0]);
    SDL_free(windows);
    int width = 0;
    int height = 0;
    REQUIRE(SDL_GetRenderOutputSize(sdl, &width, &height));

    engine::PixelArtRenderer renderer;
    REQUIRE(renderer.initialize(window, {width, height, true})); // One to one.

    // Left region is blue. Right region: red, green / transparent, white.
    const std::vector<std::uint8_t> pixels{
        0, 0, 255, 255,  0, 0, 255, 255,  255, 0, 0, 255,  0, 255, 0, 255,
        0, 0, 255, 255,  0, 0, 255, 255,  0, 0, 0, 0,      255, 255, 255, 255};
    const auto texture = renderer.create_texture(4, 2, pixels);
    REQUIRE(texture);
    const TextureResource resource{texture.value(), 4, 2};

    REQUIRE(renderer.begin_frame({10, 20, 30, 255}));
    const auto draw = [&](const SpriteData& data, core::Vec2i position) {
        const auto command = make_sprite_command(sprite(data), resource, position);
        REQUIRE(command);
        REQUIRE(renderer.draw_sprite(command.value()));
    };
    const core::RectI region{2, 0, 2, 2};
    draw({region, {4, 4}}, {0, 0});
    draw({region, {4, 4}, {}, {}, true, false}, {20, 0}); // Mirrored left of 20.
    draw({region, {4, 4}, {}, {}, false, true}, {30, 10}); // Mirrored above 10.
    REQUIRE(renderer.present());

    const std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> output{
        SDL_RenderReadPixels(sdl, nullptr), &SDL_DestroySurface};
    REQUIRE(output);
    const auto at = [&](int x, int y) {
        Uint8 r = 0, g = 0, b = 0, a = 0;
        REQUIRE(SDL_ReadSurfacePixel(output.get(), x, y, &r, &g, &b, &a));
        return std::to_string(r) + "," + std::to_string(g) + "," + std::to_string(b);
    };
    const std::string red = "255,0,0", green = "0,255,0", white = "255,255,255";
    const std::string clear = "10,20,30";

    REQUIRE(at(1, 1) == red);
    REQUIRE(at(2, 1) == green);
    REQUIRE(at(1, 3) == clear);
    REQUIRE(at(3, 3) == white);
    REQUIRE(at(4, 1) == clear); // Ends at the display size.

    REQUIRE(at(16, 1) == green);
    REQUIRE(at(19, 1) == red);
    REQUIRE(at(16, 3) == white);
    REQUIRE(at(19, 3) == clear);

    REQUIRE(at(31, 7) == clear);
    REQUIRE(at(33, 7) == white);
    REQUIRE(at(31, 9) == red);
    REQUIRE(at(33, 9) == green);
}
