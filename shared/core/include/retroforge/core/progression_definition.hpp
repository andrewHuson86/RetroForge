#pragma once

#include <cstddef>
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

// What happens to experience beyond the last threshold.
enum class ProgressionOverflow : std::uint8_t {
    discard, // Experience stops at the last threshold.
    keep     // It keeps counting, up to the integer limit.
};

// Granted once when its level is reached. "skill_points" is kept by the
// progression store; every other type needs a registered handler.
struct LevelReward {
    std::string id; // Unique within the definition; saved once claimed.
    std::uint32_t level{2};
    std::string type; // Such as "statistic", "item", "currency" or "ability".
    AssetId target{};
    std::string key;
    std::int64_t amount{};

    friend bool operator==(const LevelReward&, const LevelReward&) = default;
};

inline constexpr std::size_t max_progression_thresholds = 10000;

struct ProgressionData {
    // Total experience needed for levels 2, 3 and so on; strictly ascending.
    std::vector<std::int64_t> thresholds;
    ProgressionOverflow overflow{ProgressionOverflow::discard};
    // Named experience amounts, such as "defeat.wolf".
    std::map<std::string, std::int64_t> awards;
    std::vector<LevelReward> rewards;

    friend bool operator==(const ProgressionData&, const ProgressionData&) = default;
};

// An experience curve with its award rules and level rewards.
class ProgressionDefinition final : public AssetDefinition {
public:
    ProgressionDefinition(AssetMetadata metadata, ProgressionData data)
        : AssetDefinition(std::move(metadata)), data_(std::move(data)) {}

    [[nodiscard]] const ProgressionData& data() const noexcept { return data_; }
    [[nodiscard]] std::uint32_t max_level() const noexcept {
        return static_cast<std::uint32_t>(data_.thresholds.size()) + 1;
    }
    // The level that an experience total has reached.
    [[nodiscard]] std::uint32_t level_at(std::int64_t experience) const noexcept;
    // Structure only; see check_progression_references.
    [[nodiscard]] Result<void> validate() const;

private:
    ProgressionData data_;
};

// Fails if the asset is missing or is not a progression definition.
[[nodiscard]] Result<std::shared_ptr<const ProgressionDefinition>> find_progression_definition(
    const AssetRegistry& registry, const AssetId& id);

// Checks the targets of item, currency and reputation rewards.
[[nodiscard]] Result<void> check_progression_references(const ProgressionData& data,
                                                        const AssetRegistry& registry);

class ProgressionDefinitionValidator final : public IObjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetDefinition& asset) const override;
};

// Reports broken reward references of valid progression definitions.
class ProgressionReferenceValidator final : public IProjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetRegistry& registry) const override;
};

// The common asset document with an added "progression" object.
class JsonProgressionDefinitionCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(
        const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

} // namespace retroforge::core
