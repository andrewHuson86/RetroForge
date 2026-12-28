// Phase 14.8a: abilities and skill trees.
#include <catch2/catch_test_macros.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/engine/skills.hpp>
#include <retroforge/engine/trigger_system.hpp>

using namespace retroforge;
using core::AssetId;
using core::AssetKind;
using C = core::TriggerCategory;

namespace {

AssetId make_id(std::uint8_t n) {
    AssetId id;
    id.bytes[15] = n;
    return id;
}

const AssetId curve = make_id(1);
const AssetId dash = make_id(2);
const AssetId roll = make_id(3);
const AssetId tree = make_id(4);
const AssetId hero = make_id(200);
const AssetId companion = make_id(201);

core::AssetMetadata metadata(AssetId id, AssetKind kind) {
    core::AssetMetadata data;
    data.id = id;
    data.kind = kind;
    data.display_name = "asset";
    return data;
}

core::SkillTreeData skills_data() {
    core::SkillTreeData data;
    data.branches = {"agility"};
    core::SkillNode first{"step", "agility", 2, 1, 1, {}, {}, {}};
    core::SkillNode second{"dash", "agility", 1, 2, 2, {{"step", 2}}, {"trained"}, dash};
    data.nodes = {first, second};
    return data;
}

struct Recorder final : engine::IDomainNotificationSink {
    std::vector<engine::DomainNotification> seen;
    void publish(const engine::DomainNotification& notification) override {
        seen.push_back(notification);
    }
};

struct Project {
    core::AssetRegistry registry;
    Project() {
        core::ProgressionData levels;
        levels.thresholds = {100};
        levels.rewards = {{"points", 2, "skill_points", {}, "", 4},
                          {"roll", 2, "ability", roll, "", 1}};
        add(std::make_shared<core::ProgressionDefinition>(
            metadata(curve, AssetKind::progression_definition), levels));
        for (const auto& id : {dash, roll}) {
            add(std::make_shared<core::AbilityDefinition>(
                metadata(id, AssetKind::ability_definition), core::AbilityData{}));
        }
        add(std::make_shared<core::SkillTreeDefinition>(
            metadata(tree, AssetKind::skill_tree_definition), skills_data()));
    }
    void add(std::shared_ptr<core::AssetDefinition> asset) {
        REQUIRE(registry.register_asset(std::move(asset)));
    }
};

core::Result<void> check(const core::SkillTreeData& data) {
    return core::SkillTreeDefinition(metadata(tree, AssetKind::skill_tree_definition), data)
        .validate();
}

} // namespace

TEST_CASE("Skill tree validation rejects bad references, ranks and cycles", "[skills]") {
    Project project;
    REQUIRE(check(skills_data()));
    auto data = skills_data();
    data.nodes[0].prerequisites = {{"dash", 1}};
    CHECK(check(data).error().code == "skill_cycle");
    data = skills_data();
    data.nodes[1].prerequisites = {{"step", 3}};
    CHECK(check(data).error().code == "invalid_skill_prerequisite");
    data.nodes[1].prerequisites = {{"missing", 1}};
    CHECK(check(data).error().code == "invalid_skill_prerequisite");
    data = skills_data();
    data.nodes[0].branch = "missing";
    CHECK(check(data).error().code == "invalid_skill_node");

    REQUIRE(core::check_skill_tree_references(skills_data(), project.registry));
    data = skills_data();
    data.nodes[1].level = 3;
    CHECK(core::check_skill_tree_references(data, project.registry).error().code ==
          "unreachable_level");
    data = skills_data();
    data.nodes[1].ability = make_id(99);
    CHECK(core::check_skill_tree_references(data, project.registry).error().code ==
          "invalid_reference");
    CHECK(core::SkillReferenceValidator{}.validate(project.registry).messages().empty());
}

TEST_CASE("Ability and skill tree definitions round-trip through JSON", "[skills]") {
    const core::SkillTreeDefinition original(
        metadata(tree, AssetKind::skill_tree_definition), skills_data());
    const core::JsonSkillTreeDefinitionCodec trees;
    const auto written = trees.serialize(original);
    REQUIRE(written);
    const auto read = trees.deserialize(written.value());
    REQUIRE(read);
    CHECK(std::dynamic_pointer_cast<const core::SkillTreeDefinition>(read.value())->data() ==
          skills_data());

    const core::AbilityData data{core::AbilityActivation::activated};
    const core::JsonAbilityDefinitionCodec abilities;
    const auto ability = abilities.serialize(core::AbilityDefinition(
        metadata(dash, AssetKind::ability_definition), data));
    REQUIRE(ability);
    const auto loaded = abilities.deserialize(ability.value());
    REQUIRE(loaded);
    CHECK(std::dynamic_pointer_cast<const core::AbilityDefinition>(loaded.value())->data() == data);
    CHECK_FALSE(trees.deserialize(ability.value()));
}

TEST_CASE("Characters learn from one tree independently and persist", "[skills]") {
    Project project;
    engine::ProgressionStore progression(project.registry);
    engine::SkillStore skills(project.registry, progression);
    Recorder sink;
    skills.set_sink(&sink);
    engine::set_ability_reward_handler(progression, skills);
    REQUIRE(progression.add(hero, curve));
    REQUIRE(progression.add(companion, curve));

    CHECK(skills.learn_node(hero, tree, "step").error().code == "skills.points");
    REQUIRE(progression.award(hero, 100));
    CHECK(skills.has_ability(hero, roll)); // From the level reward.
    CHECK(skills.learn_node(hero, tree, "dash").error().code == "skills.condition");
    skills.set_condition_handler([](const AssetId&, const std::string&) { return true; });
    CHECK(skills.learn_node(hero, tree, "dash").error().code == "skills.prerequisite");
    REQUIRE(skills.learn_node(hero, tree, "step"));
    REQUIRE(skills.learn_node(hero, tree, "step"));
    CHECK(skills.learn_node(hero, tree, "step").error().code == "skills.max_rank");
    CHECK(progression.find(hero)->skill_points == 2);
    REQUIRE(skills.learn_node(hero, tree, "dash"));
    CHECK(progression.find(hero)->skill_points == 0);
    CHECK(skills.has_ability(hero, dash));
    CHECK(skills.rank(companion, tree, "step") == 0);
    CHECK_FALSE(skills.has_ability(companion, dash));
    // roll, two ranks, the dash node and its ability.
    CHECK(sink.seen.size() == 5);
    REQUIRE(skills.grant_ability(hero, roll));
    CHECK(sink.seen.size() == 5);
    CHECK_FALSE(skills.grant_ability(hero, make_id(99)));

    const auto saved = skills.serialize();
    REQUIRE(saved);
    engine::SkillStore restored(project.registry, progression);
    Recorder quiet;
    restored.set_sink(&quiet);
    REQUIRE(restored.load(saved.value()));
    CHECK(restored.rank(hero, tree, "step") == 2);
    CHECK(restored.has_ability(hero, dash));
    CHECK(restored.has_ability(hero, roll));
    CHECK(quiet.seen.empty());
    CHECK(restored.serialize().value() == saved.value());

    auto broken = saved.value();
    broken.replace(broken.find("\"step\": 2"), 9, "\"step\": 3");
    CHECK_FALSE(restored.load(broken));
    CHECK(restored.rank(hero, tree, "step") == 2);
}

namespace {

struct Context final : engine::IEventContext {
    std::uint64_t item_count(const AssetId&, const AssetId&) const override { return 0; }
    std::optional<std::int64_t> statistic(const AssetId&, const std::string&) const override {
        return std::nullopt;
    }
    bool world_flag(const AssetId&, const std::string&) const override { return false; }
    std::optional<core::EventValue> game_variable(const AssetId&,
                                                  const std::string&) const override {
        return std::nullopt;
    }
};

} // namespace

TEST_CASE("Skill notifications trigger events that grant abilities", "[skills]") {
    Project project;
    core::EventData data;
    core::EventAction action;
    action.id = "grant";
    action.type = "ability.grant";
    action.parameters = {{"ability", core::literal(roll)}};
    data.actions = {action};
    project.add(std::make_shared<core::EventDefinition>(
        metadata(make_id(11), AssetKind::event_definition), data));
    core::TriggerData trigger;
    trigger.category = C::skill_node_learned;
    trigger.event = {core::DefinitionScope::asset, make_id(11)};
    trigger.match = {{"node_id", core::literal(std::string("step"))}};
    project.add(std::make_shared<core::TriggerDefinition>(
        metadata(make_id(12), AssetKind::trigger_definition), trigger));

    Context context;
    engine::ReputationStore reputation(project.registry);
    engine::QuestLog quests(project.registry, context, reputation);
    engine::EventInterpreter events(project.registry, context, reputation, quests);
    engine::TriggerSystem triggers(project.registry, events);
    triggers.set_error_listener(
        [](const AssetId&, const core::Error& error) { FAIL(error.message); });
    engine::ProgressionStore progression(project.registry);
    engine::SkillStore skills(project.registry, progression);
    skills.set_sink(&events);
    engine::set_skill_action_handlers(events, skills);
    REQUIRE(progression.add(hero, curve));
    REQUIRE(progression.award(hero, 100));
    CHECK_FALSE(skills.has_ability(hero, roll)); // No reward handler here.

    REQUIRE(skills.learn_node(hero, tree, "step"));
    REQUIRE(events.update({}));
    CHECK(skills.has_ability(hero, roll));
    CHECK(events.idle());
}
