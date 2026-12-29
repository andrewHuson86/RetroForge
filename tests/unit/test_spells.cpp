// Phase 14.8c: spell definitions, access and casting.
#include <catch2/catch_test_macros.hpp>

#include <retroforge/core/asset_registry.hpp>
#include <retroforge/core/item_definition.hpp>
#include <retroforge/engine/spells.hpp>

using namespace retroforge;
using core::AssetId;
using core::AssetKind;
using core::SpellData;
using core::SpellTarget;

namespace {

AssetId make_id(std::uint8_t n) {
    AssetId id;
    id.bytes[15] = n;
    return id;
}

const AssetId ability = make_id(1);
const AssetId burn = make_id(2);
const AssetId ward = make_id(3);
const AssetId ash = make_id(4);
const AssetId fire = make_id(5);
const AssetId unlock = make_id(6);
const AssetId shield = make_id(7);
const AssetId layout = make_id(8);
const AssetId person = make_id(9);
const AssetId door = make_id(100);
const AssetId scroll = make_id(101);
const AssetId amulet = make_id(102);

core::AssetMetadata metadata(AssetId id, AssetKind kind) {
    core::AssetMetadata data;
    data.id = id;
    data.kind = kind;
    data.display_name = "asset";
    return data;
}

SpellData fire_data() {
    SpellData data;
    data.ability = ability;
    data.target = SpellTarget::character;
    data.range = 50;
    data.cooldown_ms = 1000;
    data.health_cost = 2;
    data.item_costs = {{ash, 2}};
    data.effects = {burn};
    return data;
}

struct Project {
    core::AssetRegistry registry;
    engine::ProgressionStore progression{registry};
    engine::SkillStore skills{registry, progression};
    engine::EffectStore effects{registry};
    engine::SpellStore spells{registry, skills, effects};
    std::unique_ptr<engine::Character> caster;
    std::unique_ptr<engine::Character> foe;

    Project() {
        add<core::AbilityDefinition>(
            ability, AssetKind::ability_definition,
            core::AbilityData{core::AbilityActivation::activated});
        core::EffectData damage;
        damage.actions = {{core::EffectPhase::apply, "health", "", -5}};
        add<core::EffectDefinition>(burn, AssetKind::effect_definition, damage);
        core::EffectData buff;
        buff.timing = core::EffectTiming::timed;
        buff.duration_ms = 1000;
        buff.stacking = core::EffectStacking::reject;
        add<core::EffectDefinition>(ward, AssetKind::effect_definition, buff);
        core::ItemData item;
        item.stack_limit = 10;
        add<core::ItemDefinition>(ash, AssetKind::item_definition, item);

        add<core::SpellDefinition>(fire, AssetKind::spell_definition, fire_data());
        SpellData open;
        open.ability = ability;
        open.target = SpellTarget::object;
        open.interaction = "unlock";
        add<core::SpellDefinition>(unlock, AssetKind::spell_definition, open);
        SpellData guard;
        guard.ability = ability;
        guard.effects = {ward};
        guard.conditions = {"calm"};
        add<core::SpellDefinition>(shield, AssetKind::spell_definition, guard);

        add<core::EquipmentLayout>(layout, AssetKind::equipment_layout,
                                   core::EquipmentLayoutData{{"hand"}, {"weapon"}});
        auto info = metadata(person, AssetKind::character_definition);
        info.dependencies = {{layout, "layout"}};
        REQUIRE(registry.register_asset(std::make_shared<core::CharacterDefinition>(
            info, core::CharacterData{{{"strength", 5}}, 20,
                                      core::movement_capability::walk, {"talk"},
                                      "follower", 4, 50})));
        caster = create();
        foe = create();
        engine::set_health_effect_handler(effects, [this](const AssetId& id) {
            if (id == caster->instance_id()) return caster.get();
            return id == foe->instance_id() ? foe.get() : nullptr;
        });
        REQUIRE(caster->inventory().add(ash, 5));
    }

    template <typename Definition, typename Data>
    void add(AssetId id, AssetKind kind, const Data& data) {
        REQUIRE(registry.register_asset(
            std::make_shared<Definition>(metadata(id, kind), data)));
    }
    std::unique_ptr<engine::Character> create() {
        auto made = engine::Character::create(registry, person);
        REQUIRE(made);
        return std::move(made.value());
    }
    engine::SpellRequest attack(std::uint32_t distance = 10) const {
        return {fire, foe->instance_id(), distance};
    }
    void learn() { REQUIRE(skills.grant_ability(caster->instance_id(), ability)); }
    std::uint64_t ashes() const { return caster->inventory().count(ash); }
};

std::string code(const core::Result<engine::SpellResult>& result) {
    return result ? "" : result.error().code;
}

} // namespace

TEST_CASE("A spell attack pays its costs and cools down", "[spells]") {
    Project p;
    CHECK(code(p.spells.cast(*p.caster, p.attack())) == "spells.access");
    p.learn();
    CHECK(code(p.spells.cast(*p.caster, p.attack(51))) == "spells.range");
    CHECK(code(p.spells.cast(*p.caster, {fire, {}, 0})) == "spells.target");
    CHECK(p.ashes() == 5);
    CHECK(p.caster->health() == 20);

    const auto cast = p.spells.cast(*p.caster, p.attack(50));
    REQUIRE(cast);
    CHECK(cast.value().source.is_null());
    CHECK(p.foe->health() == 15);
    CHECK(p.caster->health() == 18);
    CHECK(p.ashes() == 3);
    CHECK(code(p.spells.cast(*p.caster, p.attack())) == "spells.cooldown");
    p.spells.update(999);
    CHECK(p.spells.cooldown_ms(p.caster->instance_id(), fire) == 1);
    p.spells.update(1);
    REQUIRE(p.spells.cast(*p.caster, p.attack()));
    p.spells.update(1000);
    CHECK(code(p.spells.cast(*p.caster, p.attack())) == "spells.cost"); // One ash.
    CHECK(p.ashes() == 1);
    CHECK(p.foe->health() == 10);

    REQUIRE(p.caster->inventory().add(ash, 1));
    REQUIRE(p.caster->set_health(2));
    CHECK(code(p.spells.cast(*p.caster, p.attack())) == "spells.cost");
    CHECK(p.ashes() == 2);
}

TEST_CASE("Temporary access expires, runs out and is revoked", "[spells]") {
    Project p;
    const auto id = p.caster->instance_id();
    CHECK_FALSE(p.spells.grant_temporary(id, ash, scroll, {}));
    CHECK_FALSE(p.spells.grant_temporary(id, fire, {}, {}));
    REQUIRE(p.spells.grant_temporary(id, fire, amulet, {0, 0}));
    REQUIRE(p.spells.grant_temporary(id, fire, scroll, {5000, 1}));
    CHECK_FALSE(p.spells.has_permanent_access(id, fire));

    const auto first = p.spells.cast(*p.caster, p.attack());
    REQUIRE(first);
    CHECK(first.value().source == scroll); // It expires first.
    CHECK(p.spells.temporary(id, fire, scroll) == nullptr);
    REQUIRE(p.spells.revoke(id, fire, amulet));
    CHECK_FALSE(p.spells.revoke(id, fire, amulet));
    CHECK_FALSE(p.spells.has_access(id, fire));

    REQUIRE(p.spells.grant_temporary(id, fire, scroll, {500, 2}));
    p.spells.update(500);
    CHECK_FALSE(p.spells.has_access(id, fire));

    // Permanent access uses no charges and outlasts temporary access.
    REQUIRE(p.spells.grant_temporary(id, fire, scroll, {500, 1}));
    p.learn();
    p.spells.update(400);
    p.spells.update(100);
    CHECK(p.spells.has_access(id, fire));
    REQUIRE(p.spells.grant_temporary(id, fire, scroll, {0, 1}));
    REQUIRE(p.spells.cast(*p.caster, p.attack()));
    REQUIRE(p.spells.temporary(id, fire, scroll) != nullptr);
    CHECK(p.spells.temporary(id, fire, scroll)->charges == 1);
}

TEST_CASE("Requirements and effect refusals cost nothing", "[spells]") {
    Project p;
    p.learn();
    const engine::SpellRequest request{shield, {}, 0};
    CHECK(code(p.spells.cast(*p.caster, request)) == "spells.requirement");
    p.spells.set_condition_handler(
        [](const AssetId&, const std::string& name) { return name == "calm"; });
    REQUIRE(p.spells.cast(*p.caster, request));
    CHECK(code(p.spells.cast(*p.caster, request)) == "effects.active");
    p.caster->set_available(false);
    CHECK(code(p.spells.cast(*p.caster, request)) == "spells.caster");
}

TEST_CASE("A spell works on a world object", "[spells]") {
    Project p;
    p.learn();
    const engine::SpellRequest request{unlock, door, 0};
    CHECK(code(p.spells.cast(*p.caster, request)) == "spells.handler");
    bool locked = false;
    int opened = 0;
    p.spells.set_object_handlers(
        [&](const engine::SpellResult& use, const std::string& name) {
            if (locked || use.target != door || name != "unlock") {
                return core::Result<void>::failure(
                    {core::ErrorCategory::invalid_argument, "door.refused", "No."});
            }
            return core::Result<void>::success();
        },
        [&](const engine::SpellResult& use, const std::string&) {
            ++opened;
            // Casting again from a handler is refused.
            CHECK(code(p.spells.cast(*p.caster, {unlock, use.target, 0})) == "spells.busy");
            return core::Result<void>::success();
        });
    REQUIRE(p.spells.cast(*p.caster, request));
    locked = true;
    CHECK(code(p.spells.cast(*p.caster, request)) == "door.refused");
    CHECK(opened == 1);
}

TEST_CASE("Spell access and cooldowns survive saving", "[spells]") {
    Project p;
    const auto id = p.caster->instance_id();
    REQUIRE(p.spells.grant_temporary(id, fire, scroll, {5000, 3}));
    REQUIRE(p.spells.cast(*p.caster, p.attack()));
    p.spells.update(400);
    const auto saved = p.spells.serialize();
    REQUIRE(saved);

    engine::SpellStore restored(p.registry, p.skills, p.effects);
    REQUIRE(restored.load(saved.value()));
    CHECK(restored.cooldown_ms(id, fire) == 600);
    REQUIRE(restored.temporary(id, fire, scroll) != nullptr);
    CHECK(restored.temporary(id, fire, scroll)->remaining_ms == 4600);
    CHECK(restored.temporary(id, fire, scroll)->charges == 2);
    CHECK(restored.serialize().value() == saved.value());
    CHECK_FALSE(restored.load("{}"));
    CHECK_FALSE(restored.load("not json"));
    CHECK(restored.cooldown_ms(id, fire) == 600); // Unchanged by failures.
}

TEST_CASE("Spell definitions are validated and round trip", "[spells]") {
    Project p;
    const core::JsonSpellDefinitionCodec codec;
    const core::SpellDefinition spell(metadata(fire, AssetKind::spell_definition), fire_data());
    const auto text = codec.serialize(spell);
    REQUIRE(text);
    const auto loaded = codec.deserialize(text.value());
    REQUIRE(loaded);
    CHECK(dynamic_cast<const core::SpellDefinition&>(*loaded.value()).data() == fire_data());
    CHECK_FALSE(codec.deserialize("{}"));

    const auto invalid = [](auto change) {
        auto data = fire_data();
        change(data);
        return !core::SpellDefinition(metadata(fire, AssetKind::spell_definition), data)
                    .validate();
    };
    CHECK(invalid([](SpellData& d) { d.ability = {}; }));
    CHECK(invalid([](SpellData& d) { d.effects.clear(); }));
    CHECK(invalid([](SpellData& d) { d.effects = {burn, burn}; }));
    CHECK(invalid([](SpellData& d) { d.item_costs = {{ash, 0}}; }));
    CHECK(invalid([](SpellData& d) { d.target = SpellTarget::self; })); // Has range.
    CHECK(invalid([](SpellData& d) { d.target = SpellTarget::object; }));
    CHECK(invalid([](SpellData& d) { d.interaction = "unlock"; }));

    CHECK(core::check_spell_references(fire_data(), p.registry));
    auto broken = fire_data();
    broken.effects = {ash};
    CHECK_FALSE(core::check_spell_references(broken, p.registry));
    broken = fire_data();
    broken.item_costs = {{burn, 1}};
    CHECK_FALSE(core::check_spell_references(broken, p.registry));
    broken = fire_data();
    broken.ability = burn;
    CHECK_FALSE(core::check_spell_references(broken, p.registry));
    CHECK(core::SpellReferenceValidator{}.validate(p.registry).messages().empty());
}
