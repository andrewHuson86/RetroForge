#include <retroforge/core/skill_definition.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/currency_definition.hpp>
#include <retroforge/core/item_definition.hpp>
#include <retroforge/core/reputation_definition.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>
#include <retroforge/core/progression_definition.hpp>

#include <algorithm>
#include <limits>
#include <map>
#include <set>

#include <nlohmann/json.hpp>

#include "requirement_json.hpp"

namespace retroforge::core {
namespace {

using Json = nlohmann::ordered_json;
using Definition = std::shared_ptr<const AssetDefinition>;

Error unreadable(std::string message) {
    return {ErrorCategory::serialization, "invalid_skill_data", std::move(message)};
}

Result<void> reject(const char* code, const char* message) {
    return Result<void>::failure({ErrorCategory::invalid_argument, code, message});
}

bool blank(const std::string& text) {
    return text.find_first_not_of(" \t\r\n") == std::string::npos;
}

bool unique_names(const std::vector<std::string>& names) {
    std::set<std::string> seen;
    return std::all_of(names.begin(), names.end(), [&](const std::string& name) {
        return !blank(name) && seen.insert(name).second;
    });
}

// Removes nodes whose prerequisites are all removed; any left are in or behind a
// cycle. Iterative, so a long chain cannot exhaust the stack.
bool acyclic(const std::vector<SkillNode>& nodes) {
    std::map<std::string, std::size_t> waiting;
    std::map<std::string, std::vector<std::string>> dependents;
    std::vector<std::string> ready;
    for (const auto& node : nodes) {
        waiting[node.id] = node.prerequisites.size();
        if (node.prerequisites.empty()) ready.push_back(node.id);
        for (const auto& needed : node.prerequisites) dependents[needed.node].push_back(node.id);
    }
    std::size_t removed = 0;
    while (!ready.empty()) {
        const std::string id = std::move(ready.back());
        ready.pop_back();
        ++removed;
        for (const auto& next : dependents[id]) {
            if (--waiting[next] == 0) ready.push_back(next);
        }
    }
    return removed == nodes.size();
}

bool read_number(const Json& object, const char* key, std::uint32_t& output) {
    const auto it = object.find(key);
    if (it == object.end()) return true; // Keeps the default.
    if (!it->is_number_unsigned() ||
        it->get<std::uint64_t>() > std::numeric_limits<std::uint32_t>::max()) {
        return false;
    }
    output = it->get<std::uint32_t>();
    return true;
}

bool read_text(const Json& object, const char* key, std::string& output) {
    const auto it = object.find(key);
    if (it == object.end() || !it->is_string()) return false;
    output = it->get<std::string>();
    return true;
}

// Each entry is {"<id_key>": ..., "<count_key>": positive integer}.
template <typename Count>
bool read_costs(const Json& node, const char* key, const char* id_key, const char* count_key,
                std::map<AssetId, Count>& output) {
    const auto list = node.find(key);
    if (list == node.end()) return true;
    if (!list->is_array()) return false;
    for (const auto& entry : *list) {
        std::string text;
        if (!entry.is_object() || !read_text(entry, id_key, text) || !entry.contains(count_key) ||
            !entry[count_key].is_number_unsigned() ||
            entry[count_key].template get<std::uint64_t>() > std::numeric_limits<Count>::max()) {
            return false;
        }
        const auto id = AssetId::parse(text);
        if (!id ||
            !output.emplace(id.value(), entry[count_key].template get<Count>()).second) {
            return false;
        }
    }
    return true;
}

template <typename Count>
Json write_costs(const std::map<AssetId, Count>& costs, const char* id_key,
                 const char* count_key) {
    Json list = Json::array();
    for (const auto& [id, count] : costs) {
        list.push_back({{id_key, id.to_string()}, {count_key, count}});
    }
    return list;
}

template <typename Count> bool valid_costs(const std::map<AssetId, Count>& costs) {
    return std::all_of(costs.begin(), costs.end(), [](const auto& cost) {
        return !cost.first.is_null() && cost.second > 0;
    });
}

bool read_tree(const Json& object, SkillTreeData& data) {
    if (!object.is_object() || !object.contains("branches") || !object["branches"].is_array() ||
        !object.contains("nodes") || !object["nodes"].is_array()) {
        return false;
    }
    for (const auto& branch : object["branches"]) {
        if (!branch.is_string()) return false;
        data.branches.push_back(branch.get<std::string>());
    }
    for (const auto& entry : object["nodes"]) {
        SkillNode node;
        if (!entry.is_object() || !read_text(entry, "id", node.id) ||
            !read_text(entry, "branch", node.branch) ||
            !read_number(entry, "max_rank", node.max_rank) ||
            !read_number(entry, "cost", node.cost) || !read_number(entry, "level", node.level)) {
            return false;
        }
        if (entry.contains("prerequisites")) {
            if (!entry["prerequisites"].is_array()) return false;
            for (const auto& value : entry["prerequisites"]) {
                SkillPrerequisite needed;
                if (!value.is_object() || !read_text(value, "node", needed.node) ||
                    !read_number(value, "rank", needed.rank)) {
                    return false;
                }
                node.prerequisites.push_back(std::move(needed));
            }
        }
        if (entry.contains("conditions")) {
            if (!entry["conditions"].is_array()) return false;
            for (const auto& value : entry["conditions"]) {
                if (!value.is_string()) return false;
                node.conditions.push_back(value.get<std::string>());
            }
        }
        if (entry.contains("ability")) {
            std::string text;
            if (!read_text(entry, "ability", text)) return false;
            const auto id = AssetId::parse(text);
            if (!id) return false;
            node.ability = id.value();
        }
        if (entry.contains("requirements")) {
            if (!entry["requirements"].is_array()) return false;
            for (const auto& value : entry["requirements"]) {
                QuestRequirement need;
                if (!value.is_object() || !detail::read_requirement(value, need)) return false;
                node.requirements.push_back(std::move(need));
            }
        }
        if (!read_costs(entry, "item_costs", "item_id", "quantity", node.item_costs) ||
            !read_costs(entry, "currency_costs", "currency_id", "amount", node.currency_costs)) {
            return false;
        }
        data.nodes.push_back(std::move(node));
    }
    return true;
}

template <typename Type>
Result<std::shared_ptr<const Type>> find_as(const AssetRegistry& registry, const AssetId& id,
                                            const char* code, const char* message) {
    using Found = Result<std::shared_ptr<const Type>>;
    const auto asset = registry.find(id);
    if (!asset) return Found::failure(asset.error());
    auto typed = std::dynamic_pointer_cast<const Type>(asset.value());
    if (!typed) return Found::failure({ErrorCategory::invalid_argument, code, message});
    return Found::success(std::move(typed));
}

// The envelope document with one more object in the asset.
Result<std::string> write(AssetKind kind, const AssetDefinition& definition, const char* key,
                          Json value) {
    const auto envelope = JsonAssetDefinitionCodec{kind}.serialize(definition);
    if (!envelope) return envelope;
    Json document = Json::parse(envelope.value());
    document["asset"][key] = std::move(value);
    try {
        return Result<std::string>::success(document.dump(2));
    } catch (const nlohmann::json::exception&) {
        // dump() throws for strings that are not valid UTF-8.
        return Result<std::string>::failure(unreadable("Skill text is not valid UTF-8."));
    }
}

void report(ValidationResult& result, const AssetDefinition& asset, const Error& error,
            const char* type) {
    ValidationMessage message;
    message.code = "asset.skill." + error.code;
    message.message = error.message;
    message.asset_id = asset.id();
    message.object_type = type;
    result.add(std::move(message));
}

} // namespace

Result<void> AbilityDefinition::validate() const {
    if (const auto common = metadata().validate(); !common) return common;
    if (kind() != AssetKind::ability_definition) {
        return reject("invalid_asset_kind",
                      "An ability definition must have the ability_definition kind.");
    }
    if (data_.activation != AbilityActivation::passive &&
        data_.activation != AbilityActivation::activated) {
        return reject("invalid_ability", "The activation is unknown.");
    }
    return Result<void>::success();
}

const SkillNode* SkillTreeDefinition::node(std::string_view id) const noexcept {
    for (const auto& candidate : data_.nodes) {
        if (candidate.id == id) return &candidate;
    }
    return nullptr;
}

Result<void> SkillTreeDefinition::validate() const {
    if (const auto common = metadata().validate(); !common) return common;
    if (kind() != AssetKind::skill_tree_definition) {
        return reject("invalid_asset_kind",
                      "A skill tree must have the skill_tree_definition kind.");
    }
    if (data_.branches.empty() || !unique_names(data_.branches)) {
        return reject("invalid_skill_branch", "Branches need unique names.");
    }
    if (data_.nodes.empty()) return reject("invalid_skill_node", "A tree needs nodes.");
    std::map<std::string, std::uint32_t> ranks;
    for (const auto& entry : data_.nodes) {
        if (blank(entry.id) || !ranks.emplace(entry.id, entry.max_rank).second ||
            entry.max_rank == 0 || entry.level == 0 ||
            std::find(data_.branches.begin(), data_.branches.end(), entry.branch) ==
                data_.branches.end() ||
            !unique_names(entry.conditions) || !valid_costs(entry.item_costs) ||
            !valid_costs(entry.currency_costs) ||
            !std::all_of(entry.requirements.begin(), entry.requirements.end(),
                         detail::valid_requirement)) {
            return reject("invalid_skill_node", "A skill node is invalid.");
        }
    }
    for (const auto& entry : data_.nodes) {
        std::set<std::string> seen;
        for (const auto& needed : entry.prerequisites) {
            const auto found = ranks.find(needed.node);
            if (found == ranks.end() || needed.rank == 0 || needed.rank > found->second ||
                !seen.insert(needed.node).second) {
                return reject("invalid_skill_prerequisite",
                              "A prerequisite is unknown, repeated or impossible.");
            }
        }
    }
    if (!acyclic(data_.nodes)) {
        return reject("skill_cycle", "Skill prerequisites form a cycle.");
    }
    return Result<void>::success();
}

Result<std::shared_ptr<const AbilityDefinition>> find_ability_definition(
    const AssetRegistry& registry, const AssetId& id) {
    return find_as<AbilityDefinition>(registry, id, "not_an_ability",
                                      "The asset is not an ability definition.");
}

Result<std::shared_ptr<const SkillTreeDefinition>> find_skill_tree_definition(
    const AssetRegistry& registry, const AssetId& id) {
    return find_as<SkillTreeDefinition>(registry, id, "not_a_skill_tree",
                                        "The asset is not a skill tree.");
}

Result<void> check_skill_tree_references(const SkillTreeData& data,
                                         const AssetRegistry& registry) {
    std::uint32_t reachable = 1;
    for (const auto& asset : registry.enumerate()) {
        const auto* progression = dynamic_cast<const ProgressionDefinition*>(asset.get());
        if (progression != nullptr && progression->validate()) {
            reachable = std::max(reachable, progression->max_level());
        }
    }
    for (const auto& node : data.nodes) {
        if (node.level > reachable) {
            return reject("unreachable_level", "No progression reaches a node's level.");
        }
        const Error broken{ErrorCategory::invalid_argument, "invalid_reference",
                           "A node requirement or cost target is missing."};
        for (const auto& need : node.requirements) {
            if (need.type == QuestRequirementType::quest_status &&
                !find_quest_definition(registry, need.target)) {
                return Result<void>::failure(broken);
            }
            if (need.type == QuestRequirementType::item &&
                !find_item_definition(registry, need.target)) {
                return Result<void>::failure(broken);
            }
            if (need.type == QuestRequirementType::reputation &&
                !find_reputation_definition(registry, need.target)) {
                return Result<void>::failure(broken);
            }
        }
        for (const auto& [item, quantity] : node.item_costs) {
            if (!find_item_definition(registry, item)) return Result<void>::failure(broken);
        }
        for (const auto& [currency, amount] : node.currency_costs) {
            if (!find_currency_definition(registry, currency)) {
                return Result<void>::failure(broken);
            }
        }
        if (node.ability.is_null()) continue;
        const auto ability = find_ability_definition(registry, node.ability);
        if (!ability || !ability.value()->validate()) {
            return reject("invalid_reference", "A node ability is missing or invalid.");
        }
    }
    return Result<void>::success();
}

ValidationResult SkillDefinitionValidator::validate(const AssetDefinition& asset) const {
    ValidationResult result;
    if (!asset.metadata().validate()) return result; // Reported elsewhere.
    if (const auto* ability = dynamic_cast<const AbilityDefinition*>(&asset)) {
        if (const auto valid = ability->validate(); !valid) {
            report(result, asset, valid.error(), "AbilityDefinition");
        }
    } else if (const auto* tree = dynamic_cast<const SkillTreeDefinition*>(&asset)) {
        if (const auto valid = tree->validate(); !valid) {
            report(result, asset, valid.error(), "SkillTreeDefinition");
        }
    }
    return result;
}

ValidationResult SkillReferenceValidator::validate(const AssetRegistry& registry) const {
    ValidationResult result;
    for (const auto& asset : registry.enumerate()) {
        const auto* tree = dynamic_cast<const SkillTreeDefinition*>(asset.get());
        if (tree == nullptr || !tree->validate()) continue;
        if (const auto found = check_skill_tree_references(tree->data(), registry); !found) {
            report(result, *tree, found.error(), "SkillTreeDefinition");
        }
    }
    return result;
}

AssetKind JsonAbilityDefinitionCodec::supported_kind() const noexcept {
    return AssetKind::ability_definition;
}

Result<std::string> JsonAbilityDefinitionCodec::serialize(
    const AssetDefinition& definition) const {
    const auto* ability = dynamic_cast<const AbilityDefinition*>(&definition);
    if (ability == nullptr || !ability->validate()) {
        return Result<std::string>::failure(unreadable("The asset is not a valid ability."));
    }
    const bool activated = ability->data().activation == AbilityActivation::activated;
    return write(supported_kind(), definition, "ability",
                 {{"activation", activated ? "activated" : "passive"}});
}

Result<Definition> JsonAbilityDefinitionCodec::deserialize(std::string_view serialized) const {
    // Validates the document and envelope, so the parse below cannot fail.
    const auto envelope = JsonAssetDefinitionCodec{supported_kind()}.deserialize(serialized);
    if (!envelope) return envelope;
    const Json document = Json::parse(serialized.begin(), serialized.end());
    const Json& asset = document.at("asset");
    std::string activation;
    if (!asset.contains("ability") || !asset["ability"].is_object() ||
        !read_text(asset["ability"], "activation", activation) ||
        (activation != "passive" && activation != "activated")) {
        return Result<Definition>::failure(unreadable("The ability is missing or invalid."));
    }
    auto ability = std::make_shared<AbilityDefinition>(
        envelope.value()->metadata(),
        AbilityData{activation == "activated" ? AbilityActivation::activated
                                              : AbilityActivation::passive});
    if (const auto valid = ability->validate(); !valid) {
        return Result<Definition>::failure(unreadable(valid.error().message));
    }
    return Result<Definition>::success(std::move(ability));
}

AssetKind JsonSkillTreeDefinitionCodec::supported_kind() const noexcept {
    return AssetKind::skill_tree_definition;
}

Result<std::string> JsonSkillTreeDefinitionCodec::serialize(
    const AssetDefinition& definition) const {
    const auto* tree = dynamic_cast<const SkillTreeDefinition*>(&definition);
    if (tree == nullptr || !tree->validate()) {
        return Result<std::string>::failure(unreadable("The asset is not a valid skill tree."));
    }
    Json nodes = Json::array();
    for (const auto& node : tree->data().nodes) {
        Json prerequisites = Json::array();
        for (const auto& needed : node.prerequisites) {
            prerequisites.push_back({{"node", needed.node}, {"rank", needed.rank}});
        }
        Json entry = {{"id", node.id},
                      {"branch", node.branch},
                      {"max_rank", node.max_rank},
                      {"cost", node.cost},
                      {"level", node.level},
                      {"prerequisites", std::move(prerequisites)},
                      {"conditions", node.conditions}};
        entry["requirements"] = detail::write_requirements(node.requirements);
        entry["item_costs"] = write_costs(node.item_costs, "item_id", "quantity");
        entry["currency_costs"] = write_costs(node.currency_costs, "currency_id", "amount");
        if (!node.ability.is_null()) entry["ability"] = node.ability.to_string();
        nodes.push_back(std::move(entry));
    }
    return write(supported_kind(), definition, "skill_tree",
                 {{"branches", tree->data().branches}, {"nodes", std::move(nodes)}});
}

Result<Definition> JsonSkillTreeDefinitionCodec::deserialize(std::string_view serialized) const {
    const auto envelope = JsonAssetDefinitionCodec{supported_kind()}.deserialize(serialized);
    if (!envelope) return envelope;
    const Json document = Json::parse(serialized.begin(), serialized.end());
    const Json& asset = document.at("asset");
    SkillTreeData data;
    if (!asset.contains("skill_tree") || !read_tree(asset["skill_tree"], data)) {
        return Result<Definition>::failure(unreadable("A skill tree field is missing or invalid."));
    }
    auto tree = std::make_shared<SkillTreeDefinition>(envelope.value()->metadata(), std::move(data));
    if (const auto valid = tree->validate(); !valid) {
        return Result<Definition>::failure(unreadable(valid.error().message));
    }
    return Result<Definition>::success(std::move(tree));
}

} // namespace retroforge::core
