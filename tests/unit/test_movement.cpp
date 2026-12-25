#include <retroforge/engine/frame_clock.hpp>
#include <retroforge/engine/movement.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>

using namespace retroforge::engine;
using retroforge::core::EntityId;
using retroforge::core::Vec2f;
using Catch::Approx;
using namespace std::chrono_literals;

namespace {

constexpr std::chrono::nanoseconds tick{1'000'000'000 / 60};

struct World {
    EntityManager entities;
    ComponentManager components{entities};
    CollisionSystem collisions{entities, components};
    MovementSystem movement{entities, components, collisions};

    World() { REQUIRE(register_built_in_components(components)); }

    EntityId box(float x, float y, Vec2f size = {10, 10}, bool solid = true) {
        const auto id = entities.create();
        TransformComponent transform;
        transform.position = {x, y};
        ColliderComponent collider;
        collider.bounds = {{0, 0}, size};
        collider.solid = solid;
        REQUIRE(components.attach(id, transform));
        REQUIRE(components.attach(id, collider));
        return id;
    }
    EntityId mover(float x, float y, Vec2f direction, float speed = 60) {
        const auto id = box(x, y);
        MovementComponent component;
        component.command = {direction};
        component.speed = speed;
        REQUIRE(components.attach(id, component));
        return id;
    }
    MovementComponent& of(EntityId id) { return *components.find<MovementComponent>(id); }
    Vec2f at(EntityId id) { return components.find<TransformComponent>(id)->position; }
    void run(int ticks) {
        for (int i = 0; i < ticks; ++i) movement.step(tick);
    }
};

struct Half final : MovementModifier {
    void modify(EntityId, const MovementComponent&, MovementParameters& p) const override {
        p.speed *= 0.5F;
    }
};

} // namespace

TEST_CASE("Movement follows speed and normalizes diagonals", "[movement]") {
    World world;
    const auto straight = world.mover(0, 0, {5, 0});
    const auto diagonal = world.mover(0, 100, {1, 1});
    world.run(60);
    CHECK(world.at(straight).x == Approx(60).margin(0.01));
    CHECK(world.at(straight).y == 0.0F);
    const auto moved = world.at(diagonal) - Vec2f{0, 100};
    CHECK(std::hypot(moved.x, moved.y) == Approx(60).margin(0.01));
    CHECK(moved.x == Approx(moved.y));
    CHECK(world.of(straight).state == MovementState::moving);
}

TEST_CASE("Commands snap to four or eight directions", "[movement]") {
    World world;
    const auto four = world.mover(0, 0, {1, -2});
    world.of(four).directions = MovementDirections::four;
    const auto tie = world.mover(0, 100, {-1, 1});
    world.of(tie).directions = MovementDirections::four;
    const auto eight = world.mover(0, 200, {1, 0.1F});
    world.run(1);
    CHECK(world.of(four).velocity == Vec2f{0, -60});
    CHECK(world.of(tie).velocity == Vec2f{-60, 0});
    CHECK(world.of(eight).velocity == Vec2f{60, 0});
}

TEST_CASE("Acceleration and deceleration change velocity gradually", "[movement]") {
    World world;
    const auto id = world.mover(0, 0, {1, 0});
    world.of(id).acceleration = 120;
    world.of(id).deceleration = 240;
    world.run(30);
    CHECK(world.of(id).velocity.x == Approx(60).margin(0.01));
    world.of(id).command = {};
    world.run(6);
    CHECK(world.of(id).velocity.x == Approx(36).margin(0.01));
    world.run(12);
    CHECK(world.of(id).velocity == Vec2f{});
    CHECK(world.of(id).state == MovementState::idle);
}

TEST_CASE("Solids stop a mover exactly in contact, without tunnelling", "[movement]") {
    World world;
    const auto right = world.mover(0.3F, 0, {1, 0}, 100'000);
    (void)world.box(50.7F, 0, {1, 10});
    const auto left = world.mover(100, 100, {-1, 0}, 37);
    (void)world.box(60.1F, 100);
    world.run(120);
    CHECK(world.at(right).x + 10 <= 50.7F);
    CHECK(world.at(right).x == Approx(40.7F));
    CHECK(world.at(left).x >= 60.1F + 10);
    CHECK(world.at(left).x == Approx(70.1F));
    CHECK(world.of(right).state == MovementState::blocked);
    CHECK(world.of(left).velocity == Vec2f{});
    (void)world.collisions.update();
    for (const auto& event : world.collisions.update()) FAIL("overlap " << event.first.value);
}

TEST_CASE("A blocked diagonal mover slides along the wall", "[movement]") {
    World world;
    const auto id = world.mover(0, 0, {1, 1});
    (void)world.box(20, -100, {10, 300});
    world.run(60);
    CHECK(world.at(id).x == Approx(10));
    CHECK(world.at(id).y == Approx(60 * 0.70710678).margin(0.01));
    CHECK(world.of(id).state == MovementState::moving);
}

TEST_CASE("Triggers, filtered layers and existing overlaps do not block", "[movement]") {
    World world;
    const auto id = world.mover(0, 0, {1, 0});
    (void)world.box(5, 0);                   // Already overlapping.
    (void)world.box(20, 0, {10, 10}, false); // Trigger.
    const auto other = world.box(35, 0);
    world.components.find<ColliderComponent>(other)->layer = 2;
    world.components.find<ColliderComponent>(id)->mask = 1;
    world.run(60);
    CHECK(world.at(id).x == Approx(60).margin(0.01));
}

TEST_CASE("Movers resolve in creation order", "[movement]") {
    World world;
    const auto first = world.mover(0, 0, {1, 0}, 600);
    const auto second = world.mover(30, 0, {-1, 0}, 600);
    world.run(10);
    CHECK(world.at(first).x == Approx(10));
    CHECK(world.at(second).x == Approx(20));
}

TEST_CASE("Capabilities and modifiers change movement", "[movement]") {
    World world;
    const auto slowed = world.mover(0, 0, {1, 0});
    const auto held = world.mover(0, 100, {1, 0});
    world.of(held).capabilities = movement_capability::swim;
    world.movement.add_modifier(std::make_shared<Half>());
    world.movement.add_modifier(nullptr);
    world.run(60);
    CHECK(world.at(slowed).x == Approx(30).margin(0.01));
    CHECK(world.at(held).x == 0.0F);
}

TEST_CASE("Inactive movers and invalid values stay put", "[movement]") {
    World world;
    const auto inactive = world.mover(0, 0, {1, 0});
    REQUIRE(world.entities.set_active(inactive, false));
    const auto nan = world.mover(0, 100, {std::numeric_limits<float>::quiet_NaN(), 0});
    const auto negative = world.mover(0, 200, {1, 0}, -5);
    world.run(10);
    world.movement.step(-1s);
    CHECK(world.at(inactive) == Vec2f{0, 0});
    CHECK(world.at(nan) == Vec2f{0, 100});
    CHECK(world.at(negative) == Vec2f{0, 200});
}

TEST_CASE("Fixed ticks give identical results", "[movement]") {
    const auto play = [] {
        World world;
        const auto id = world.mover(0.1F, 0.2F, {1, 1}, 97);
        world.of(id).acceleration = 333;
        (void)world.box(40.3F, -50, {5, 200});
        FixedStepClock clock;
        for (int frame = 0; frame < 100; ++frame) {
            for (int step = clock.advance(7ms + frame % 5 * 3ms); step > 0; --step) {
                world.movement.step(clock.step());
            }
        }
        return world.at(id);
    };
    CHECK(play() == play());
}
