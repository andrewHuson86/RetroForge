#include <retroforge/core/built_in_validators.hpp>

#include <algorithm>
#include <cctype>
#include <sstream>
#include <string>
#include <unordered_set>

#include <retroforge/core/asset_dependency_resolver.hpp>

namespace retroforge::core {
namespace {

bool has_non_whitespace(const std::string& value) {
    return std::any_of(value.begin(), value.end(), [](unsigned char ch) {
        return std::isspace(ch) == 0;
    });
}

bool is_concrete_asset_kind(AssetKind kind) noexcept {
    switch (kind) {
    case AssetKind::texture:
    case AssetKind::sprite:
    case AssetKind::animation:
    case AssetKind::map:
    case AssetKind::entity_definition:
    case AssetKind::item_definition:
    case AssetKind::audio:
    case AssetKind::tile:
    case AssetKind::map_piece:
    case AssetKind::currency_definition:
    case AssetKind::equipment_definition:
    case AssetKind::equipment_layout:
    case AssetKind::character_definition:
    case AssetKind::container_definition:
    case AssetKind::reputation_definition:
    case AssetKind::quest_definition:
    case AssetKind::event_definition:
    case AssetKind::trigger_definition:
    case AssetKind::progression_definition:
    case AssetKind::ability_definition:
    case AssetKind::skill_tree_definition:
    case AssetKind::effect_definition:
    case AssetKind::spell_definition:
    case AssetKind::recipe_definition:
    case AssetKind::dialogue_definition:
    case AssetKind::sequence_definition:
    case AssetKind::instrument_definition:
    case AssetKind::sound_effect_definition:
    case AssetKind::music_definition:
        return true;
    case AssetKind::unknown:
        return false;
    }
    return false;
}

void add_metadata_error(ValidationResult& result, const AssetDefinition& asset,
                        std::string code, std::string field, std::string message) {
    ValidationMessage diagnostic;
    diagnostic.severity = ValidationSeverity::error;
    diagnostic.code = std::move(code);
    diagnostic.message = std::move(message);
    diagnostic.asset_id = asset.id();
    diagnostic.object_type = "AssetDefinition";
    diagnostic.field_path = std::move(field);
    result.add(std::move(diagnostic));
}

std::string cycle_description(const AssetDependencyCycle& cycle) {
    std::ostringstream output;
    for (std::size_t index = 0; index < cycle.path.size(); ++index) {
        if (index != 0) {
            output << " -> ";
        }
        output << cycle.path[index].to_string();
    }
    return output.str();
}

} // namespace

ValidationResult AssetMetadataValidator::validate(const AssetDefinition& asset) const {
    ValidationResult result;
    const auto& metadata = asset.metadata();

    if (metadata.id.is_null()) {
        add_metadata_error(result, asset, "asset.metadata.id.null", "id",
                           "Asset metadata must contain a non-null asset ID.");
    }
    if (!is_concrete_asset_kind(metadata.kind)) {
        add_metadata_error(result, asset, "asset.metadata.kind.invalid", "kind",
                           "Asset metadata must specify a recognized concrete asset kind.");
    }
    if (metadata.schema_version.major == 0) {
        add_metadata_error(result, asset, "asset.metadata.schema_version.invalid", "schema_version.major",
                           "Asset schema major version must be at least 1.");
    }
    if (!has_non_whitespace(metadata.display_name)) {
        add_metadata_error(result, asset, "asset.metadata.display_name.empty", "display_name",
                           "Asset display name must not be empty or whitespace.");
    }

    std::unordered_set<AssetId> dependency_ids;
    for (std::size_t index = 0; index < metadata.dependencies.size(); ++index) {
        const auto& dependency = metadata.dependencies[index];
        const auto field = "dependencies[" + std::to_string(index) + "]";
        if (dependency.asset_id.is_null()) {
            add_metadata_error(result, asset, "asset.metadata.dependency.id.null", field + ".asset_id",
                               "Dependency target ID must not be null.");
        }
        if (!metadata.id.is_null() && dependency.asset_id == metadata.id) {
            add_metadata_error(result, asset, "asset.metadata.dependency.self", field + ".asset_id",
                               "An asset cannot directly depend on itself.");
        }
        if (!has_non_whitespace(dependency.role)) {
            add_metadata_error(result, asset, "asset.metadata.dependency.role.empty", field + ".role",
                               "Dependency role must not be empty or whitespace.");
        }
        if (!dependency_ids.insert(dependency.asset_id).second) {
            add_metadata_error(result, asset, "asset.metadata.dependency.duplicate", field + ".asset_id",
                               "An asset cannot list the same dependency more than once.");
        }
    }

    return result;
}

ValidationResult AssetDependencyGraphValidator::validate(const AssetRegistry& registry) const {
    ValidationResult result;
    const auto resolution = AssetDependencyResolver::resolve(registry);

    for (const auto& missing : resolution.missing_dependencies) {
        ValidationMessage diagnostic;
        diagnostic.severity = ValidationSeverity::error;
        diagnostic.code = "project.dependency.missing";
        diagnostic.message = "Referenced asset " + missing.target_asset_id.to_string() +
            " does not exist (role: " + missing.role + ").";
        diagnostic.asset_id = missing.source_asset_id;
        diagnostic.object_type = "AssetDependency";
        diagnostic.field_path = "dependencies";
        result.add(std::move(diagnostic));
    }

    for (const auto& cycle : resolution.cycles) {
        ValidationMessage diagnostic;
        diagnostic.severity = ValidationSeverity::error;
        diagnostic.code = "project.dependency.cycle";
        diagnostic.message = "Dependency cycle detected: " + cycle_description(cycle) + ".";
        if (!cycle.path.empty()) {
            diagnostic.asset_id = cycle.path.front();
        }
        diagnostic.object_type = "AssetDependency";
        diagnostic.field_path = "dependencies";
        result.add(std::move(diagnostic));
    }

    return result;
}

} // namespace retroforge::core
