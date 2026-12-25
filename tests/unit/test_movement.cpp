#include <retroforge/engine/frame_clock.hpp>
#include <retroforge/engine/movement.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>
#include <string>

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

namespace {

namespace capability = retroforge::engine::movement_capability;
constexpr auto all_capabilities = capability::walk | capability::run | capability::jump |
                                  capability::swim | capability::climb;

// A mover with every capability and mode configured.
EntityId athlete(World& world, float x, float y, Vec2f direction = {1, 0}) {
    const auto id = world.mover(x, y, direction);
    auto& movement = world.of(id);
    movement.capabilities = all_capabilities;
    movement.run_speed = 120;
    movement.swim_speed = 30;
    movement.climb_speed = 15;
    movement.air_speed = 45;
    movement.jump_speed = 120;
    movement.gravity = 240;
    movement.jump_duration = tick * 30;
    return id;
}

EntityId area(World& world, MovementMode mode, float x, float y, Vec2f size) {
    const auto id = world.box(x, y, size, false);
    MovementAreaComponent component;
    component.mode = mode;
    REQUIRE(world.components.attach(id, component));
    return id;
}

struct SideWorld : World {
    MovementSystem side{entities, components, collisions, MovementPerspective::side_view};
    // Floor surface at y = 100, so a resting athlete is at y = 90.
    SideWorld() { (void)box(-500, 100, {1000, 10}); }
    void play(int ticks) {
        for (int i = 0; i < ticks; ++i) side.step(tick);
    }
};

std::string code(const retroforge::core::Result<void>& result) {
    return result ? std::string{} : result.error().code;
}

} // namespace

TEST_CASE("Walking and running use their own speeds", "[movement][mode]") {
    World world;
    const auto id = athlete(world, 0, 0);
    world.run(60);
    CHECK(world.at(id).x == Approx(60).margin(0.01));
    REQUIRE(world.movement.request_mode(id, MovementMode::running));
    world.run(60);
    CHECK(world.at(id).x == Approx(180).margin(0.01));
    REQUIRE(world.movement.request_mode(id, MovementMode::walking));
    CHECK(world.of(id).mode == MovementMode::walking);
}

TEST_CASE("Modes require capabilities and lose them cleanly", "[movement][mode]") {
    World world;
    const auto id = athlete(world, 0, 0);
    world.of(id).capabilities = capability::walk;
    for (const auto mode : {MovementMode::running, MovementMode::jumping, MovementMode::swimming,
                            MovementMode::climbing}) {
        CHECK(code(world.movement.request_mode(id, mode)) == "movement.capability_missing");
    }
    CHECK(world.of(id).mode == MovementMode::walking);
    world.of(id).capabilities = all_capabilities;
    REQUIRE(world.movement.request_mode(id, MovementMode::running));
    world.of(id).capabilities = capability::walk;
    world.run(1);
    CHECK(world.of(id).mode == MovementMode::walking);
    CHECK(code(world.movement.request_mode(world.box(0, 50), MovementMode::walking)) ==
          "movement.not_found");
}

TEST_CASE("A top-down jump is timed and falling holds the mover", "[movement][mode]") {
    World world;
    const auto id = athlete(world, 0, 0);
    REQUIRE(world.movement.request_mode(id, MovementMode::jumping));
    CHECK(code(world.movement.request_mode(id, MovementMode::walking)) ==
          "movement.invalid_transition");
    world.run(29);
    CHECK(world.of(id).mode == MovementMode::jumping);
    world.run(1);
    CHECK(world.of(id).mode == MovementMode::walking);
    CHECK(world.at(id).x == Approx(22.5).margin(0.01));
    CHECK(world.at(id).y == 0.0F);

    REQUIRE(world.movement.request_mode(id, MovementMode::falling));
    CHECK(code(world.movement.request_mode(id, MovementMode::jumping)) ==
          "movement.invalid_transition");
    const auto before = world.at(id);
    world.run(10);
    CHECK(world.at(id) == before);
    REQUIRE(world.movement.request_mode(id, MovementMode::walking));

    world.of(id).jump_duration = {};
    CHECK(code(world.movement.request_mode(id, MovementMode::jumping)) ==
          "movement.jump_unconfigured");
}

TEST_CASE("A side-view jump rises, falls and lands", "[movement][mode]") {
    SideWorld world;
    const auto id = athlete(world, 0, 90, {0, -1});
    world.play(5);
    CHECK(world.of(id).mode == MovementMode::walking);
    CHECK(world.at(id) == Vec2f{0, 90}); // Up and down do not steer on foot.
    REQUIRE(world.side.request_mode(id, MovementMode::jumping));
    world.play(15);
    CHECK(world.of(id).mode == MovementMode::jumping);
    CHECK(world.at(id).y < 90);
    CHECK(code(world.side.request_mode(id, MovementMode::walking)) ==
          "movement.invalid_transition");
    world.play(20);
    CHECK(world.of(id).mode == MovementMode::falling);
    CHECK(code(world.side.request_mode(id, MovementMode::walking)) == "movement.not_grounded");
    world.play(60);
    CHECK(world.of(id).mode == MovementMode::walking);
    CHECK(world.at(id).y == Approx(90));
}

TEST_CASE("A side-view mover falls off ledges and from ceilings", "[movement][mode]") {
    SideWorld world;
    const auto faller = athlete(world, 0, 0, {0, 0});
    world.of(faller).max_fall_speed = 60;
    world.play(30);
    CHECK(world.of(faller).mode == MovementMode::falling);
    CHECK(world.of(faller).velocity.y == 60.0F);
    CHECK(code(world.side.request_mode(faller, MovementMode::jumping)) ==
          "movement.invalid_transition");
    world.play(120);
    CHECK(world.of(faller).mode == MovementMode::walking);

    const auto jumper = athlete(world, 100, 90, {0, 0});
    (void)world.box(100, 70); // Ceiling.
    REQUIRE(world.side.request_mode(jumper, MovementMode::jumping));
    world.play(8);
    CHECK(world.of(jumper).mode == MovementMode::falling);
    CHECK(world.at(jumper).y >= 80);
}

TEST_CASE("Swimming needs water and ends outside it", "[movement][mode]") {
    World world;
    const auto id = athlete(world, 0, 0);
    CHECK(code(world.movement.request_mode(id, MovementMode::swimming)) == "movement.no_area");
    (void)area(world, MovementMode::swimming, -5, -5, {30, 20});
    CHECK(code(world.movement.request_mode(id, MovementMode::climbing)) == "movement.no_area");
    REQUIRE(world.movement.request_mode(id, MovementMode::swimming));
    world.run(30);
    CHECK(world.at(id).x == Approx(15).margin(0.01));
    CHECK(world.of(id).mode == MovementMode::swimming);
    world.run(60);
    CHECK(world.of(id).mode == MovementMode::walking);
}

TEST_CASE("Climbing ignores gravity until the ladder ends", "[movement][mode]") {
    SideWorld world;
    const auto id = athlete(world, 0, 90, {0, -1});
    (void)area(world, MovementMode::climbing, 0, 70, {10, 30});
    REQUIRE(world.side.request_mode(id, MovementMode::climbing));
    world.play(60);
    CHECK(world.of(id).mode == MovementMode::climbing);
    CHECK(world.at(id).y == Approx(75).margin(0.01));
    world.play(120);
    CHECK(world.at(id).y > 55); // Left the top, then fell.
    CHECK(world.of(id).mode != MovementMode::climbing);
}

TEST_CASE("Effects slow, restrict, combine and expire", "[movement][mode]") {
    World world;
    const auto first = athlete(world, 0, 0);
    const auto second = athlete(world, 0, 100);
    const MovementEffect mud{"mud", 0.5F};
    const MovementEffect boots{"boots", 3.0F};
    REQUIRE(world.movement.apply_effect(first, mud));
    REQUIRE(world.movement.apply_effect(first, boots));
    REQUIRE(world.movement.apply_effect(second, boots));
    REQUIRE(world.movement.apply_effect(second, mud));
    REQUIRE(world.movement.apply_effect(second, mud)); // Replaces, not stacks.
    world.run(60);
    CHECK(world.at(first).x == Approx(90).margin(0.01));
    CHECK(world.at(first).x == world.at(second).x);

    REQUIRE(world.movement.remove_effect(first, "boots"));
    REQUIRE(world.movement.remove_effect(first, "mud"));
    REQUIRE(world.movement.apply_effect(
        first, {"stun", 1.0F, capability::walk | capability::jump, tick * 30}));
    CHECK(code(world.movement.request_mode(first, MovementMode::jumping)) ==
          "movement.capability_missing");
    world.run(30);
    CHECK(world.at(first).x == Approx(90).margin(0.01));
    CHECK(world.of(first).effects.empty());
    world.run(60);
    CHECK(world.at(first).x == Approx(150).margin(0.01));

    CHECK(code(world.movement.apply_effect(first, {""})) == "movement.invalid_effect");
    CHECK(code(world.movement.apply_effect(first, {"bad", -1.0F})) == "movement.invalid_effect");
    CHECK(code(world.movement.apply_effect(first, {"bad", 1.0F, 0, 0ns})) ==
          "movement.invalid_effect");
}
