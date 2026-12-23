#pragma once

#include <retroforge/core/validation.hpp>

namespace retroforge::core {

// Validates every common AssetMetadata invariant and emits one diagnostic per issue.
class AssetMetadataValidator final : public IObjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetDefinition& asset) const override;
};

// Checks that registered dependency targets exist and that the dependency graph is acyclic.
class AssetDependencyGraphValidator final : public IProjectValidator {
public:
    [[nodiscard]] ValidationResult validate(const AssetRegistry& registry) const override;
};

} // namespace retroforge::core
