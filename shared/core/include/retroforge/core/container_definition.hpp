#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <retroforge/core/asset_model.hpp>
#include <retroforge/core/validation.hpp>

namespace retroforge::core {

// The dependency roles of a container definition. All are optional.
inline constexpr std::string_view container_key_role = "key";        // An item.
inline constexpr std::string_view container_sprite_role = "sprite";
inline constexpr std::string_view container_open_animation_role = "animation.open";
// A role prefix followed by a game-chosen name, such as "content.coins". An item.
inline constexpr std::string_view container_content_prefix = "content.";

struct ContainerData {
    // Starting quantity for each "content.<name>" dependency, by name.
    std::map<std::string, std::uint32_t> contents;
    std::uint32_t max_stacks{}; // Inventory limit; 0 is unlimited.
    std::uint64_t max_weight{}; // Inventory limit; 0 is unlimited.
    bool locked{};              // Starts locked; needs a key.
    bool consume_key{};         // Unlocking uses up one key.
    bool auto_collect{};        // Opening moves what fits to the opener.

    friend bool operator==(const ContainerData&, const ContainerData&) = default;
};

// Describes a kind of container. Runtime state belongs to engine::Container.
class ContainerDefinition final : public AssetDefinition {
public:
    ContainerDefinition(AssetMetadata metadata, ContainerData data)
        : AssetDefinition(std::move(metadata)), data_(std::move(data)) {}

    [[nodiscard]] const ContainerData& data() const noexcept { return data_; }
    [[nodiscard]] std::optional<AssetId> key_id() const;
    [[nodiscard]] std::optional<AssetId> sprite_id() const;
    [[nodiscard]] std::optional<AssetId> open_animation_id() const;
    [[nodiscard]] std::optional<AssetId> content_id(std::string_view name) const;
    // Checks everything that does not need the other assets.
    [[nodiscard]] Result<void> validate() const;

private:
    ContainerData data_;
};

// Reports ContainerDefinition::validate() through the validation framework.
class ContainerDefinitionValidator final : public IObjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetDefinition& asset) const override;
};

// Reports dependencies of the wrong kind. Assets that do not exist are left to
// AssetDependencyGraphValidator.
class ContainerReferenceValidator final : public IProjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetRegistry& registry) const override;
};

// The common asset document with an added "container" object.
class JsonContainerDefinitionCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(
        const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

} // namespace retroforge::core
