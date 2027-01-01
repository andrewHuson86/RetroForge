#include <retroforge/editor/project.hpp>

#include <algorithm>
#include <cctype>
#include <exception>
#include <utility>

#include <nlohmann/json.hpp>

#include <retroforge/core/animation_definition.hpp>
#include <retroforge/core/character_definition.hpp>
#include <retroforge/core/container_definition.hpp>
#include <retroforge/core/currency_definition.hpp>
#include <retroforge/core/dialogue_definition.hpp>
#include <retroforge/core/effect_definition.hpp>
#include <retroforge/core/equipment_definition.hpp>
#include <retroforge/core/event_definition.hpp>
#include <retroforge/core/filesystem.hpp>
#include <retroforge/core/item_definition.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>
#include <retroforge/core/map_definition.hpp>
#include <retroforge/core/map_piece_definition.hpp>
#include <retroforge/core/music_definition.hpp>
#include <retroforge/core/progression_definition.hpp>
#include <retroforge/core/quest_definition.hpp>
#include <retroforge/core/recipe_definition.hpp>
#include <retroforge/core/reputation_definition.hpp>
#include <retroforge/core/sequence_definition.hpp>
#include <retroforge/core/skill_definition.hpp>
#include <retroforge/core/spell_definition.hpp>
#include <retroforge/core/sprite_definition.hpp>
#include <retroforge/core/synth_definition.hpp>
#include <retroforge/core/texture_definition.hpp>
#include <retroforge/core/tile_definition.hpp>

#include "run_validators.hpp"

namespace retroforge::editor {
namespace {

using Json = nlohmann::ordered_json;
using core::AssetKind;
using core::Error;
using core::ErrorCategory;
using Decoded = core::Result<std::shared_ptr<const core::AssetDefinition>>;

Error fail(std::string code, std::string message,
           ErrorCategory category = ErrorCategory::serialization) {
    return {category, std::move(code), std::move(message)};
}

template <typename Codec>
Decoded decode_with(std::string_view text) { return Codec{}.deserialize(text); }

struct Kind {
    AssetKind kind;
    std::string_view name;
    Decoded (*decode)(std::string_view);
};

template <AssetKind kind>
Decoded decode_metadata(std::string_view text) {
    return core::JsonAssetDefinitionCodec{kind}.deserialize(text);
}

// Kinds without a typed codec are read as metadata only.
const Kind kinds[] = {
    {AssetKind::texture, "texture", decode_with<core::JsonTextureDefinitionCodec>},
    {AssetKind::sprite, "sprite", decode_with<core::JsonSpriteDefinitionCodec>},
    {AssetKind::animation, "animation", decode_with<core::JsonAnimationDefinitionCodec>},
    {AssetKind::map, "map", decode_with<core::JsonMapDefinitionCodec>},
    {AssetKind::entity_definition, "entity_definition", decode_metadata<AssetKind::entity_definition>},
    {AssetKind::item_definition, "item_definition", decode_with<core::JsonItemDefinitionCodec>},
    {AssetKind::audio, "audio", decode_metadata<AssetKind::audio>},
    {AssetKind::tile, "tile", decode_with<core::JsonTileDefinitionCodec>},
    {AssetKind::map_piece, "map_piece", decode_with<core::JsonMapPieceDefinitionCodec>},
    {AssetKind::currency_definition, "currency_definition", decode_with<core::JsonCurrencyDefinitionCodec>},
    {AssetKind::equipment_definition, "equipment_definition", decode_with<core::JsonEquipmentDefinitionCodec>},
    {AssetKind::equipment_layout, "equipment_layout", decode_with<core::JsonEquipmentLayoutCodec>},
    {AssetKind::character_definition, "character_definition", decode_with<core::JsonCharacterDefinitionCodec>},
    {AssetKind::container_definition, "container_definition", decode_with<core::JsonContainerDefinitionCodec>},
    {AssetKind::reputation_definition, "reputation_definition", decode_with<core::JsonReputationDefinitionCodec>},
    {AssetKind::quest_definition, "quest_definition", decode_with<core::JsonQuestDefinitionCodec>},
    {AssetKind::event_definition, "event_definition", decode_with<core::JsonEventDefinitionCodec>},
    {AssetKind::trigger_definition, "trigger_definition", decode_with<core::JsonTriggerDefinitionCodec>},
    {AssetKind::progression_definition, "progression_definition", decode_with<core::JsonProgressionDefinitionCodec>},
    {AssetKind::ability_definition, "ability_definition", decode_with<core::JsonAbilityDefinitionCodec>},
    {AssetKind::skill_tree_definition, "skill_tree_definition", decode_with<core::JsonSkillTreeDefinitionCodec>},
    {AssetKind::effect_definition, "effect_definition", decode_with<core::JsonEffectDefinitionCodec>},
    {AssetKind::spell_definition, "spell_definition", decode_with<core::JsonSpellDefinitionCodec>},
    {AssetKind::recipe_definition, "recipe_definition", decode_with<core::JsonRecipeDefinitionCodec>},
    {AssetKind::dialogue_definition, "dialogue_definition", decode_with<core::JsonDialogueDefinitionCodec>},
    {AssetKind::sequence_definition, "sequence_definition", decode_with<core::JsonSequenceDefinitionCodec>},
    {AssetKind::instrument_definition, "instrument_definition", decode_with<core::JsonInstrumentDefinitionCodec>},
    {AssetKind::sound_effect_definition, "sound_effect_definition", decode_with<core::JsonSoundEffectDefinitionCodec>},
    {AssetKind::music_definition, "music_definition", decode_with<core::JsonMusicDefinitionCodec>},
};

std::string lower(std::string_view text) {
    std::string result(text);
    for (auto& ch : result) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return result;
}

} // namespace

std::string_view kind_label(AssetKind kind) noexcept {
    for (const auto& entry : kinds)
        if (entry.kind == kind) return entry.name;
    return "unknown";
}

std::string utf8(const std::filesystem::path& path) {
    const auto text = path.generic_u8string();
    return {text.begin(), text.end()};
}

std::filesystem::path from_utf8(std::string_view text) {
    return std::filesystem::path(std::u8string(text.begin(), text.end()));
}

Decoded decode_asset(std::string_view text) {
    const auto document = Json::parse(text.begin(), text.end(), nullptr, false);
    if (document.is_object() && document.contains("asset") && document["asset"].is_object()) {
        const auto& asset = document["asset"];
        if (asset.contains("kind") && asset["kind"].is_string()) {
            const auto name = asset["kind"].get<std::string>();
            for (const auto& entry : kinds)
                if (entry.name == name) return entry.decode(text);
        }
    }
    return Decoded::failure(fail("unreadable_asset", "Not a JSON asset document of a known kind."));
}

core::Result<Project> Project::open(const std::filesystem::path& root) try {
    using Opened = core::Result<Project>;
    const auto manifest = core::FileSystem::read_text_file(root / from_utf8(project_file_name));
    if (!manifest) return Opened::failure(manifest.error());
    const auto json = Json::parse(manifest.value(), nullptr, false);
    if (!json.is_object() || json.value("format", Json()) != "retroforge.project" ||
        json.value("format_version", Json()) != 1 || !json.contains("name") ||
        !json["name"].is_string())
        return Opened::failure(fail("invalid_project_file",
            "The project file needs format \"retroforge.project\", format_version 1 and a name."));

    Project project;
    project.name_ = json["name"].get<std::string>();
    project.root_ = root;
    const auto files = core::FileSystem::enumerate_directory(root, true);
    if (!files) return Opened::failure(files.error());

    for (const auto& path : files.value()) {
        if (core::FileSystem::file_extension(path) != ".json" ||
            utf8(path.filename()) == project_file_name || !std::filesystem::is_regular_file(path))
            continue;
        const auto relative = path.lexically_relative(root);
        const auto name = utf8(relative);
        const auto issue = [&](const Error& error) {
            project.load_issues_.add({core::ValidationSeverity::error, error.code, error.message,
                                      std::nullopt, "asset", "", name});
        };
        const auto inside = core::FileSystem::resolve_project_path(root, relative);
        if (!inside) { issue(inside.error()); continue; }
        auto text = core::FileSystem::read_text_file(path);
        if (!text) { issue(text.error()); continue; }
        // Other JSON files may live in a project; only asset documents are read.
        const auto document = Json::parse(text.value(), nullptr, false);
        if (document.is_discarded()) {
            issue(fail("invalid_json", "The file is not valid JSON."));
            continue;
        }
        if (!document.is_object() || document.value("format", Json()) != "retroforge.asset") continue;
        auto definition = decode_asset(text.value());
        if (!definition) { issue(definition.error()); continue; }
        if (project.find(definition.value()->id())) {
            issue(fail("duplicate_asset_id", "Another file already uses this asset ID."));
            continue;
        }
        project.assets_.push_back({path, name, text.value(), text.value(), definition.value()});
    }
    return Opened::success(std::move(project));
} catch (const std::exception& exception) {
    return core::Result<Project>::failure(
        fail("project_open_failed", exception.what(), ErrorCategory::io));
}

const AssetEntry* Project::find(core::AssetId id) const {
    const auto it = std::find_if(assets_.begin(), assets_.end(),
        [&](const AssetEntry& entry) { return entry.definition->id() == id; });
    return it == assets_.end() ? nullptr : &*it;
}

AssetEntry* Project::find_mutable(core::AssetId id) {
    return const_cast<AssetEntry*>(std::as_const(*this).find(id));
}

std::vector<std::size_t> Project::filter(std::string_view text) const {
    const auto wanted = lower(text);
    std::vector<std::size_t> result;
    for (std::size_t i = 0; i < assets_.size(); ++i) {
        const auto& definition = *assets_[i].definition;
        const auto haystack = definition.metadata().display_name + '\n' +
            std::string(kind_label(definition.kind())) + '\n' + assets_[i].relative_path;
        if (lower(haystack).find(wanted) != std::string::npos) result.push_back(i);
    }
    return result;
}

core::ValidationResult Project::issues() const {
    auto result = load_issues_;
    result.append(run_validators(root_, assets_, core::ValidationProfile::editor()));
    return result;
}

core::Result<void> Project::replace_text(core::AssetId id, std::string text) {
    auto* entry = find_mutable(id);
    if (!entry)
        return core::Result<void>::failure(fail("asset_not_found", "No such asset.", ErrorCategory::not_found));
    auto definition = decode_asset(text);
    if (!definition) return core::Result<void>::failure(definition.error());
    if (definition.value()->id() != id || definition.value()->kind() != entry->definition->kind())
        return core::Result<void>::failure(fail("asset_identity_changed", "An edit cannot change an asset's ID or kind."));
    entry->definition = definition.value();
    entry->text = std::move(text);
    return core::Result<void>::success();
}

core::Result<std::string> Project::with_field(
    core::AssetId id, AssetField field, std::string_view value) const {
    using Text = core::Result<std::string>;
    const auto* entry = find(id);
    if (!entry) return Text::failure(fail("asset_not_found", "No such asset.", ErrorCategory::not_found));
    try {
        // Patching the document keeps the kind's payload and any unknown members.
        auto document = Json::parse(entry->text);
        document["asset"][field == AssetField::display_name ? "display_name" : "description"] =
            std::string(value);
        auto text = document.dump(2);
        if (!entry->text.empty() && entry->text.back() == '\n') text += '\n';
        const auto checked = decode_asset(text);
        if (!checked) return Text::failure(checked.error());
        return Text::success(std::move(text));
    } catch (const nlohmann::json::exception& exception) {
        return Text::failure(fail("invalid_text", exception.what()));
    }
}

core::Result<core::AssetId> Project::add(std::string_view relative_path, std::string text) try {
    using Added = core::Result<core::AssetId>;
    const auto invalid = [](const char* message) {
        return Added::failure(fail("invalid_asset_path", message, ErrorCategory::invalid_argument));
    };
    const auto relative = from_utf8(relative_path).lexically_normal();
    const auto inside = core::FileSystem::resolve_project_path(root_, relative);
    if (!inside) return Added::failure(inside.error());
    if (core::FileSystem::file_extension(relative) != ".json" ||
        lower(utf8(relative.filename())) == project_file_name)
        return invalid("An asset needs a \".json\" file name other than the project file's.");
    // open() does not look inside linked directories.
    auto parent = root_;
    for (const auto& part : relative.parent_path()) {
        parent /= part;
        if (std::filesystem::is_symlink(parent))
            return invalid("An asset cannot be placed in a linked directory.");
    }
    const auto path = root_ / relative;
    if (std::filesystem::exists(std::filesystem::symlink_status(path)))
        return Added::failure(fail("asset_path_exists", "A file already has this path.",
                                   ErrorCategory::already_exists));

    auto definition = decode_asset(text);
    if (!definition) return Added::failure(definition.error());
    const auto id = definition.value()->id();
    if (find(id))
        return Added::failure(fail("duplicate_asset_id", "Another file already uses this asset ID.",
                                   ErrorCategory::already_exists));
    const auto place = std::find_if(assets_.begin(), assets_.end(),
        [&](const AssetEntry& entry) { return path < entry.path; });
    assets_.insert(place, {path, utf8(relative), std::move(text), "", definition.value()});
    return Added::success(id);
} catch (const std::exception& exception) {
    return core::Result<core::AssetId>::failure(
        fail("asset_add_failed", exception.what(), ErrorCategory::io));
}

core::Result<void> Project::save(core::AssetId id) try {
    auto* entry = find_mutable(id);
    if (!entry)
        return core::Result<void>::failure(fail("asset_not_found", "No such asset.", ErrorCategory::not_found));
    const auto inside = core::FileSystem::resolve_project_path(
        root_, entry->path.lexically_relative(root_));
    if (!inside) return core::Result<void>::failure(inside.error());
    const auto changed = [&] {
        return core::Result<void>::failure(fail("file_changed_on_disk",
            "Not saved, the file changed outside the editor: " + entry->relative_path, ErrorCategory::io));
    };
    if (entry->saved_text.empty()) { // New: nothing may have taken its place.
        if (std::filesystem::exists(std::filesystem::symlink_status(entry->path))) return changed();
        auto made = core::FileSystem::create_directories(entry->path.parent_path());
        if (!made) return made;
    } else {
        const auto disk = core::FileSystem::read_text_file(entry->path);
        if (!disk) return core::Result<void>::failure(disk.error());
        if (disk.value() != entry->saved_text) return changed();
    }
    auto written = core::FileSystem::atomic_write_text_file(entry->path, entry->text);
    if (written) entry->saved_text = entry->text;
    return written;
} catch (const std::exception& exception) {
    return core::Result<void>::failure(fail("save_failed", exception.what(), ErrorCategory::io));
}

core::Result<void> Project::remove(core::AssetId id) try {
    const auto* entry = find(id);
    if (!entry)
        return core::Result<void>::failure(fail("asset_not_found", "No such asset.", ErrorCategory::not_found));
    if (!entry->saved_text.empty()) { // A new, unsaved asset has no file.
        const auto inside = core::FileSystem::resolve_project_path(
            root_, entry->path.lexically_relative(root_));
        if (!inside) return core::Result<void>::failure(inside.error());
        const auto disk = core::FileSystem::read_text_file(entry->path);
        if (!disk) return core::Result<void>::failure(disk.error());
        if (disk.value() != entry->saved_text)
            return core::Result<void>::failure(fail("file_changed_on_disk",
                "Not removed, the file changed outside the editor: " + entry->relative_path,
                ErrorCategory::io));
        std::error_code error;
        if (!std::filesystem::remove(entry->path, error) || error)
            return core::Result<void>::failure(fail("remove_failed",
                "The asset file could not be deleted: " + entry->relative_path, ErrorCategory::io));
    }
    assets_.erase(assets_.begin() + (entry - assets_.data()));
    return core::Result<void>::success();
} catch (const std::exception& exception) {
    return core::Result<void>::failure(fail("remove_failed", exception.what(), ErrorCategory::io));
}

} // namespace retroforge::editor
