#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <retroforge/core/asset_model.hpp>
#include <retroforge/core/validation.hpp>

namespace retroforge::core {

class AssetRegistry;

enum class SpellTarget : std::uint8_t {
    self,      // The caster.
    character, // A character, the caster included; attacks use this.
    object     // A world object.
};

inline constexpr std::uint32_t max_spell_cost = 1'000'000;

struct SpellData {
    AssetId ability{}; // An activated ability; having it is permanent access.
    SpellTarget target{SpellTarget::self};
    std::uint32_t range{};       // In game distance units; 0 is unlimited.
    std::uint32_t cooldown_ms{};
    std::uint32_t health_cost{}; // The caster must survive paying it.
    std::map<AssetId, std::uint32_t> item_costs; // Taken from the caster.
    std::vector<std::string> conditions;         // Decided by the game.
    std::vector<AssetId> effects; // Applied in order to a character target.
    std::string interaction;      // What is done to an object target.

    friend bool operator==(const SpellData&, const SpellData&) = default;
};

class SpellDefinition final : public AssetDefinition {
public:
    SpellDefinition(AssetMetadata metadata, SpellData data)
        : AssetDefinition(std::move(metadata)), data_(std::move(data)) {}

    [[nodiscard]] const SpellData& data() const noexcept { return data_; }
    [[nodiscard]] Result<void> validate() const;

private:
    SpellData data_;
};

// Fails if the asset is missing or of another kind.
[[nodiscard]] Result<std::shared_ptr<const SpellDefinition>> find_spell_definition(
    const AssetRegistry& registry, const AssetId& id);

// Checks that the ability is activated and that effects and items exist.
[[nodiscard]] Result<void> check_spell_references(const SpellData& data,
                                                  const AssetRegistry& registry);

class SpellDefinitionValidator final : public IObjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetDefinition& asset) const override;
};

// Reports broken references of valid spells.
class SpellReferenceValidator final : public IProjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetRegistry& registry) const override;
};

// The common asset document with an added "spell" object.
class JsonSpellDefinitionCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

} // namespace retroforge::core
