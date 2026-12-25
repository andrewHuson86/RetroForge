#include <retroforge/engine/components.hpp>

#include <catch2/catch_test_macros.hpp>

#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using namespace retroforge::engine;
using retroforge::core::EntityId;
using namespace std::chrono_literals;
using Log = std::vector<std::string>;

namespace {

using Action = std::function<void(const ComponentContext&)>;

template <int Tag>
struct Probe final : Component {
    Log* log{};
    Action attached;
    Action detached;
    Action updated;

    void note(const char* what) {
        if (log) log->push_back(what + std::to_string(Tag));
    }
    void on_attach(const ComponentContext& context) noexcept override {
        note("+");
        if (attached) attached(context);
    }
    void on_detach(const ComponentContext& context) noexcept override {
        note("-");
        if (detached) detached(context);
    }
    void update(const ComponentContext& context, std::chrono::nanoseconds) override {
        note("u");
        if (updated) updated(context);
    }
};

template <int Tag>
Probe<Tag> probe(Log& log) {
    Probe<Tag> result;
    result.log = &log;
    return result;
}

struct World {
    Log log;
    EntityManager entities;
    ComponentManager components{entities};
    EntityId id = entities.create();

    World() {
        REQUIRE(components.register_type<Probe<1>>("one"));
        REQUIRE(components.register_type<Probe<2>>("two"));
    }
    Log take() { return std::exchange(log, {}); }
};

} // namespace

TEST_CASE("Components are attached, found and removed", "[component]") {
    World world;
    auto& components = world.components;
    REQUIRE(register_built_in_components(components));

    HealthComponent health;
    health.current = 7;
    const auto added = components.attach(world.id, health);
    REQUIRE(added);
    CHECK(components.find<HealthComponent>(world.id) == added.value());
    CHECK(added.value()->current == 7);
    REQUIRE(components.attach<TransformComponent>(world.id));
    CHECK(components.count(world.id) == 2);
    CHECK(components.find<ColliderComponent>(world.id) == nullptr);

    REQUIRE(components.remove<HealthComponent>(world.id));
    CHECK(components.find<HealthComponent>(world.id) == nullptr);
    CHECK(components.remove<HealthComponent>(world.id).error().code == "component.not_found");
    CHECK(components.count(world.id) == 1);
}

TEST_CASE("Invalid registrations and attachments are rejected", "[component]") {
    World world;
    auto& components = world.components;

    CHECK(components.register_type<Probe<1>>("other").error().code ==
          "component.type_registered");
    CHECK(components.register_type<Probe<3>>("one").error().code ==
          "component.type_registered");
    CHECK(components.register_type<Probe<3>>("").error().code == "component.invalid_name");
    CHECK(components.attach<Probe<3>>(world.id).error().code ==
          "component.unregistered_type");
    CHECK(components.attach<Probe<1>>(EntityId{99}).error().code == "entity.not_found");

    const auto first = components.attach<Probe<1>>(world.id);
    REQUIRE(first);
    CHECK(components.attach<Probe<1>>(world.id).error().code == "component.duplicate");
    CHECK(components.find<Probe<1>>(world.id) == first.value());
}

TEST_CASE("Destroying an entity releases its components", "[component]") {
    World world;
    auto token = std::make_shared<int>(0);
    const std::weak_ptr<int> held = token;
    auto first = probe<1>(world.log);
    first.detached = [&, token](const ComponentContext& context) {
        CHECK(context.components.attach<Probe<1>>(context.entity).error().code ==
              "component.entity_destroyed");
    };
    token.reset();
    auto second = probe<2>(world.log);
    second.detached = [](const ComponentContext& context) {
        CHECK(context.components.remove<Probe<2>>(context.entity));
        CHECK(context.components.attach<Probe<2>>(context.entity).error().code ==
              "component.entity_destroyed");
    };
    REQUIRE(world.components.attach(world.id, std::move(first)));
    REQUIRE(world.components.attach(world.id, std::move(second)));
    world.take();

    REQUIRE(world.entities.destroy(world.id));
    CHECK(world.take() == Log{"-2", "-1"});
    CHECK(world.components.count(world.id) == 0);
    CHECK(held.expired());
}

TEST_CASE("Destroying the component manager detaches everything", "[component]") {
    Log log;
    EntityManager entities;
    const auto id = entities.create();
    {
        ComponentManager components{entities};
        REQUIRE(components.register_type<Probe<1>>("one"));
        REQUIRE(components.attach(id, probe<1>(log)));
    }
    CHECK(log == Log{"+1", "-1"});
    REQUIRE(entities.destroy(id)); // The handler no longer refers to the manager.
}

TEST_CASE("Updates skip inactive entities and late attachments", "[component]") {
    World world;
    auto first = probe<1>(world.log);
    first.updated = [&](const ComponentContext& context) {
        if (!context.components.find<Probe<2>>(context.entity)) {
            REQUIRE(context.components.attach(context.entity, probe<2>(world.log)));
        }
    };
    REQUIRE(world.components.attach(world.id, std::move(first)));
    world.take();

    REQUIRE(world.components.update(1ms));
    CHECK(world.take() == Log{"u1", "+2"});
    REQUIRE(world.components.update(1ms));
    CHECK(world.take() == Log{"u1", "u2"});

    REQUIRE(world.entities.set_active(world.id, false));
    REQUIRE(world.components.update(1ms));
    CHECK(world.take().empty());
}

TEST_CASE("Removal during an update is deferred", "[component]") {
    World world;
    auto first = probe<1>(world.log);
    first.updated = [](const ComponentContext& context) {
        REQUIRE(context.components.remove<Probe<2>>(context.entity));
        REQUIRE(context.components.remove<Probe<2>>(context.entity));
        CHECK(context.components.find<Probe<2>>(context.entity) != nullptr);
        CHECK(context.components.update(1ms).error().code == "component.reentrant_update");
    };
    REQUIRE(world.components.attach(world.id, std::move(first)));
    REQUIRE(world.components.attach(world.id, probe<2>(world.log)));
    world.take();

    REQUIRE(world.components.update(1ms));
    CHECK(world.take() == Log{"u1", "-2"});
    CHECK(world.components.find<Probe<2>>(world.id) == nullptr);
}

TEST_CASE("An entity destroyed by its component stops updating", "[component]") {
    World world;
    auto first = probe<1>(world.log);
    first.updated = [&](const ComponentContext& context) {
        REQUIRE(world.entities.destroy(context.entity));
    };
    REQUIRE(world.components.attach(world.id, std::move(first)));
    REQUIRE(world.components.attach(world.id, probe<2>(world.log)));
    world.take();

    REQUIRE(world.components.update(1ms));
    CHECK(world.take() == Log{"u1", "-2", "-1"});
    CHECK(world.entities.size() == 0);
}

TEST_CASE("Callbacks may remove their own component or entity", "[component]") {
    World world;
    auto removes_itself = probe<1>(world.log);
    removes_itself.attached = [](const ComponentContext& context) {
        REQUIRE(context.components.remove<Probe<1>>(context.entity));
    };
    CHECK(world.components.attach(world.id, std::move(removes_itself)).error().code ==
          "component.removed_during_attach");
    CHECK(world.take() == Log{"+1", "-1"});

    auto destroys_owner = probe<1>(world.log);
    destroys_owner.detached = [&](const ComponentContext& context) {
        REQUIRE(world.entities.destroy(context.entity));
    };
    REQUIRE(world.components.attach(world.id, std::move(destroys_owner)));
    REQUIRE(world.components.attach(world.id, probe<2>(world.log)));
    world.take();
    REQUIRE(world.components.remove<Probe<1>>(world.id));
    CHECK(world.take() == Log{"-1", "-2"});
    CHECK(world.entities.size() == 0);
}

TEST_CASE("Attach fails when on_attach removes it during an update", "[component]") {
    World world;
    const auto other = world.entities.create();
    auto first = probe<1>(world.log);
    first.updated = [&](const ComponentContext&) {
        auto removed = probe<2>(world.log);
        removed.attached = [](const ComponentContext& context) {
            REQUIRE(context.components.remove<Probe<2>>(context.entity));
        };
        CHECK(world.components.attach(world.id, std::move(removed)).error().code ==
              "component.removed_during_attach");

        auto destroys = probe<1>(world.log);
        destroys.attached = [&](const ComponentContext& context) {
            REQUIRE(world.entities.destroy(context.entity));
        };
        CHECK(world.components.attach(other, std::move(destroys)).error().code ==
              "component.removed_during_attach");
    };
    REQUIRE(world.components.attach(world.id, std::move(first)));

    REQUIRE(world.components.update(1ms));
    CHECK(world.components.find<Probe<2>>(world.id) == nullptr);
    CHECK(world.entities.find(other) == nullptr);
    CHECK(world.components.count(other) == 0);
}

TEST_CASE("Every built-in component can be attached and released", "[component]") {
    World world;
    auto& components = world.components;
    const auto id = world.id;
    REQUIRE(register_built_in_components(components));
    REQUIRE(components.attach<TransformComponent>(id));
    REQUIRE(components.attach<SpriteRendererComponent>(id));
    REQUIRE(components.attach<AnimationComponent>(id));
    REQUIRE(components.attach<ColliderComponent>(id));
    REQUIRE(components.attach<MovementComponent>(id));
    REQUIRE(components.attach<HealthComponent>(id));
    REQUIRE(components.attach<StatisticsComponent>(id));
    REQUIRE(components.attach<InventoryReferenceComponent>(id));
    REQUIRE(components.attach<EquipmentReferenceComponent>(id));
    REQUIRE(components.attach<InteractionComponent>(id));
    REQUIRE(components.attach<EventReceiverComponent>(id));
    CHECK(components.count(id) == 11);
    REQUIRE(world.entities.destroy(id));
    CHECK(components.count(id) == 0);
}

TEST_CASE("A failed update leaves removals for the next one", "[component]") {
    World world;
    auto first = probe<1>(world.log);
    first.updated = [](const ComponentContext& context) {
        REQUIRE(context.components.remove<Probe<1>>(context.entity));
        throw std::runtime_error("boom");
    };
    REQUIRE(world.components.attach(world.id, std::move(first)));
    world.take();

    CHECK_THROWS_AS(world.components.update(1ms), std::runtime_error);
    REQUIRE(world.components.update(1ms));
    CHECK(world.take() == Log{"u1", "-1"});
}

TEST_CASE("The animation component advances its controller", "[component]") {
    using namespace retroforge::core;
    AssetMetadata metadata;
    metadata.id = AssetId::generate().value();
    metadata.kind = AssetKind::animation;
    metadata.display_name = "Blink";
    AnimationData data{{}, true, PlaybackDirection::forward,
                       CompletionBehavior::hold_last_frame};
    for (int i = 0; i < 2; ++i) {
        const auto sprite = AssetId::generate().value();
        metadata.dependencies.push_back({sprite, "sprite"});
        data.frames.push_back({sprite, 100, {}});
    }

    World world;
    REQUIRE(register_built_in_components(world.components));
    const auto added = world.components.attach<AnimationComponent>(world.id);
    REQUIRE(added);
    REQUIRE(added.value()->controller.start(
        std::make_shared<AnimationDefinition>(metadata, data)));
    REQUIRE(world.components.update(100ms));
    CHECK(added.value()->controller.frame_index() == 1);
    added.value()->last_update.finished = true;
    added.value()->last_update.events.push_back({1, "step"});

    // A skipped component must not report an earlier update's results again.
    REQUIRE(world.entities.set_active(world.id, false));
    REQUIRE(world.components.update(100ms));
    CHECK(added.value()->last_update.events.empty());
    CHECK_FALSE(added.value()->last_update.finished);
    CHECK(added.value()->controller.frame_index() == 1);
}
