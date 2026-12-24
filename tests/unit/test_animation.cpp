#include <retroforge/core/animation_definition.hpp>
#include <retroforge/core/built_in_validators.hpp>
#include <retroforge/core/sprite_definition.hpp>

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <string>

using namespace retroforge::core;

namespace {

AssetMetadata metadata(AssetKind kind)
{
    AssetMetadata result;
    result.id = AssetId::generate().value();
    result.kind = kind;
    result.display_name = "Walk";
    return result;
}

AnimationDefinition walk()
{
    const auto first = AssetId::generate().value();
    const auto second = AssetId::generate().value();
    auto info = metadata(AssetKind::animation);
    info.dependencies = {{first, "sprite"}, {second, "sprite"}};
    return {info,
            {{{first, 100, {"step", "dust"}}, {second, 1, {}}, {first, 4000000000U, {}}},
             false, PlaybackDirection::ping_pong, CompletionBehavior::hide}};
}

std::string replaced(std::string text, const std::string& from, const std::string& to)
{
    const auto at = text.find(from);
    REQUIRE(at != std::string::npos);
    return text.replace(at, from.size(), to);
}

} // namespace

TEST_CASE("Animation definitions round trip through JSON")
{
    const JsonAnimationDefinitionCodec codec;
    for (const auto direction : {PlaybackDirection::forward, PlaybackDirection::reverse,
                                 PlaybackDirection::ping_pong}) {
        for (const auto completion : {CompletionBehavior::hold_last_frame,
                                      CompletionBehavior::return_to_first_frame,
                                      CompletionBehavior::hide}) {
            auto data = walk().data();
            data.direction = direction;
            data.completion = completion;
            data.loop = direction == PlaybackDirection::forward;
            const AnimationDefinition original{walk().metadata(), {}};
            auto info = original.metadata();
            info.dependencies = {{data.frames[0].sprite_id, "sprite"},
                                 {data.frames[1].sprite_id, "sprite"}};

            const auto text = codec.serialize(AnimationDefinition{info, data});
            REQUIRE(text);
            const auto restored = codec.deserialize(text.value());
            REQUIRE(restored);
            const auto loaded =
                std::dynamic_pointer_cast<const AnimationDefinition>(restored.value());
            REQUIRE(loaded);
            REQUIRE(loaded->metadata() == info);
            REQUIRE(loaded->data() == data);
        }
    }
}

TEST_CASE("Malformed animation documents are rejected")
{
    const JsonAnimationDefinitionCodec codec;
    const auto text = codec.serialize(walk()).value();

    for (const std::string duration : {"0", "-1", "1.5", "4294967296", "\"1\""}) {
        REQUIRE_FALSE(codec.deserialize(replaced(
            text, "\"duration_ms\": 100", "\"duration_ms\": " + duration)));
    }
    REQUIRE_FALSE(codec.deserialize(replaced(text, "ping_pong", "sideways")));
    REQUIRE_FALSE(codec.deserialize(replaced(text, "\"hide\"", "\"vanish\"")));
    REQUIRE_FALSE(codec.deserialize(replaced(text, "\"loop\": false", "\"loop\": 0")));
    REQUIRE_FALSE(codec.deserialize(replaced(text, "\"frames\"", "\"frmes\"")));
    REQUIRE_FALSE(codec.deserialize(replaced(text, "\"sprite_id\"", "\"sprite\"")));
    REQUIRE_FALSE(codec.deserialize(replaced(text, "\"step\"", "7")));
    REQUIRE_FALSE(codec.deserialize("not json"));
    // Events may be left out.
    REQUIRE(codec.deserialize(replaced(text, "\"events\": []", "\"unused\": []")));
}

TEST_CASE("Invalid animation definitions are rejected")
{
    const auto good = walk();
    REQUIRE(good.validate());
    const auto code = [&](const auto& change) {
        auto info = good.metadata();
        auto data = good.data();
        change(info, data);
        const auto result = AnimationDefinition{info, data}.validate();
        REQUIRE_FALSE(result);
        return result.error().code;
    };

    REQUIRE(code([](auto&, auto& d) { d.frames.clear(); }) == "no_animation_frames");
    REQUIRE(code([](auto&, auto& d) { d.frames[1].duration_ms = 0; }) ==
            "invalid_frame_duration");
    REQUIRE(code([](auto& m, auto&) { m.dependencies.pop_back(); }) ==
            "missing_animation_sprite");
    REQUIRE(code([](auto& m, auto&) { m.dependencies[0].role = "texture"; }) ==
            "missing_animation_sprite");
    REQUIRE(code([](auto& m, auto&) {
        m.dependencies.push_back({AssetId::generate().value(), "sprite"});
    }) == "unused_animation_sprite");
    REQUIRE(code([](auto&, auto& d) { d.frames[0].events = {" "}; }) ==
            "invalid_frame_event");
    REQUIRE(code([](auto&, auto& d) { d.frames[0].events = {"a", "a"}; }) ==
            "invalid_frame_event");

    auto data = good.data();
    data.frames[0].events = {"\xff"};
    const auto written = JsonAnimationDefinitionCodec{}.serialize(
        AnimationDefinition{good.metadata(), data});
    REQUIRE_FALSE(written);
    REQUIRE(written.error().code == "invalid_text");
}

TEST_CASE("Animation problems are reported by the validation framework")
{
    const auto good = walk();
    auto data = good.data();
    data.frames[0].duration_ms = 0;
    const auto result = ValidationRunner::validate_asset(
        std::make_shared<AnimationDefinition>(good.metadata(), data),
        {std::make_shared<AnimationDefinitionValidator>()});
    REQUIRE(result.size() == 1);
    REQUIRE(result.messages()[0].code == "asset.animation.invalid_frame_duration");
    REQUIRE(result.messages()[0].asset_id == good.id());

    // One sprite reference names a texture and the other names nothing.
    auto texture = metadata(AssetKind::sprite);
    texture.id = good.data().frames[0].sprite_id;
    texture.kind = AssetKind::texture;
    AssetRegistry registry;
    REQUIRE(registry.register_asset(std::make_shared<AnimationDefinition>(good)));
    REQUIRE(registry.register_asset(std::make_shared<SpriteDefinition>(texture, SpriteData{})));

    const auto project = ValidationRunner::validate_project(registry, {},
        {std::make_shared<AssetDependencyGraphValidator>(),
         std::make_shared<AnimationReferenceValidator>()});
    REQUIRE(project.size() == 2);
    REQUIRE(project.messages()[0].code == "project.dependency.missing");
    REQUIRE(project.messages()[1].code == "project.animation.not_a_sprite");
}
