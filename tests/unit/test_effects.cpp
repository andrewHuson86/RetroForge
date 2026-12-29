// Phase 14.8b: timed and periodic effects.
#include <catch2/catch_test_macros.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/json_asset_definition_codec.hpp>
#include <retroforge/engine/effects.hpp>
#include <retroforge/engine/trigger_system.hpp>

using namespace retroforge;
using core::AssetId;
using core::AssetKind;
using core::EffectData;
using core::EffectPhase;
using core::EffectPolarity;
using core::EffectStacking;
using core::EffectTiming;

namespace {

AssetId make_id(std::uint8_t n) {
    AssetId id;
    id.bytes[15] = n;
    return id;
}

const AssetId heal = make_id(1);
const AssetId poison = make_id(2);
const AssetId might = make_id(3);
const AssetId stone = make_id(4);
const AssetId iron = make_id(5);
const AssetId hero = make_id(200);
const AssetId foe = make_id(201);

core::AssetMetadata metadata(AssetId id) {
    core::AssetMetadata data;
    data.id = id;
    data.kind = AssetKind::effect_definition;
    data.display_name = "effect";
    return data;
}

EffectData poison_data() {
    EffectData data;
    data.timing = EffectTiming::periodic;
    data.polarity = EffectPolarity::harmful;
    data.stacking = EffectStacking::stack;
    data.duration_ms = 3000;
    data.interval_ms = 1000;
    data.max_stacks = 2;
    data.actions = {{EffectPhase::tick, "log", "hp", -5},
                    {EffectPhase::expire, "log", "expire", 1},
                    {EffectPhase::remove, "log", "remove", 1}};
    return data;
}

struct Recorder final : engine::IDomainNotificationSink {
    std::vector<engine::DomainNotification> seen;
    std::function<void(const engine::DomainNotification&)> react;
    void publish(const engine::DomainNotification& notification) override {
        seen.push_back(notification);
        if (react) react(notification);
    }
    template <typename Type>
    std::size_t count() const {
        std::size_t total = 0;
        for (const auto& entry : seen) total += std::holds_alternative<Type>(entry) ? 1u : 0u;
        return total;
    }
};

struct Project {
    core::AssetRegistry registry;
    engine::EffectStore effects{registry};
    Recorder recorder;
    std::vector<std::string> log;

    Project() {
        EffectData instant;
        instant.actions = {{EffectPhase::apply, "log", "hp", 10}};
        add(heal, instant);
        add(poison, poison_data());
        EffectData buff;
        buff.timing = EffectTiming::timed;
        buff.duration_ms = 2000;
        buff.modifiers = {{"strength", 3}};
        add(might, buff);
        EffectData skin;
        skin.timing = EffectTiming::timed;
        skin.stacking = EffectStacking::reject;
        skin.group = "skin";
        skin.dispellable = false;
        skin.modifiers = {{"armor", 2}};
        add(stone, skin);
        skin.stacking = EffectStacking::replace;
        add(iron, skin);
        effects.set_sink(&recorder);
        effects.set_handler("log", [this](const AssetId&, const std::string& name,
                                          std::int64_t amount) {
            log.push_back(name + " " + std::to_string(amount));
            return core::Result<void>::success();
        });
    }
    void add(AssetId id, const EffectData& data) {
        REQUIRE(registry.register_asset(
            std::make_shared<core::EffectDefinition>(metadata(id), data)));
    }
};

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

TEST_CASE("An expiry notification triggers an event", "[effects]") {
    Project project;
    core::AssetMetadata event_meta = metadata(make_id(20));
    event_meta.kind = AssetKind::event_definition;
    core::EventAction action;
    action.id = "say";
    action.type = "message.show";
    action.parameters = {{"text", core::literal(std::string("worn off"))}};
    core::EventData data;
    data.actions = {action};
    REQUIRE(project.registry.register_asset(
        std::make_shared<core::EventDefinition>(event_meta, data)));
    core::AssetMetadata trigger_meta = metadata(make_id(21));
    trigger_meta.kind = AssetKind::trigger_definition;
    core::TriggerData trigger;
    trigger.category = core::TriggerCategory::effect_expired;
    trigger.event = {core::DefinitionScope::asset, make_id(20)};
    trigger.match = {{"effect_id", core::literal(might)}};
    REQUIRE(project.registry.register_asset(
        std::make_shared<core::TriggerDefinition>(trigger_meta, trigger)));

    Context context;
    engine::ReputationStore reputation(project.registry);
    engine::QuestLog quests(project.registry, context, reputation);
    engine::EventInterpreter events(project.registry, context, reputation, quests);
    engine::TriggerSystem triggers(project.registry, events);
    triggers.set_error_listener(
        [](const AssetId&, const core::Error& error) { FAIL(error.message); });
    int said = 0;
    REQUIRE(events.set_handler("message.show", [&](const engine::ActionCall&) {
        ++said;
        return core::Result<std::optional<core::EventValue>>::success(std::nullopt);
    }));
    project.effects.set_sink(&events);
    REQUIRE(project.effects.apply(hero, might));
    REQUIRE(project.effects.update(2000));
    REQUIRE(events.update({}));
    CHECK(said == 1);
}

TEST_CASE("Effect definitions are validated and round trip", "[effects]") {
    const core::JsonEffectDefinitionCodec codec;
    const core::EffectDefinition effect(metadata(poison), poison_data());
    const auto text = codec.serialize(effect);
    REQUIRE(text);
    const auto loaded = codec.deserialize(text.value());
    REQUIRE(loaded);
    CHECK(dynamic_cast<const core::EffectDefinition&>(*loaded.value()).data() == poison_data());
    CHECK_FALSE(codec.deserialize("{}"));

    const auto invalid = [](auto change) {
        auto data = poison_data();
        change(data);
        return !core::EffectDefinition(metadata(poison), data).validate();
    };
    CHECK(invalid([](EffectData& d) { d.interval_ms = 1; }));
    CHECK(invalid([](EffectData& d) { d.duration_ms = 500; }));
    CHECK(invalid([](EffectData& d) { d.stacking = EffectStacking::refresh; }));
    CHECK(invalid([](EffectData& d) { d.duration_ms = 0; })); // Expire actions.
    CHECK(invalid([](EffectData& d) { d.timing = EffectTiming::immediate; }));
    CHECK(invalid([](EffectData& d) { d.actions.clear(); }));
}

TEST_CASE("Periodic effects tick, stack and expire in any time split", "[effects]") {
    for (const std::uint32_t slice : {100u, 700u, 5000u}) {
        Project project;
        REQUIRE(project.effects.apply(hero, poison, foe));
        REQUIRE(project.effects.apply(hero, poison, foe));
        REQUIRE(project.effects.apply(hero, poison, foe)); // Already at two stacks.
        for (std::uint32_t time = 0; time < 5000; time += slice) {
            REQUIRE(project.effects.update(slice));
        }
        CHECK(project.log ==
              std::vector<std::string>{"hp -10", "hp -10", "hp -10", "expire 2"});
        CHECK(project.recorder.count<engine::EffectChanged>() == 2);
        CHECK(project.recorder.count<engine::EffectTicked>() == 3);
        CHECK(project.recorder.count<engine::EffectExpired>() == 1);
        CHECK(project.effects.active(hero).empty());
    }
}

TEST_CASE("Immediate, replacement, rejection and dispelling", "[effects]") {
    Project project;
    auto& effects = project.effects;
    REQUIRE(effects.apply(hero, heal));
    CHECK(project.log == std::vector<std::string>{"hp 10"});
    CHECK(effects.active(hero).empty());

    REQUIRE(effects.apply(hero, stone));
    CHECK(effects.apply(hero, stone).error().code == "effects.active");
    REQUIRE(effects.apply(hero, iron)); // Same group.
    REQUIRE(effects.apply(hero, might));
    REQUIRE(effects.apply(hero, poison));
    CHECK(effects.active(hero).size() == 3);
    CHECK(effects.modifiers(hero) == core::EquipmentStats{{"armor", 2}, {"strength", 3}});
    CHECK(project.recorder.count<engine::EffectRemoved>() == 1);

    CHECK(effects.dispel(hero, EffectPolarity::harmful).value() == 1);
    CHECK(project.log.back() == "remove 1");
    CHECK(effects.dispel(hero, EffectPolarity::beneficial).value() == 1); // Not iron.
    REQUIRE(effects.remove(hero, iron));
    CHECK_FALSE(effects.remove(hero, iron));
    CHECK(effects.modifiers(hero).empty());
}

TEST_CASE("Failed effect operations are reported", "[effects]") {
    core::AssetRegistry registry;
    REQUIRE(registry.register_asset(
        std::make_shared<core::EffectDefinition>(metadata(poison), poison_data())));
    engine::EffectStore effects{registry};
    CHECK(effects.apply(hero, poison).error().code == "effects.handler");
    CHECK(effects.active(hero).empty());
    CHECK_FALSE(effects.apply(hero, might));
    effects.set_handler("log", [](const AssetId&, const std::string&, std::int64_t) {
        return core::Result<void>::failure(
            {core::ErrorCategory::invalid_argument, "test.failed", "No."});
    });
    REQUIRE(effects.apply(hero, poison));
    CHECK(effects.update(3000).error().code == "test.failed");
    CHECK(effects.active(hero).empty()); // Time still passed.
    CHECK_FALSE(effects.update(engine::EffectStore::max_update_ms + 1));
}

TEST_CASE("Deliveries may change effects, and chains stop", "[effects]") {
    Project project;
    auto& effects = project.effects;
    std::string refused;
    project.recorder.react = [&](const engine::DomainNotification& notification) {
        if (!std::holds_alternative<engine::EffectApplied>(notification)) return;
        if (const auto again = effects.apply(hero, heal); !again) refused = again.error().code;
    };
    REQUIRE(effects.apply(hero, heal));
    CHECK(refused == "effects.recursion");
    CHECK(project.recorder.count<engine::EffectApplied>() == engine::EffectStore::max_chain);

    project.recorder.react = [&](const engine::DomainNotification& notification) {
        if (!std::holds_alternative<engine::EffectTicked>(notification)) return;
        CHECK_FALSE(effects.update(1));
        CHECK_FALSE(effects.serialize());
        CHECK(effects.remove(hero, poison));
    };
    REQUIRE(effects.apply(hero, poison));
    REQUIRE(effects.update(5000));
    CHECK(project.recorder.count<engine::EffectTicked>() == 1);
    CHECK(project.recorder.count<engine::EffectExpired>() == 0);
}

TEST_CASE("Effects save and restore remaining time", "[effects]") {
    Project first;
    REQUIRE(first.effects.apply(hero, poison, foe));
    REQUIRE(first.effects.apply(hero, might));
    REQUIRE(first.effects.update(1500));
    const auto saved = first.effects.serialize();
    REQUIRE(saved);

    Project second;
    REQUIRE(second.effects.load(saved.value()));
    CHECK(second.recorder.seen.empty());
    CHECK(second.log.empty());
    CHECK(second.effects.serialize().value() == saved.value());
    CHECK(second.effects.modifiers(hero).at("strength") == 3);
    REQUIRE(second.effects.update(499));
    CHECK(second.log.empty());
    REQUIRE(second.effects.update(1));
    CHECK(second.log == std::vector<std::string>{"hp -5"});
    REQUIRE(second.effects.update(1000));
    CHECK(second.effects.active(hero).empty());

    CHECK_FALSE(second.effects.load("{}"));
    auto broken = saved.value();
    broken.replace(broken.find("\"stacks\": 1"), 11, "\"stacks\": 9");
    CHECK_FALSE(second.effects.load(broken));
}

TEST_CASE("Effect notifications can be trigger payloads", "[effects]") {
    using C = core::TriggerCategory;
    CHECK(core::payload_field(C::effect_applied, "actor_id") == core::ValueType::id);
    CHECK(core::payload_field(C::effect_ticked, "source_id") == core::ValueType::id);
    CHECK(core::payload_field(C::effect_changed, "after") == core::ValueType::integer);
    CHECK(core::payload_field(C::effect_removed, "reason") == core::ValueType::text);
    CHECK_FALSE(core::payload_field(C::effect_expired, "reason"));
}

TEST_CASE("Health effects stay within a character's limits", "[effects]") {
    Project project;
    core::AssetMetadata layout = metadata(make_id(30));
    layout.kind = AssetKind::equipment_layout;
    REQUIRE(project.registry.register_asset(std::make_shared<core::EquipmentLayout>(
        layout, core::EquipmentLayoutData{{"hand"}, {"weapon"}})));
    core::AssetMetadata info = metadata(make_id(31));
    info.kind = AssetKind::character_definition;
    info.dependencies = {{make_id(30), "layout"}};
    const core::CharacterData data{{}, 20, core::movement_capability::walk, {}, "idle", 4, 50};
    REQUIRE(project.registry.register_asset(
        std::make_shared<core::CharacterDefinition>(info, data)));
    auto character = engine::Character::create(project.registry, make_id(31));
    REQUIRE(character);
    engine::Character& someone = *character.value();
    engine::set_health_effect_handler(project.effects, [&](const AssetId& id) {
        return id == hero ? &someone : nullptr;
    });
    EffectData hurt;
    hurt.actions = {{EffectPhase::apply, "health", "", -15}};
    project.add(make_id(32), hurt);
    REQUIRE(someone.set_health(20));
    REQUIRE(project.effects.apply(hero, make_id(32)));
    CHECK(someone.health() == 5);
    REQUIRE(project.effects.apply(hero, make_id(32)));
    CHECK(someone.health() == 0);
    CHECK(project.effects.apply(foe, make_id(32)).error().code == "effects.target");
}
