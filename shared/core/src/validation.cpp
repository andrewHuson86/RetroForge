#include <retroforge/core/validation.hpp>

#include <sstream>
#include <utility>

namespace retroforge::core {
namespace {

const char* severity_name(ValidationSeverity severity) noexcept {
    switch (severity) {
    case ValidationSeverity::info: return "INFO";
    case ValidationSeverity::warning: return "WARNING";
    case ValidationSeverity::error: return "ERROR";
    }
    return "UNKNOWN";
}

ValidationMessage runner_error(std::string code, std::string message,
                               std::optional<AssetId> asset_id = std::nullopt) {
    ValidationMessage diagnostic;
    diagnostic.severity = ValidationSeverity::error;
    diagnostic.code = std::move(code);
    diagnostic.message = std::move(message);
    diagnostic.asset_id = asset_id;
    return diagnostic;
}

} // namespace

void ValidationResult::add(ValidationMessage message) {
    messages_.push_back(std::move(message));
}

void ValidationResult::append(const ValidationResult& other,
                              std::optional<AssetId> default_asset_id) {
    messages_.reserve(messages_.size() + other.messages_.size());
    for (const auto& message : other.messages_) {
        auto copy = message;
        if (!copy.asset_id && default_asset_id) {
            copy.asset_id = default_asset_id;
        }
        messages_.push_back(std::move(copy));
    }
}

std::size_t ValidationResult::count(ValidationSeverity severity) const noexcept {
    std::size_t total = 0;
    for (const auto& message : messages_) {
        if (message.severity == severity) {
            ++total;
        }
    }
    return total;
}

bool ValidationResult::has_errors() const noexcept {
    return count(ValidationSeverity::error) != 0;
}

bool ValidationResult::has_warnings() const noexcept {
    return count(ValidationSeverity::warning) != 0;
}

ValidationResult ValidationRunner::validate_asset(
    const std::shared_ptr<const AssetDefinition>& asset,
    const std::vector<std::shared_ptr<const IObjectValidator>>& validators) {
    ValidationResult result;
    if (!asset) {
        result.add(runner_error("validation.null_asset",
                                "Cannot validate a null asset definition."));
        return result;
    }

    for (const auto& validator : validators) {
        if (!validator) {
            result.add(runner_error("validation.null_object_validator",
                                    "The object validator list contains a null validator.",
                                    asset->id()));
            continue;
        }
        result.append(validator->validate(*asset), asset->id());
    }
    return result;
}

ValidationResult ValidationRunner::validate_project(
    const AssetRegistry& registry,
    const std::vector<std::shared_ptr<const IObjectValidator>>& object_validators,
    const std::vector<std::shared_ptr<const IProjectValidator>>& project_validators) {
    ValidationResult result;

    for (const auto& asset : registry.enumerate()) {
        result.append(validate_asset(asset, object_validators));
    }

    for (const auto& validator : project_validators) {
        if (!validator) {
            result.add(runner_error("validation.null_project_validator",
                                    "The project validator list contains a null validator."));
            continue;
        }
        result.append(validator->validate(registry));
    }

    return result;
}

std::string format_diagnostics(const ValidationResult& result) {
    std::ostringstream output;
    for (std::size_t index = 0; index < result.messages().size(); ++index) {
        const auto& message = result.messages()[index];
        if (index != 0) {
            output << '\n';
        }

        output << '[' << severity_name(message.severity) << ']';
        if (!message.code.empty()) {
            output << ' ' << message.code;
        }
        if (message.asset_id) {
            output << " (asset " << message.asset_id->to_string() << ')';
        }
        if (!message.file_path.empty()) {
            output << " [" << message.file_path;
            if (!message.field_path.empty()) {
                output << ':' << message.field_path;
            }
            output << ']';
        } else if (!message.field_path.empty()) {
            output << " [" << message.field_path << ']';
        }
        if (!message.object_type.empty()) {
            output << " {" << message.object_type << '}';
        }
        if (!message.message.empty()) {
            output << ": " << message.message;
        }
    }
    return output.str();
}

} // namespace retroforge::core
