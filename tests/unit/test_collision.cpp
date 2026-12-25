#include <retroforge/engine/collision.hpp>

#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <vector>

using namespace retroforge::engine;
using retroforge::core::BoundingBox;
using retroforge::core::EntityId;
using retroforge::core::Vec2f;
using Events = std::vector<CollisionEvent>;
using Ids = std::vector<EntityId>;
using enum CollisionPhase;
using enum CollisionKind;

namespace {

struct World {
    EntityManager entities;
    ComponentManager components{entities};
    CollisionSystem collisions{entities, components};

    World() { REQUIRE(register_built_in_components(components)); }

    // A 10 by 10 box with its top left corner at (x, y).
    EntityId add(float x, float y, bool solid = true, Vec2f size = {10, 10}) {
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
    ColliderComponent& collider(EntityId id) { return *components.find<ColliderComponent>(id); }
    void move(EntityId id, float x, float y) {
        components.find<TransformComponent>(id)->position = {x, y};
    }
};

} // namespace

TEST_CASE("Overlapping, touching and separated pairs", "[collision]") {
    World world;
    const auto a = world.add(0, 0);
    const auto b = world.add(9, 9);
    CHECK(world.collisions.update() == Events{{began, solid, a, b}});
    for (const Vec2f apart : {Vec2f{10, 0}, Vec2f{0, 10}, Vec2f{10, 10}, Vec2f{30, 0}}) {
        world.move(b, apart.x, apart.y);
        (void)world.collisions.update();
        CHECK(world.collisions.update().empty());
    }
}

TEST_CASE("Events report begin, stay, end and kind changes", "[collision]") {
    World world;
    const auto a = world.add(0, 0);
    const auto b = world.add(5, 0);
    const auto zone = world.add(2, 0, false);
    CHECK(world.collisions.update() ==
          Events{{began, solid, a, b}, {began, trigger, a, zone}, {began, trigger, b, zone}});
    world.move(zone, 50, 0);
    CHECK(world.collisions.update() ==
          Events{{stayed, solid, a, b}, {ended, trigger, a, zone}, {ended, trigger, b, zone}});
    world.collider(b).solid = false;
    CHECK(world.collisions.update() == Events{{ended, solid, a, b}, {began, trigger, a, b}});
}

TEST_CASE("Destroyed and inactive entities end their pairs", "[collision]") {
    World world;
    const auto a = world.add(0, 0);
    const auto b = world.add(5, 0);
    (void)world.collisions.update();
    REQUIRE(world.entities.set_active(b, false));
    CHECK(world.collisions.update() == Events{{ended, solid, a, b}});
    REQUIRE(world.entities.set_active(b, true));
    CHECK(world.collisions.update() == Events{{began, solid, a, b}});
    REQUIRE(world.entities.destroy(b));
    CHECK(world.collisions.update() == Events{{ended, solid, a, b}});
}

TEST_CASE("Layers and masks filter pairs", "[collision]") {
    World world;
    const auto a = world.add(0, 0);
    const auto b = world.add(5, 0);
    world.collider(a).layer = 2;
    world.collider(b).mask = 1; // b rejects a, although a accepts b.
    CHECK(world.collisions.update().empty());
    CHECK(world.collisions.sweep(a, {1, 0}).empty());
    CHECK(world.collisions.sweep(b, {1, 0}).empty());
    world.collider(b).mask = 2;
    CHECK(world.collisions.update() == Events{{began, solid, a, b}});
}

TEST_CASE("Unusable colliders never collide", "[collision]") {
    World world;
    (void)world.add(0, 0);
    (void)world.add(5, 5, true, {0, 0});
    (void)world.add(5, 5, true, {-1, 4});
    (void)world.add(std::numeric_limits<float>::quiet_NaN(), 0);
    (void)world.add(0, 0, true, {std::numeric_limits<float>::infinity(), 10});
    const auto bare = world.entities.create();
    REQUIRE(world.components.attach<ColliderComponent>(bare));
    CHECK(world.collisions.update().empty());
}

TEST_CASE("Box and point queries filter by layer", "[collision]") {
    World world;
    const auto a = world.add(0, 0);
    const auto b = world.add(5, 0, false);
    world.collider(b).layer = 4;
    CHECK(world.collisions.query_box({{0, 0}, {20, 20}}) == Ids{a, b});
    CHECK(world.collisions.query_box({{0, 0}, {20, 20}}, 4) == Ids{b});
    CHECK(world.collisions.query_box({{15, 0}, {20, 10}}).empty());
    CHECK(world.collisions.query_point({7, 5}) == Ids{a, b});
    CHECK(world.collisions.query_point({10, 5}) == Ids{b});
}

TEST_CASE("Sweep finds a thin wall that fast movement would tunnel through", "[collision]") {
    World world;
    const auto mover = world.add(0, 0);
    const auto wall = world.add(50, -10, true, {1, 30});
    const auto zone = world.add(20, 0, false);

    const auto hits = world.collisions.sweep(mover, {100, 0});
    REQUIRE(hits.size() == 2);
    CHECK(hits[0].entity == zone);
    CHECK(hits[0].kind == trigger);
    CHECK(hits[1].entity == wall);
    CHECK(hits[1].kind == solid);
    CHECK(hits[1].time == 0.4F);

    // The end position alone misses both.
    world.move(mover, 100, 0);
    CHECK(world.collisions.update().empty());

    const auto back = world.collisions.sweep(mover, {-100, 0});
    REQUIRE(back.size() == 2);
    CHECK(back[0].entity == wall);
}

TEST_CASE("Sweep treats touching like overlap detection", "[collision]") {
    World world;
    const auto mover = world.add(0, 0);
    (void)world.add(10, 0);
    CHECK(world.collisions.sweep(mover, {0, 0}).empty());
    CHECK(world.collisions.sweep(mover, {0, 50}).empty()); // Slides along the edge.
    CHECK(world.collisions.sweep(mover, {-5, 0}).empty());
    const auto into = world.collisions.sweep(mover, {5, 0});
    REQUIRE(into.size() == 1);
    CHECK(into[0].time == 0.0F);
    world.move(mover, -5, 0);
    CHECK(world.collisions.sweep(mover, {5, 0}).empty()); // Ends touching.
}

TEST_CASE("Sweep handles diagonal movement", "[collision]") {
    World world;
    const auto mover = world.add(0, 0);
    const auto ahead = world.add(30, 30);
    (void)world.add(30, 0);
    const auto hits = world.collisions.sweep(mover, {40, 40});
    REQUIRE(hits.size() == 1);
    CHECK(hits[0].entity == ahead);
    CHECK(hits[0].time == 0.5F);
}

TEST_CASE("Sweep times stay below one after rounding", "[collision]") {
    World world;
    const auto mover = world.add(0, 0, true, {1, 1});
    const auto wall = world.add(100000000.0F, 0, true, {16, 1});
    // The exact time, 0.99999999, rounds to 1 as a float.
    const auto hits = world.collisions.sweep(mover, {100000000.0F, 0});
    REQUIRE(hits.size() == 1);
    CHECK(hits[0].entity == wall);
    CHECK(hits[0].time < 1.0F);
}
