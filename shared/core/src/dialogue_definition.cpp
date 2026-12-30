#include <retroforge/core/dialogue_definition.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>

#include <limits>
#include <set>

#include <nlohmann/json.hpp>

namespace retroforge::core {
namespace {

using Done = Result<void>;
using Json = nlohmann::ordered_json;
using Definition = std::shared_ptr<const AssetDefinition>;

Done reject(const char* code, const char* message) {
    return Done::failure({ErrorCategory::invalid_argument, code, message});
}

Error unreadable(std::string message) {
    return {ErrorCategory::serialization, "invalid_dialogue_data", std::move(message)};
}

bool blank(const std::string& text) {
    return text.find_first_not_of(" \t\r\n") == std::string::npos;
}

bool null_id(const std::optional<AssetId>& id) { return id && id->is_null(); }

ValidationMessage diagnostic(const AssetDefinition& asset, const Error& error) {
    ValidationMessage message;
    message.code = "asset.dialogue." + error.code;
    message.message = error.message;
    message.asset_id = asset.id();
    message.object_type = "DialogueDefinition";
    return message;
}

// Writing.
Json write_condition(const Condition& condition) {
    const auto text = serialize_condition(condition);
    // Valid data always serializes; a bad string is caught by dump below.
    return Json::parse(text ? text.value() : std::string{});
}

void put(Json& object, const char* key, const std::string& value) {
    if (!value.empty()) object[key] = value;
}

void put(Json& object, const char* key, const std::optional<AssetId>& value) {
    if (value) object[key] = value->to_string();
}

Json write_data(const DialogueData& data) {
    Json speakers = Json::object();
    for (const auto& [key, speaker] : data.speakers) {
        Json object = {{"name", speaker.name}};
        put(object, "portrait", speaker.portrait);
        speakers[key] = std::move(object);
    }
    Json nodes = Json::array();
    for (const auto& node : data.nodes) {
        Json object = {{"id", node.id}, {"text", node.text}};
        put(object, "speaker", node.speaker);
        put(object, "portrait", node.portrait);
        put(object, "event", node.event);
        for (const auto& choice : node.choices) {
            Json entry = {{"id", choice.id}, {"text", choice.text}};
            if (choice.condition) entry["condition"] = write_condition(*choice.condition);
            put(entry, "next", choice.next);
            put(entry, "event", choice.event);
            object["choices"].push_back(std::move(entry));
        }
        for (const auto& branch : node.branches) {
            Json entry = {{"condition", write_condition(branch.condition)}};
            put(entry, "next", branch.next);
            object["branches"].push_back(std::move(entry));
        }
        put(object, "next", node.next);
        nodes.push_back(std::move(object));
    }
    return {{"key", data.key},
            {"characters_per_second", data.characters_per_second},
            {"speakers", std::move(speakers)},
            {"start", data.start},
            {"nodes", std::move(nodes)}};
}

// Reading. Unknown members fail.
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

bool read(const Json& object, const char* key, std::optional<AssetId>& output) {
    const auto it = object.find(key);
    if (it == object.end()) return true;
    if (!it->is_string()) return false;
    const auto id = AssetId::parse(it->get<std::string>());
    if (!id) return false;
    output = id.value();
    return true;
}

bool read(const Json& object, Condition& output) {
    const auto it = object.find("condition");
    if (it == object.end()) return false;
    auto parsed = parse_condition(it->dump());
    if (!parsed) return false;
    output = std::move(parsed.value());
    return true;
}

// An absent list is empty.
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

bool read_choice(const Json& object, DialogueChoice& choice) {
    if (!only(object, {"id", "text", "condition", "next", "event"})) return false;
    if (object.contains("condition") && !read(object, choice.condition.emplace())) return false;
    return read(object, "id", choice.id) && read(object, "text", choice.text) &&
           read(object, "next", choice.next) && read(object, "event", choice.event);
}

bool read_branch(const Json& object, DialogueBranch& branch) {
    return only(object, {"condition", "next"}) && read(object, branch.condition) &&
           read(object, "next", branch.next);
}

bool read_node(const Json& object, DialogueNode& node) {
    return only(object, {"id", "speaker", "text", "portrait", "event", "choices", "branches",
                         "next"}) &&
           read(object, "id", node.id) && read(object, "speaker", node.speaker) &&
           read(object, "text", node.text) && read(object, "portrait", node.portrait) &&
           read(object, "event", node.event) &&
           read_list(object, "choices", max_dialogue_entries, node.choices, read_choice) &&
           read_list(object, "branches", max_dialogue_entries, node.branches, read_branch) &&
           read(object, "next", node.next);
}

bool read_data(const Json& object, DialogueData& data) {
    if (!only(object, {"key", "characters_per_second", "speakers", "start", "nodes"})) {
        return false;
    }
    if (const auto it = object.find("characters_per_second"); it != object.end()) {
        if (!it->is_number_unsigned() ||
            it->get<std::uint64_t>() > std::numeric_limits<std::uint32_t>::max()) {
            return false;
        }
        data.characters_per_second = it->get<std::uint32_t>();
    }
    if (const auto it = object.find("speakers"); it != object.end()) {
        if (!it->is_object()) return false;
        for (const auto& [key, value] : it->items()) {
            auto& speaker = data.speakers[key];
            if (!only(value, {"name", "portrait"}) || !read(value, "name", speaker.name) ||
                !read(value, "portrait", speaker.portrait)) {
                return false;
            }
        }
    }
    return read(object, "key", data.key) && read(object, "start", data.start) &&
           read_list(object, "nodes", max_dialogue_nodes, data.nodes, read_node);
}

} // namespace

const DialogueNode* DialogueData::node(std::string_view id) const noexcept {
    for (const auto& entry : nodes) {
        if (entry.id == id) return &entry;
    }
    return nullptr;
}

Result<void> DialogueDefinition::validate() const {
    if (const auto common = metadata().validate(); !common) return common;
    if (kind() != AssetKind::dialogue_definition) {
        return reject("invalid_asset_kind", "A dialogue needs the dialogue_definition kind.");
    }
    if (blank(data_.key)) return reject("invalid_key", "A dialogue needs a key.");
    for (const auto& [key, speaker] : data_.speakers) {
        if (blank(key) || blank(speaker.name) || null_id(speaker.portrait)) {
            return reject("invalid_speaker", "A speaker is invalid.");
        }
    }
    if (data_.nodes.empty() || data_.nodes.size() > max_dialogue_nodes) {
        return reject("invalid_nodes", "A dialogue needs between 1 and 512 nodes.");
    }
    std::set<std::string> ids;
    for (const auto& node : data_.nodes) {
        if (blank(node.id) || !ids.insert(node.id).second) {
            return reject("invalid_nodes", "A node ID is blank or repeated.");
        }
    }
    if (!ids.contains(data_.start)) return reject("invalid_link", "The start node is missing.");
    const auto linked = [&](const std::string& next) { return next.empty() || ids.contains(next); };
    for (const auto& node : data_.nodes) {
        if (blank(node.text) || null_id(node.portrait) || null_id(node.event) ||
            (!node.speaker.empty() && !data_.speakers.contains(node.speaker)) ||
            node.choices.size() > max_dialogue_entries ||
            node.branches.size() > max_dialogue_entries) {
            return reject("invalid_node", "A node's text, speaker or reference is invalid.");
        }
        if (!linked(node.next)) return reject("invalid_link", "A node links to a missing node.");
        std::set<std::string> choices;
        for (const auto& choice : node.choices) {
            if (blank(choice.id) || !choices.insert(choice.id).second || blank(choice.text) ||
                null_id(choice.event)) {
                return reject("invalid_choice", "A choice is invalid or repeated.");
            }
            if (!linked(choice.next)) {
                return reject("invalid_link", "A choice links to a missing node.");
            }
            if (choice.condition) {
                if (auto valid = validate_condition(*choice.condition); !valid) return valid;
            }
        }
        for (const auto& branch : node.branches) {
            if (!linked(branch.next)) {
                return reject("invalid_link", "A branch links to a missing node.");
            }
            if (auto valid = validate_condition(branch.condition); !valid) return valid;
        }
    }
    return Done::success();
}

Result<void> check_dialogue_references(const DialogueData& data, const AssetRegistry& registry) {
    const auto kind_of = [&](const AssetId& id) {
        const auto found = registry.find(id);
        return found ? found.value()->kind() : AssetKind::unknown;
    };
    const auto portrait = [&](const std::optional<AssetId>& id) {
        return !id || kind_of(*id) == AssetKind::texture || kind_of(*id) == AssetKind::sprite;
    };
    const auto event = [&](const std::optional<AssetId>& id) {
        return !id || kind_of(*id) == AssetKind::event_definition;
    };
    const auto broken = [] { return reject("broken_reference", "A referenced asset is missing."); };
    // Conditions are checked as an event holding only that condition would be.
    const auto condition = [&](const Condition& value) {
        EventData holder;
        holder.condition = value;
        return check_event_references(holder, {}, registry);
    };
    for (const auto& [key, speaker] : data.speakers) {
        if (!portrait(speaker.portrait)) return broken();
    }
    for (const auto& node : data.nodes) {
        if (!portrait(node.portrait) || !event(node.event)) return broken();
        for (const auto& choice : node.choices) {
            if (!event(choice.event)) return broken();
            if (choice.condition) {
                if (auto found = condition(*choice.condition); !found) return found;
            }
        }
        for (const auto& branch : node.branches) {
            if (auto found = condition(branch.condition); !found) return found;
        }
    }
    return Done::success();
}

Result<std::shared_ptr<const DialogueDefinition>> find_dialogue_definition(
    const AssetRegistry& registry, std::string_view key) {
    using Found = Result<std::shared_ptr<const DialogueDefinition>>;
    std::shared_ptr<const DialogueDefinition> match;
    for (const auto& asset : registry.enumerate()) {
        auto typed = std::dynamic_pointer_cast<const DialogueDefinition>(asset);
        if (!typed || typed->data().key != key) continue;
        if (match) {
            return Found::failure({ErrorCategory::invalid_argument, "dialogue.ambiguous",
                                   "Several dialogues have this key."});
        }
        match = std::move(typed);
    }
    if (!match) {
        return Found::failure({ErrorCategory::invalid_argument, "dialogue.unknown",
                               "There is no dialogue with this key."});
    }
    return Found::success(std::move(match));
}

ValidationResult DialogueDefinitionValidator::validate(const AssetDefinition& asset) const {
    ValidationResult result;
    const auto* dialogue = dynamic_cast<const DialogueDefinition*>(&asset);
    if (!dialogue || !asset.metadata().validate()) return result; // Reported elsewhere.
    if (const auto valid = dialogue->validate(); !valid) {
        result.add(diagnostic(asset, valid.error()));
    }
    return result;
}

ValidationResult DialogueReferenceValidator::validate(const AssetRegistry& registry) const {
    ValidationResult result;
    for (const auto& asset : registry.enumerate()) {
        const auto* dialogue = dynamic_cast<const DialogueDefinition*>(asset.get());
        if (!dialogue || !dialogue->validate()) continue;
        if (const auto found = check_dialogue_references(dialogue->data(), registry); !found) {
            result.add(diagnostic(*asset, found.error()));
        }
        if (const auto found = find_dialogue_definition(registry, dialogue->data().key); !found) {
            result.add(diagnostic(*asset, found.error()));
        }
    }
    return result;
}

AssetKind JsonDialogueDefinitionCodec::supported_kind() const noexcept {
    return AssetKind::dialogue_definition;
}

Result<std::string> JsonDialogueDefinitionCodec::serialize(
    const AssetDefinition& definition) const {
    using Written = Result<std::string>;
    const auto* dialogue = dynamic_cast<const DialogueDefinition*>(&definition);
    if (!dialogue || !dialogue->validate()) {
        return Written::failure(unreadable("The asset is not a valid dialogue."));
    }
    const auto envelope = JsonAssetDefinitionCodec{supported_kind()}.serialize(definition);
    if (!envelope) return envelope;
    try {
        Json document = Json::parse(envelope.value());
        document["asset"]["dialogue"] = write_data(dialogue->data());
        return Written::success(document.dump(2));
    } catch (const nlohmann::json::exception&) {
        return Written::failure(unreadable("The dialogue cannot be written."));
    }
}

Result<Definition> JsonDialogueDefinitionCodec::deserialize(std::string_view serialized) const {
    // Validates the document and envelope, so the parse below cannot fail.
    const auto envelope = JsonAssetDefinitionCodec{supported_kind()}.deserialize(serialized);
    if (!envelope) return envelope;
    const Json document = Json::parse(serialized.begin(), serialized.end());
    const Json& asset = document.at("asset");
    DialogueData data;
    if (!asset.contains("dialogue") || !read_data(asset["dialogue"], data)) {
        return Result<Definition>::failure(unreadable("A dialogue field is missing or invalid."));
    }
    auto dialogue =
        std::make_shared<DialogueDefinition>(envelope.value()->metadata(), std::move(data));
    if (const auto valid = dialogue->validate(); !valid) {
        return Result<Definition>::failure(unreadable(valid.error().message));
    }
    return Result<Definition>::success(std::move(dialogue));
}

} // namespace retroforge::core
