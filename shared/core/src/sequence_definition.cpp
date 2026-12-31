#include <retroforge/core/sequence_definition.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/dialogue_definition.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>

#include <limits>
#include <set>

#include <nlohmann/json.hpp>

namespace retroforge::core {
namespace {

using Done = Result<void>;
using Json = nlohmann::ordered_json;
using Definition = std::shared_ptr<const AssetDefinition>;
using Type = SequenceElementType;

constexpr const char* type_names[] = {"background", "sprite", "animation", "text"};

Done reject(const char* code, const char* message) {
    return Done::failure({ErrorCategory::invalid_argument, code, message});
}

Error unreadable(std::string message) {
    return {ErrorCategory::serialization, "invalid_sequence_data", std::move(message)};
}

bool blank(const std::string& text) {
    return text.find_first_not_of(" \t\r\n") == std::string::npos;
}

bool null_id(const std::optional<AssetId>& id) { return id && id->is_null(); }

bool valid_element(const SequenceElement& element) {
    if (element.type > Type::text || element.move_to.has_value() != (element.move_ms > 0)) {
        return false;
    }
    if (element.type == Type::text) return !blank(element.text) && !element.asset;
    return element.asset && !element.asset->is_null() && element.text.empty() &&
           element.characters_per_second == 0;
}

ValidationMessage diagnostic(const AssetDefinition& asset, const Error& error) {
    ValidationMessage message;
    message.code = "asset.sequence." + error.code;
    message.message = error.message;
    message.asset_id = asset.id();
    message.object_type = "SequenceDefinition";
    return message;
}

// Writing. Defaults are left out.
void put(Json& object, const char* key, const std::string& value) {
    if (!value.empty()) object[key] = value;
}

void put(Json& object, const char* key, std::uint32_t value) {
    if (value != 0) object[key] = value;
}

void put(Json& object, const char* key, const std::optional<AssetId>& value) {
    if (value) object[key] = value->to_string();
}

Json write_point(Vec2i point) { return {{"x", point.x}, {"y", point.y}}; }

Json write_element(const SequenceElement& element) {
    Json object = {{"type", type_names[static_cast<std::size_t>(element.type)]},
                   {"position", write_point(element.position)}};
    put(object, "asset", element.asset);
    put(object, "text", element.text);
    put(object, "characters_per_second", element.characters_per_second);
    put(object, "start_ms", element.start_ms);
    if (element.move_to) object["move_to"] = write_point(*element.move_to);
    put(object, "move_ms", element.move_ms);
    return object;
}

Json write_data(const SequenceData& data) {
    Json scenes = Json::array();
    for (const auto& scene : data.scenes) {
        Json object = {{"id", scene.id}};
        put(object, "duration_ms", scene.duration_ms);
        put(object, "transition_ms", scene.transition_ms);
        for (const auto& element : scene.elements) {
            object["elements"].push_back(write_element(element));
        }
        put(object, "event", scene.event);
        put(object, "audio", scene.audio);
        put(object, "dialogue", scene.dialogue);
        if (scene.camera) {
            Json camera = {{"center", write_point(scene.camera->center)}};
            put(camera, "transition_ms", scene.camera->transition_ms);
            object["camera"] = std::move(camera);
        }
        scenes.push_back(std::move(object));
    }
    Json result = {{"key", data.key},
                   {"skippable", data.skippable},
                   {"block_input", data.block_input}};
    put(result, "skip_event", data.skip_event);
    result["scenes"] = std::move(scenes);
    return result;
}

// Reading. Unknown members fail; absent ones keep their defaults.
bool only(const Json& object, std::initializer_list<std::string_view> allowed) {
    if (!object.is_object()) return false;
    for (const auto& [key, value] : object.items()) {
        bool found = false;
        for (const auto name : allowed) found = found || key == name;
        if (!found) return false;
    }
    return true;
}

bool read(const Json& object, const char* key, std::string& output) {
    const auto it = object.find(key);
    if (it == object.end()) return true;
    if (!it->is_string()) return false;
    output = it->get<std::string>();
    return true;
}

bool read(const Json& object, const char* key, bool& output) {
    const auto it = object.find(key);
    if (it == object.end()) return true;
    if (!it->is_boolean()) return false;
    output = it->get<bool>();
    return true;
}

bool read(const Json& object, const char* key, std::uint32_t& output) {
    const auto it = object.find(key);
    if (it == object.end()) return true;
    if (!it->is_number_unsigned() ||
        it->get<std::uint64_t>() > std::numeric_limits<std::uint32_t>::max()) {
        return false;
    }
    output = it->get<std::uint32_t>();
    return true;
}

bool read(const Json& object, const char* key, std::optional<AssetId>& output) {
    const auto it = object.find(key);
    if (it == object.end()) return true;
    if (!it->is_string()) return false;
    const auto id = AssetId::parse(it->get<std::string>());
    if (!id) return false;
    output = id.value();
    return true;
}

bool read_coordinate(const Json& value, std::int32_t& output) {
    using Limits = std::numeric_limits<std::int32_t>;
    if (!value.is_number_integer()) return false;
    // Unsigned values beyond int64 become negative here, so check them apart.
    if (value.is_number_unsigned() &&
        value.get<std::uint64_t>() > static_cast<std::uint64_t>(Limits::max())) {
        return false;
    }
    const auto number = value.get<std::int64_t>();
    if (number < Limits::min() || number > Limits::max()) return false;
    output = static_cast<std::int32_t>(number);
    return true;
}

// The member must be present.
bool read_point(const Json& object, const char* key, Vec2i& output) {
    const auto it = object.find(key);
    return it != object.end() && only(*it, {"x", "y"}) && it->contains("x") &&
           it->contains("y") && read_coordinate((*it)["x"], output.x) &&
           read_coordinate((*it)["y"], output.y);
}

template <typename Entry, typename Reader>
bool read_list(const Json& object, const char* key, std::size_t limit, std::vector<Entry>& output,
               Reader reader) {
    const auto it = object.find(key);
    if (it == object.end()) return true;
    if (!it->is_array() || it->size() > limit) return false;
    for (const auto& value : *it) {
        Entry entry{};
        if (!reader(value, entry)) return false;
        output.push_back(std::move(entry));
    }
    return true;
}

bool read_element(const Json& object, SequenceElement& element) {
    if (!only(object, {"type", "asset", "text", "characters_per_second", "position", "start_ms",
                       "move_to", "move_ms"})) {
        return false;
    }
    std::string type;
    if (!read(object, "type", type)) return false;
    bool known = false;
    for (std::size_t index = 0; index < std::size(type_names); ++index) {
        if (type == type_names[index]) {
            element.type = static_cast<Type>(index);
            known = true;
        }
    }
    if (object.contains("position") && !read_point(object, "position", element.position)) {
        return false;
    }
    if (object.contains("move_to") &&
        !read_point(object, "move_to", element.move_to.emplace())) {
        return false;
    }
    return known && read(object, "asset", element.asset) && read(object, "text", element.text) &&
           read(object, "characters_per_second", element.characters_per_second) &&
           read(object, "start_ms", element.start_ms) && read(object, "move_ms", element.move_ms);
}

bool read_scene(const Json& object, SequenceScene& scene) {
    if (!only(object, {"id", "duration_ms", "transition_ms", "elements", "event", "audio",
                       "dialogue", "camera"})) {
        return false;
    }
    if (const auto it = object.find("camera"); it != object.end()) {
        auto& camera = scene.camera.emplace();
        if (!only(*it, {"center", "transition_ms"}) ||
            !read_point(*it, "center", camera.center) ||
            !read(*it, "transition_ms", camera.transition_ms)) {
            return false;
        }
    }
    return read(object, "id", scene.id) && read(object, "duration_ms", scene.duration_ms) &&
           read(object, "transition_ms", scene.transition_ms) &&
           read_list(object, "elements", max_sequence_elements, scene.elements, read_element) &&
           read(object, "event", scene.event) && read(object, "audio", scene.audio) &&
           read(object, "dialogue", scene.dialogue);
}

bool read_data(const Json& object, SequenceData& data) {
    return only(object, {"key", "skippable", "block_input", "skip_event", "scenes"}) &&
           read(object, "key", data.key) && read(object, "skippable", data.skippable) &&
           read(object, "block_input", data.block_input) &&
           read(object, "skip_event", data.skip_event) &&
           read_list(object, "scenes", max_sequence_scenes, data.scenes, read_scene);
}

} // namespace

Result<void> SequenceDefinition::validate() const {
    if (const auto common = metadata().validate(); !common) return common;
    if (kind() != AssetKind::sequence_definition) {
        return reject("invalid_asset_kind", "A sequence needs the sequence_definition kind.");
    }
    if (blank(data_.key)) return reject("invalid_key", "A sequence needs a key.");
    if (null_id(data_.skip_event)) return reject("invalid_reference", "A reference is null.");
    if (data_.scenes.empty() || data_.scenes.size() > max_sequence_scenes) {
        return reject("invalid_scenes", "A sequence needs between 1 and 256 scenes.");
    }
    std::set<std::string> ids;
    for (const auto& scene : data_.scenes) {
        if (blank(scene.id) || !ids.insert(scene.id).second) {
            return reject("invalid_scenes", "A scene ID is blank or repeated.");
        }
        if (null_id(scene.event) || null_id(scene.audio) ||
            (!scene.dialogue.empty() && blank(scene.dialogue))) {
            return reject("invalid_reference", "A scene reference is null or blank.");
        }
        if (scene.elements.size() > max_sequence_elements) {
            return reject("invalid_element", "A scene has more than 64 elements.");
        }
        for (const auto& element : scene.elements) {
            if (!valid_element(element)) {
                return reject("invalid_element", "An element does not fit its type.");
            }
        }
    }
    return Done::success();
}

Result<void> check_sequence_references(const SequenceData& data, const AssetRegistry& registry) {
    const auto is = [&](const AssetId& id, AssetKind kind) {
        const auto found = registry.find(id);
        return found && found.value()->kind() == kind;
    };
    const auto optional_is = [&](const std::optional<AssetId>& id, AssetKind kind) {
        return !id || is(*id, kind);
    };
    const auto broken = [] { return reject("broken_reference", "A referenced asset is missing."); };
    if (!optional_is(data.skip_event, AssetKind::event_definition)) return broken();
    for (const auto& scene : data.scenes) {
        if (!optional_is(scene.event, AssetKind::event_definition) ||
            !optional_is(scene.audio, AssetKind::audio)) {
            return broken();
        }
        if (!scene.dialogue.empty()) {
            const auto found = find_dialogue_definition(registry, scene.dialogue);
            if (!found) return Done::failure(found.error());
        }
        for (const auto& element : scene.elements) {
            if (element.type == Type::text) continue;
            const AssetId& id = *element.asset;
            const bool fits = element.type == Type::animation
                                  ? is(id, AssetKind::animation)
                                  : is(id, AssetKind::texture) || is(id, AssetKind::sprite);
            if (!fits) return broken();
        }
    }
    return Done::success();
}

Result<std::shared_ptr<const SequenceDefinition>> find_sequence_definition(
    const AssetRegistry& registry, std::string_view key) {
    using Found = Result<std::shared_ptr<const SequenceDefinition>>;
    std::shared_ptr<const SequenceDefinition> match;
    for (const auto& asset : registry.enumerate()) {
        auto typed = std::dynamic_pointer_cast<const SequenceDefinition>(asset);
        if (!typed || typed->data().key != key) continue;
        if (match) {
            return Found::failure({ErrorCategory::invalid_argument, "sequence.ambiguous",
                                   "Several sequences have this key."});
        }
        match = std::move(typed);
    }
    if (!match) {
        return Found::failure({ErrorCategory::invalid_argument, "sequence.unknown",
                               "There is no sequence with this key."});
    }
    return Found::success(std::move(match));
}

ValidationResult SequenceDefinitionValidator::validate(const AssetDefinition& asset) const {
    ValidationResult result;
    const auto* sequence = dynamic_cast<const SequenceDefinition*>(&asset);
    if (!sequence || !asset.metadata().validate()) return result; // Reported elsewhere.
    if (const auto valid = sequence->validate(); !valid) {
        result.add(diagnostic(asset, valid.error()));
    }
    return result;
}

ValidationResult SequenceReferenceValidator::validate(const AssetRegistry& registry) const {
    ValidationResult result;
    for (const auto& asset : registry.enumerate()) {
        const auto* sequence = dynamic_cast<const SequenceDefinition*>(asset.get());
        if (!sequence || !sequence->validate()) continue;
        if (const auto found = check_sequence_references(sequence->data(), registry); !found) {
            result.add(diagnostic(*asset, found.error()));
        }
        if (const auto found = find_sequence_definition(registry, sequence->data().key); !found) {
            result.add(diagnostic(*asset, found.error()));
        }
    }
    return result;
}

AssetKind JsonSequenceDefinitionCodec::supported_kind() const noexcept {
    return AssetKind::sequence_definition;
}

Result<std::string> JsonSequenceDefinitionCodec::serialize(
    const AssetDefinition& definition) const {
    using Written = Result<std::string>;
    const auto* sequence = dynamic_cast<const SequenceDefinition*>(&definition);
    if (!sequence || !sequence->validate()) {
        return Written::failure(unreadable("The asset is not a valid sequence."));
    }
    const auto envelope = JsonAssetDefinitionCodec{supported_kind()}.serialize(definition);
    if (!envelope) return envelope;
    try {
        Json document = Json::parse(envelope.value());
        document["asset"]["sequence"] = write_data(sequence->data());
        return Written::success(document.dump(2));
    } catch (const nlohmann::json::exception&) {
        return Written::failure(unreadable("The sequence cannot be written."));
    }
}

Result<Definition> JsonSequenceDefinitionCodec::deserialize(std::string_view serialized) const {
    // Validates the document and envelope, so the parse below cannot fail.
    const auto envelope = JsonAssetDefinitionCodec{supported_kind()}.deserialize(serialized);
    if (!envelope) return envelope;
    const Json document = Json::parse(serialized.begin(), serialized.end());
    const Json& asset = document.at("asset");
    SequenceData data;
    if (!asset.contains("sequence") || !read_data(asset["sequence"], data)) {
        return Result<Definition>::failure(unreadable("A sequence field is missing or invalid."));
    }
    auto sequence =
        std::make_shared<SequenceDefinition>(envelope.value()->metadata(), std::move(data));
    if (const auto valid = sequence->validate(); !valid) {
        return Result<Definition>::failure(unreadable(valid.error().message));
    }
    return Result<Definition>::success(std::move(sequence));
}

} // namespace retroforge::core
