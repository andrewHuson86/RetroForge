#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <retroforge/core/asset_model.hpp>
#include <retroforge/core/validation.hpp>

namespace retroforge::core {

class AssetRegistry;

enum class ReputationTargetType : std::uint8_t { faction, organization, individual };

// A named range of values. Both bounds are inclusive.
struct ReputationLevel {
    std::string id;   // Chosen by the game; unique within the definition.
    std::string name; // Shown to players; also unique.
    std::int64_t minimum{};
    std::int64_t maximum{};

    friend bool operator==(const ReputationLevel&, const ReputationLevel&) = default;
};

struct ReputationData {
    ReputationTargetType target_type{ReputationTargetType::faction};
    std::int64_t minimum{};
    std::int64_t maximum{};
    std::int64_t default_value{};
    // In ascending order, covering minimum to maximum without gaps or overlaps.
    std::vector<ReputationLevel> levels;

    friend bool operator==(const ReputationData&, const ReputationData&) = default;
};

// Describes one reputation target; its target ID is the asset ID.
class ReputationDefinition final : public AssetDefinition {
public:
    ReputationDefinition(AssetMetadata metadata, ReputationData data)
        : AssetDefinition(std::move(metadata)), data_(std::move(data)) {}

    [[nodiscard]] const ReputationData& data() const noexcept { return data_; }
    // Null if there is no such level.
    [[nodiscard]] const ReputationLevel* level(std::string_view id) const noexcept;
    // The level containing a value; null if the value is out of bounds.
    [[nodiscard]] const ReputationLevel* level_at(std::int64_t value) const noexcept;
    // Checks everything; a reputation definition refers to no other assets.
    [[nodiscard]] Result<void> validate() const;

private:
    ReputationData data_;
};

// Fails if the asset is missing or is not a reputation definition.
[[nodiscard]] Result<std::shared_ptr<const ReputationDefinition>> find_reputation_definition(
    const AssetRegistry& registry, const AssetId& id);

// Reports ReputationDefinition::validate() through the validation framework.
class ReputationDefinitionValidator final : public IObjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetDefinition& asset) const override;
};

// The common asset document with an added "reputation" object.
class JsonReputationDefinitionCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(
        const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

} // namespace retroforge::core
