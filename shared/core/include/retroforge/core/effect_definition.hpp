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

enum class EffectTiming : std::uint8_t { immediate, timed, periodic };
enum class EffectPolarity : std::uint8_t { beneficial, harmful };
// What applying an effect the target already has does.
enum class EffectStacking : std::uint8_t {
    stack,   // Adds a stack up to max_stacks and restarts the duration.
    refresh, // Restarts the duration.
    replace, // Removes the old instance and applies a new one.
    reject   // Fails.
};
enum class EffectPhase : std::uint8_t { apply, tick, expire, remove };

inline constexpr std::uint32_t min_effect_interval_ms = 100;
inline constexpr std::uint32_t max_effect_stacks = 1000;
inline constexpr std::int64_t max_effect_amount = 1'000'000'000;

struct EffectAction {
    EffectPhase phase{EffectPhase::apply};
    std::string type; // Selects the handler, for example "health".
    std::string name; // What the handler changes; may be empty.
    std::int64_t amount{}; // Per stack.

    friend bool operator==(const EffectAction&, const EffectAction&) = default;
};

struct EffectData {
    EffectTiming timing{EffectTiming::immediate};
    EffectPolarity polarity{EffectPolarity::beneficial};
    EffectStacking stacking{EffectStacking::refresh};
    std::uint32_t duration_ms{}; // 0 lasts until removed (or is immediate).
    std::uint32_t interval_ms{}; // Periodic effects only.
    std::uint32_t max_stacks{1};
    bool dispellable{true};
    std::string group; // A target has one effect of a non-empty group.
    std::map<std::string, std::int64_t> modifiers; // Per stack, while active.
    std::vector<EffectAction> actions;             // Run in order.

    friend bool operator==(const EffectData&, const EffectData&) = default;
};

class EffectDefinition final : public AssetDefinition {
public:
    EffectDefinition(AssetMetadata metadata, EffectData data)
        : AssetDefinition(std::move(metadata)), data_(std::move(data)) {}

    [[nodiscard]] const EffectData& data() const noexcept { return data_; }
    [[nodiscard]] Result<void> validate() const;

private:
    EffectData data_;
};

// Fails if the asset is missing or of another kind.
[[nodiscard]] Result<std::shared_ptr<const EffectDefinition>> find_effect_definition(
    const AssetRegistry& registry, const AssetId& id);

class EffectDefinitionValidator final : public IObjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetDefinition& asset) const override;
};

// The common asset document with an added "effect" object.
class JsonEffectDefinitionCodec final : public IAssetDefinitionCodec {
public:
    [[nodiscard]] AssetKind supported_kind() const noexcept override;
    [[nodiscard]] Result<std::string> serialize(const AssetDefinition& definition) const override;
    [[nodiscard]] Result<std::shared_ptr<const AssetDefinition>> deserialize(
        std::string_view serialized) const override;
};

} // namespace retroforge::core
