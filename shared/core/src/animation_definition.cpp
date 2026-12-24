#include <retroforge/core/animation_definition.hpp>

#include <retroforge/core/json_asset_definition_codec.hpp>

#include <algorithm>
#include <cctype>
#include <limits>
#include <unordered_set>

#include <nlohmann/json.hpp>

namespace retroforge::core {
namespace {

using Json = nlohmann::ordered_json;
using Definition = std::shared_ptr<const AssetDefinition>;

// Indexed by the enum values.
constexpr const char* direction_names[]{"forward", "reverse", "ping_pong"};
constexpr const char* completion_names[]{
    "hold_last_frame", "return_to_first_frame", "hide"};

Error invalid(std::string code, std::string message) {
    return {ErrorCategory::invalid_argument, std::move(code), std::move(message)};
}

Error unreadable(std::string message) {
    return {ErrorCategory::serialization, "invalid_animation", std::move(message)};
}

bool blank(const std::string& value) {
    return std::all_of(value.begin(), value.end(), [](unsigned char ch) {
        return std::isspace(ch) != 0;
    });
}

template <typename Enum, std::size_t Count>
bool read_enum(const Json& object, const char* key,
               const char* const (&names)[Count], Enum& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_string()) {
        return false;
    }
    const auto text = it->get<std::string>();
    for (std::size_t index = 0; index < Count; ++index) {
        if (text == names[index]) {
            output = static_cast<Enum>(index);
            return true;
        }
    }
    return false;
}

bool read_frame(const Json& object, AnimationFrame& frame) {
    if (!object.is_object()) {
        return false;
    }
    const auto sprite = object.find("sprite_id");
    const auto duration = object.find("duration_ms");
    if (sprite == object.end() || !sprite->is_string() ||
        duration == object.end() || !duration->is_number_unsigned() ||
        duration->get<std::uint64_t>() > std::numeric_limits<std::uint32_t>::max()) {
        return false;
    }
    const auto id = AssetId::parse(sprite->get<std::string>());
    if (!id) {
        return false;
    }
    frame.sprite_id = id.value();
    frame.duration_ms = duration->get<std::uint32_t>();

    const auto events = object.find("events");
    if (events == object.end()) {
        return true;
    }
    if (!events->is_array()) {
        return false;
    }
    for (const auto& event : *events) {
        if (!event.is_string()) {
            return false;
        }
        frame.events.push_back(event.get<std::string>());
    }
    return true;
}

} // namespace

Result<void> AnimationDefinition::validate() const {
    if (const auto common = metadata().validate(); !common) {
        return common;
    }
    const auto fail = [](const char* code, const char* message) {
        return Result<void>::failure(invalid(code, message));
    };
    if (kind() != AssetKind::animation) {
        return fail("invalid_asset_kind",
                    "An animation definition must have the animation kind.");
    }
    if (data_.frames.empty()) {
        return fail("no_animation_frames", "An animation needs at least one frame.");
    }
    if (static_cast<std::size_t>(data_.direction) >= std::size(direction_names) ||
        static_cast<std::size_t>(data_.completion) >= std::size(completion_names)) {
        return fail("invalid_animation_playback",
                    "Animation direction or completion behaviour is unknown.");
    }

    std::unordered_set<AssetId> listed;
    for (const auto& dependency : metadata().dependencies) {
        if (dependency.role == animation_sprite_role) {
            listed.insert(dependency.asset_id);
        }
    }
    std::unordered_set<AssetId> used;
    for (const auto& frame : data_.frames) {
        if (!listed.contains(frame.sprite_id)) {
            return fail("missing_animation_sprite",
                        "Every frame sprite must be listed as a sprite dependency.");
        }
        used.insert(frame.sprite_id);
        if (frame.duration_ms == 0) {
            return fail("invalid_frame_duration", "Frame durations must be positive.");
        }
        std::unordered_set<std::string_view> events;
        for (const auto& event : frame.events) {
            if (blank(event) || !events.insert(event).second) {
                return fail("invalid_frame_event",
                            "Frame event names must be non-blank and unique in a frame.");
            }
        }
    }
    if (used.size() != listed.size()) {
        return fail("unused_animation_sprite",
                    "Every sprite dependency must be used by a frame.");
    }
    return Result<void>::success();
}

ValidationResult AnimationDefinitionValidator::validate(const AssetDefinition& asset) const {
    ValidationResult result;
    const auto* animation = dynamic_cast<const AnimationDefinition*>(&asset);
    if (animation == nullptr || !animation->metadata().validate()) {
        return result;
    }
    if (const auto valid = animation->validate(); !valid) {
        ValidationMessage message;
        message.code = "asset.animation." + valid.error().code;
        message.message = valid.error().message;
        message.asset_id = animation->id();
        message.object_type = "AnimationDefinition";
        result.add(std::move(message));
    }
    return result;
}

ValidationResult AnimationReferenceValidator::validate(const AssetRegistry& registry) const {
    ValidationResult result;
    auto assets = registry.enumerate();
    std::sort(assets.begin(), assets.end(), [](const auto& lhs, const auto& rhs) {
        return lhs->id() < rhs->id();
    });
    for (const auto& asset : assets) {
        if (asset->kind() != AssetKind::animation) {
            continue;
        }
        for (const auto& dependency : asset->metadata().dependencies) {
            if (dependency.role != animation_sprite_role) {
                continue;
            }
            const auto target = registry.find(dependency.asset_id);
            if (!target || target.value()->kind() == AssetKind::sprite) {
                continue;
            }
            ValidationMessage message;
            message.code = "project.animation.not_a_sprite";
            message.message = "Animation frame asset " +
                dependency.asset_id.to_string() + " is not a sprite.";
            message.asset_id = asset->id();
            message.object_type = "AssetDependency";
            message.field_path = "dependencies";
            result.add(std::move(message));
        }
    }
    return result;
}

AssetKind JsonAnimationDefinitionCodec::supported_kind() const noexcept {
    return AssetKind::animation;
}

Result<std::string> JsonAnimationDefinitionCodec::serialize(
    const AssetDefinition& definition) const {
    const auto* animation = dynamic_cast<const AnimationDefinition*>(&definition);
    if (animation == nullptr) {
        return Result<std::string>::failure(
            unreadable("The asset is not an animation definition."));
    }
    if (const auto valid = animation->validate(); !valid) {
        return Result<std::string>::failure(unreadable(valid.error().message));
    }
    const auto envelope = JsonAssetDefinitionCodec{AssetKind::animation}.serialize(definition);
    if (!envelope) {
        return envelope;
    }
    const AnimationData& data = animation->data();
    Json frames = Json::array();
    for (const auto& frame : data.frames) {
        frames.push_back({{"sprite_id", frame.sprite_id.to_string()},
                          {"duration_ms", frame.duration_ms},
                          {"events", frame.events}});
    }
    Json document = Json::parse(envelope.value());
    document["asset"]["animation"] = {
        {"loop", data.loop},
        {"direction", direction_names[static_cast<std::size_t>(data.direction)]},
        {"completion", completion_names[static_cast<std::size_t>(data.completion)]},
        {"frames", std::move(frames)}};
    try {
        return Result<std::string>::success(document.dump(2));
    } catch (const nlohmann::json::exception& exception) {
        // Event names that are not valid UTF-8.
        return Result<std::string>::failure({ErrorCategory::serialization, "invalid_text",
            std::string("Unable to write asset JSON: ") + exception.what()});
    }
}

Result<Definition> JsonAnimationDefinitionCodec::deserialize(
    std::string_view serialized) const {
    // Validates the document and envelope, so the parse below cannot fail.
    const auto envelope =
        JsonAssetDefinitionCodec{AssetKind::animation}.deserialize(serialized);
    if (!envelope) {
        return envelope;
    }
    const Json document = Json::parse(serialized.begin(), serialized.end());
    const Json& asset = document.at("asset");
    const auto found = asset.find("animation");
    if (found == asset.end() || !found->is_object()) {
        return Result<Definition>::failure(unreadable("The asset has no animation object."));
    }
    AnimationData data;
    const auto loop = found->find("loop");
    const auto frames = found->find("frames");
    if (loop == found->end() || !loop->is_boolean() ||
        frames == found->end() || !frames->is_array() ||
        !read_enum(*found, "direction", direction_names, data.direction) ||
        !read_enum(*found, "completion", completion_names, data.completion)) {
        return Result<Definition>::failure(
            unreadable("An animation field is missing or invalid."));
    }
    data.loop = loop->get<bool>();
    for (const auto& entry : *frames) {
        AnimationFrame frame;
        if (!read_frame(entry, frame)) {
            return Result<Definition>::failure(
                unreadable("An animation frame is missing or invalid."));
        }
        data.frames.push_back(std::move(frame));
    }
    auto animation = std::make_shared<AnimationDefinition>(
        envelope.value()->metadata(), std::move(data));
    if (const auto valid = animation->validate(); !valid) {
        return Result<Definition>::failure(unreadable(valid.error().message));
    }
    return Result<Definition>::success(std::move(animation));
}

} // namespace retroforge::core
