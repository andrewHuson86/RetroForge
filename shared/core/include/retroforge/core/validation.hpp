#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/result.hpp>

namespace retroforge::core {

enum class ValidationSeverity {
    info,
    warning,
    error
};

struct ValidationMessage {
    ValidationSeverity severity{ValidationSeverity::error};
    std::string code;
    std::string message;
    std::optional<AssetId> asset_id;
    std::string object_type;
    std::string field_path;
    std::string file_path;

    friend bool operator==(const ValidationMessage&, const ValidationMessage&) = default;
};

class ValidationResult {
public:
    void add(ValidationMessage message);
    void append(const ValidationResult& other,
                std::optional<AssetId> default_asset_id = std::nullopt);

    [[nodiscard]] const std::vector<ValidationMessage>& messages() const noexcept {
        return messages_;
    }
    [[nodiscard]] std::size_t size() const noexcept { return messages_.size(); }
    [[nodiscard]] bool empty() const noexcept { return messages_.empty(); }
    [[nodiscard]] std::size_t count(ValidationSeverity severity) const noexcept;
    [[nodiscard]] bool has_errors() const noexcept;
    [[nodiscard]] bool has_warnings() const noexcept;
    [[nodiscard]] bool can_compile() const noexcept { return !has_errors(); }

private:
    std::vector<ValidationMessage> messages_;
};


struct ValidationRuleSettings {
    bool enabled{true};
    std::optional<ValidationSeverity> severity_override;
};

// A profile controls diagnostics by their stable, exact diagnostic code.
// Unconfigured codes remain enabled and retain the severity assigned by validators.
class ValidationProfile {
public:
    explicit ValidationProfile(std::string name = "custom") : name_(std::move(name)) {}

    [[nodiscard]] static ValidationProfile editor();
    [[nodiscard]] static ValidationProfile runtime();
    [[nodiscard]] static ValidationProfile build();

    [[nodiscard]] Result<void> configure_rule(
        std::string diagnostic_code, ValidationRuleSettings settings);
    [[nodiscard]] const ValidationRuleSettings* rule_settings(
        std::string_view diagnostic_code) const;
    [[nodiscard]] ValidationResult apply(const ValidationResult& result) const;
    [[nodiscard]] const std::string& name() const noexcept { return name_; }

private:
    std::string name_;
    std::unordered_map<std::string, ValidationRuleSettings> rules_;
};

// Asset-specific rules are implemented independently of the validation runner.
class IObjectValidator {
public:
    virtual ~IObjectValidator() = default;
    [[nodiscard]] virtual ValidationResult validate(
        const AssetDefinition& asset) const = 0;
};

// Project-wide rules can inspect relationships and configuration across assets.
class IProjectValidator {
public:
    virtual ~IProjectValidator() = default;
    [[nodiscard]] virtual ValidationResult validate(
        const AssetRegistry& registry) const = 0;
};

class ValidationRunner {
public:
    [[nodiscard]] static ValidationResult validate_asset(
        const std::shared_ptr<const AssetDefinition>& asset,
        const std::vector<std::shared_ptr<const IObjectValidator>>& validators);
    [[nodiscard]] static ValidationResult validate_asset(
        const std::shared_ptr<const AssetDefinition>& asset,
        const std::vector<std::shared_ptr<const IObjectValidator>>& validators,
        const ValidationProfile& profile);

    [[nodiscard]] static ValidationResult validate_project(
        const AssetRegistry& registry,
        const std::vector<std::shared_ptr<const IObjectValidator>>& object_validators,
        const std::vector<std::shared_ptr<const IProjectValidator>>& project_validators);
    [[nodiscard]] static ValidationResult validate_project(
        const AssetRegistry& registry,
        const std::vector<std::shared_ptr<const IObjectValidator>>& object_validators,
        const std::vector<std::shared_ptr<const IProjectValidator>>& project_validators,
        const ValidationProfile& profile);
};

[[nodiscard]] std::string format_diagnostics(const ValidationResult& result);

} // namespace retroforge::core
