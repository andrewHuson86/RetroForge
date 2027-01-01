#include <retroforge/editor/asset_operations.hpp>

#include <algorithm>
#include <array>
#include <exception>
#include <fstream>
#include <utility>

#include <retroforge/core/animation_definition.hpp>
#include <retroforge/core/asset_dependency_resolver.hpp>
#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/built_in_validators.hpp>
#include <retroforge/core/character_definition.hpp>
#include <retroforge/core/container_definition.hpp>
#include <retroforge/core/currency_definition.hpp>
#include <retroforge/core/dialogue_definition.hpp>
#include <retroforge/core/effect_definition.hpp>
#include <retroforge/core/equipment_definition.hpp>
#include <retroforge/core/event_definition.hpp>
#include <retroforge/core/filesystem.hpp>
#include <retroforge/core/item_definition.hpp>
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

using core::AssetId;
using core::Error;
using core::ErrorCategory;
using core::ValidationMessage;
using core::ValidationResult;
using core::ValidationSeverity;

constexpr OperationSupport operations[] = {
    {AssetOperation::create, "create", true},
    {AssetOperation::read, "read", true},
    {AssetOperation::update, "update", true},
    {AssetOperation::validate, "validate", true},
    {AssetOperation::query, "query", true},
    {AssetOperation::remove, "remove", true},
    {AssetOperation::import_media, "import_media", true},
    {AssetOperation::export_media, "export_media", false},
};

Error not_found() { return {ErrorCategory::not_found, "asset_not_found", "No such asset."}; }

core::Result<void> unsupported(const char* message) {
    return core::Result<void>::failure(
        {ErrorCategory::invalid_argument, "unsupported_operation", message});
}

template <typename Base, typename... Validators>
std::vector<std::shared_ptr<const Base>> make_all() {
    return {std::make_shared<Validators>()...};
}

bool has_png_signature(const std::filesystem::path& path) {
    std::array<char, 8> header{};
    std::ifstream file(path, std::ios::binary);
    file.read(header.data(), header.size());
    return file && std::string_view(header.data(), header.size()) == "\x89PNG\r\n\x1a\n";
}

// Whether each named image is a PNG file inside the project. Only the signature is read.
ValidationResult check_texture_files(
    const std::filesystem::path& root, const std::vector<AssetEntry>& assets) {
    ValidationResult result;
    for (const auto& entry : assets) {
        const auto* texture =
            dynamic_cast<const core::TextureDefinition*>(entry.definition.get());
        if (!texture || texture->data().file.empty() || !texture->validate()) continue;
        const auto report = [&](const char* code, const char* problem) {
            result.add({ValidationSeverity::error, code, problem + texture->data().file,
                        texture->id(), "TextureDefinition", "texture.file", entry.relative_path});
        };
        try {
            const auto relative = from_utf8(texture->data().file);
            if (!core::FileSystem::resolve_project_path(root, relative)) {
                report("asset.texture.file_outside_project", "Image is outside the project: ");
                continue;
            }
            std::error_code error;
            if (!std::filesystem::is_regular_file(root / relative, error)) {
                report("asset.texture.file_missing", "Image file not found: ");
                continue;
            }
            if (!has_png_signature(root / relative))
                report("asset.texture.file_not_png", "Image is not a readable PNG: ");
        } catch (const std::exception&) {
            report("asset.texture.file_missing", "Image file not readable: ");
        }
    }
    return result;
}

} // namespace

core::ValidationResult run_validators(
    const std::filesystem::path& root, const std::vector<AssetEntry>& assets, const core::ValidationProfile& profile) {
    using namespace core;
    static const auto object_validators = make_all<IObjectValidator,
        AssetMetadataValidator, TextureDefinitionValidator, SpriteDefinitionValidator, AnimationDefinitionValidator,
        TileDefinitionValidator, MapDefinitionValidator, MapPieceDefinitionValidator,
        ItemDefinitionValidator, CurrencyDefinitionValidator, EquipmentValidator,
        CharacterDefinitionValidator, ContainerDefinitionValidator, ReputationDefinitionValidator,
        QuestDefinitionValidator, EventDefinitionValidator, ProgressionDefinitionValidator,
        SkillDefinitionValidator, EffectDefinitionValidator, SpellDefinitionValidator,
        RecipeDefinitionValidator, DialogueDefinitionValidator, SequenceDefinitionValidator,
        SynthDefinitionValidator, MusicDefinitionValidator>();
    static const auto project_validators = make_all<IProjectValidator,
        AssetDependencyGraphValidator, AnimationReferenceValidator, TileReferenceValidator,
        MapReferenceValidator, ItemReferenceValidator, CurrencyReferenceValidator,
        EquipmentReferenceValidator, CharacterReferenceValidator, ContainerReferenceValidator,
        EventReferenceValidator, ProgressionReferenceValidator, SkillReferenceValidator,
        SpellReferenceValidator, RecipeReferenceValidator, DialogueReferenceValidator,
        SequenceReferenceValidator, SoundEffectReferenceValidator, MusicReferenceValidator>();

    AssetRegistry registry;
    for (const auto& entry : assets) (void)registry.register_asset(entry.definition);
    const auto found = ValidationRunner::validate_project(
        registry, object_validators, project_validators, profile);

    ValidationResult result;
    for (auto message : found.messages()) {
        for (const auto& entry : assets)
            if (message.asset_id == entry.definition->id()) message.file_path = entry.relative_path;
        result.add(std::move(message));
    }
    result.append(profile.apply(check_texture_files(root, assets)));
    return result;
}

namespace {

bool concerns(const ValidationMessage& message, AssetId id) {
    // A cycle is filed under one member but names them all.
    return message.asset_id == id || (message.code == "project.dependency.cycle" &&
        message.message.find(id.to_string()) != std::string::npos);
}

// Refuses a change only for errors it adds, so a broken asset can still be repaired.
void judge(WriteReport& report, const std::filesystem::path& root,
           const std::vector<AssetEntry>& before,
           const std::vector<AssetEntry>& after) {
    const auto profile = core::ValidationProfile::editor();
    auto old = run_validators(root, before, profile).messages();
    bool rejected = false;
    const auto found = run_validators(root, after, profile);
    for (const auto& message : found.messages()) {
        const auto same = std::find(old.begin(), old.end(), message);
        const bool added = same == old.end();
        if (!added) old.erase(same);
        if (added && message.severity == ValidationSeverity::error) rejected = true;
        if (added || concerns(message, *report.id)) report.diagnostics.add(message);
    }
    if (rejected)
        report.status = core::Result<void>::failure({ErrorCategory::invalid_argument,
            "validation_failed", "The change would add validation errors; see diagnostics."});
}

WriteReport& fail(WriteReport& report, const Error& error) {
    report.diagnostics.add({ValidationSeverity::error, error.code, error.message, report.id,
                            "asset", "", ""});
    report.status = core::Result<void>::failure(error);
    return report;
}

AssetInfo describe(const Project& project, const AssetEntry& entry) {
    AssetInfo info{entry.definition->metadata(), entry.relative_path, entry.text, {}};
    for (const auto& other : project.assets())
        for (const auto& dependency : other.definition->metadata().dependencies)
            if (dependency.asset_id == info.metadata.id) {
                info.dependents.push_back(other.definition->id());
                break;
            }
    std::sort(info.dependents.begin(), info.dependents.end());
    return info;
}

} // namespace

std::span<const OperationSupport> asset_operations() noexcept { return operations; }

core::Result<AssetOperations> AssetOperations::open(const std::filesystem::path& root) {
    auto project = Project::open(root);
    if (!project) return core::Result<AssetOperations>::failure(project.error());
    return core::Result<AssetOperations>::success(AssetOperations(std::move(project).value()));
}

core::Result<void> AssetOperations::reload() {
    auto project = Project::open(project_.root());
    if (!project) return core::Result<void>::failure(project.error());
    project_ = std::move(project).value();
    return core::Result<void>::success();
}

core::Result<AssetInfo> AssetOperations::read(AssetId id) const {
    const auto* entry = project_.find(id);
    if (!entry) return core::Result<AssetInfo>::failure(not_found());
    return core::Result<AssetInfo>::success(describe(project_, *entry));
}

std::vector<AssetInfo> AssetOperations::query(const AssetQuery& query) const {
    std::vector<AssetInfo> result;
    for (const auto index : project_.filter(query.text)) {
        const auto& entry = project_.assets()[index];
        const auto& dependencies = entry.definition->metadata().dependencies;
        if (query.kind && entry.definition->kind() != *query.kind) continue;
        if (query.depends_on && std::none_of(dependencies.begin(), dependencies.end(),
                [&](const auto& item) { return item.asset_id == *query.depends_on; }))
            continue;
        result.push_back(describe(project_, entry));
    }
    return result;
}

core::Result<std::vector<AssetId>> AssetOperations::required_assets(AssetId id) const {
    using Ids = core::Result<std::vector<AssetId>>;
    const auto* root = project_.find(id);
    if (!root) return Ids::failure(not_found());

    // The shared resolver orders the part of the project that this asset reaches.
    core::AssetRegistry reached;
    (void)reached.register_asset(root->definition);
    std::vector<const AssetEntry*> pending{root};
    while (!pending.empty()) {
        const auto* entry = pending.back();
        pending.pop_back();
        for (const auto& dependency : entry->definition->metadata().dependencies) {
            const auto* target = project_.find(dependency.asset_id);
            if (target && reached.register_asset(target->definition)) pending.push_back(target);
        }
    }
    const auto resolution = core::AssetDependencyResolver::resolve(reached);
    if (!resolution.is_resolved())
        return Ids::failure({ErrorCategory::invalid_argument, "unresolved_dependencies",
            "A dependency is missing or circular; validate the asset for details."});
    std::vector<AssetId> ids;
    for (const auto& definition : resolution.dependency_order)
        if (definition->id() != id) ids.push_back(definition->id());
    return Ids::success(std::move(ids));
}

ValidationResult AssetOperations::validate(const core::ValidationProfile& profile) const {
    auto result = profile.apply(project_.load_issues());
    result.append(run_validators(project_.root(), project_.assets(), profile));
    return result;
}

core::Result<ValidationResult> AssetOperations::validate_asset(AssetId id) const {
    if (!project_.find(id)) return core::Result<ValidationResult>::failure(not_found());
    ValidationResult result;
    const auto found = run_validators(
        project_.root(), project_.assets(), core::ValidationProfile::editor());
    for (const auto& message : found.messages())
        if (concerns(message, id)) result.add(message);
    return core::Result<ValidationResult>::success(std::move(result));
}

WriteReport AssetOperations::check(std::string_view document) const {
    WriteReport report;
    const auto definition = decode_asset(document);
    if (!definition) return fail(report, definition.error());
    report.id = definition.value()->id();

    auto after = project_.assets();
    const auto found = std::find_if(after.begin(), after.end(),
        [&](const AssetEntry& entry) { return entry.definition->id() == *report.id; });
    if (found == after.end()) {
        after.push_back({{}, "", std::string(document), "", definition.value()});
    } else {
        if (found->definition->kind() != definition.value()->kind())
            return fail(report, {ErrorCategory::serialization, "asset_identity_changed",
                                 "An edit cannot change an asset's ID or kind."});
        found->definition = definition.value();
    }
    judge(report, project_.root(), project_.assets(), after);
    return report;
}

WriteReport AssetOperations::create(std::string_view relative_path, std::string document) {
    WriteReport report;
    auto changed = project_;
    const auto added = changed.add(relative_path, std::move(document));
    if (!added) return fail(report, added.error());
    report.id = added.value();
    judge(report, project_.root(), project_.assets(), changed.assets());
    if (!report.status) return report;
    if (const auto saved = changed.save(*report.id); !saved) return fail(report, saved.error());
    project_ = std::move(changed);
    return report;
}

WriteReport AssetOperations::update(AssetId id, std::string document) {
    WriteReport report;
    report.id = id;
    auto changed = project_;
    const auto replaced = changed.replace_text(id, std::move(document));
    if (!replaced) return fail(report, replaced.error());
    judge(report, project_.root(), project_.assets(), changed.assets());
    if (!report.status) return report;
    if (const auto saved = changed.save(id); !saved) return fail(report, saved.error());
    project_ = std::move(changed);
    return report;
}

WriteReport AssetOperations::remove(AssetId id) {
    WriteReport report;
    report.id = id;
    const auto* entry = project_.find(id);
    if (!entry) return fail(report, not_found());
    auto dependents = describe(project_, *entry).dependents;
    std::erase(dependents, id);
    if (!dependents.empty()) {
        std::string message = "Other assets depend on this one:";
        for (const auto& dependent : dependents)
            message += ' ' + project_.find(dependent)->relative_path;
        return fail(report, {ErrorCategory::invalid_argument, "asset_in_use", message});
    }
    auto after = project_.assets();
    std::erase_if(after, [&](const AssetEntry& item) { return item.definition->id() == id; });
    judge(report, project_.root(), project_.assets(), after);
    if (!report.status) return report;
    if (const auto removed = project_.remove(id); !removed) return fail(report, removed.error());
    return report;
}

WriteReport AssetOperations::import_media(
    const std::filesystem::path& source, std::string_view relative_path) {
    WriteReport report;
    const auto refuse = [&](const char* code, const char* message,
                            ErrorCategory category = ErrorCategory::invalid_argument) {
        return fail(report, {category, code, message});
    };
    try {
        const auto relative = from_utf8(relative_path).lexically_normal();
        const auto inside = core::FileSystem::resolve_project_path(project_.root(), relative);
        if (!inside) return fail(report, inside.error());

        core::AssetMetadata metadata;
        metadata.id = AssetId::generate().value();
        metadata.kind = core::AssetKind::texture;
        metadata.display_name = utf8(relative.stem());
        const core::TextureDefinition texture(metadata, {utf8(relative)});
        if (const auto valid = texture.validate(); !valid) return fail(report, valid.error());
        const auto document = core::JsonTextureDefinitionCodec{}.serialize(texture);
        if (!document) return fail(report, document.error());

        std::error_code error;
        if (!std::filesystem::is_regular_file(source, error))
            return refuse("media_not_found", "The source file was not found.",
                          ErrorCategory::not_found);
        if (!has_png_signature(source))
            return refuse("media_not_png", "Only PNG images can be imported.");
        const auto destination = project_.root() / relative;
        if (std::filesystem::exists(std::filesystem::symlink_status(destination)))
            return refuse("media_path_exists", "A file already has this path.",
                          ErrorCategory::already_exists);

        // Adding first checks the asset's path before anything is written.
        auto document_path = relative;
        document_path.replace_extension(".texture.json");
        auto changed = project_;
        const auto added = changed.add(utf8(document_path), document.value());
        if (!added) return fail(report, added.error());
        report.id = added.value();

        if (const auto made = core::FileSystem::create_directories(destination.parent_path()); !made)
            return fail(report, made.error());
        const auto discard = [&] {
            std::error_code ignored;
            std::filesystem::remove(destination, ignored);
        };
        if (!std::filesystem::copy_file(source, destination, error)) {
            if (error != std::errc::file_exists) discard();
            return refuse("media_copy_failed", "The image could not be copied.", ErrorCategory::io);
        }
        judge(report, project_.root(), project_.assets(), changed.assets());
        if (!report.status) {
            discard();
            return report;
        }
        if (const auto saved = changed.save(*report.id); !saved) {
            discard();
            return fail(report, saved.error());
        }
        project_ = std::move(changed);
        return report;
    } catch (const std::exception& exception) {
        return fail(report, {ErrorCategory::io, "media_import_failed", exception.what()});
    }
}

core::Result<void> AssetOperations::export_media(AssetId, const std::filesystem::path&) const {
    return unsupported("Media export is not implemented.");
}

} // namespace retroforge::editor
