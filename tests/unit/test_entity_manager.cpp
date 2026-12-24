#include <retroforge/engine/entity_manager.hpp>

#include <catch2/catch_test_macros.hpp>

#include <stdexcept>
#include <vector>

using retroforge::core::EntityId;
using retroforge::engine::EntityManager;
using retroforge::engine::EntityMetadata;
using Ids = std::vector<EntityId>;

namespace {

Ids visited(EntityManager& manager) {
    Ids result;
    REQUIRE(manager.update([&](EntityId id) { result.push_back(id); }));
    return result;
}

} // namespace

TEST_CASE("Entities are created, looked up and edited", "[entity]") {
    EntityManager manager;
    const auto id = manager.create({"chest", std::nullopt});
    REQUIRE(id);
    REQUIRE(manager.find(id) != nullptr);
    CHECK(manager.find(id)->metadata.name == "chest");
    CHECK(manager.find(id)->active);
    CHECK(manager.size() == 1);

    REQUIRE(manager.set_metadata(id, {"door", std::nullopt}));
    CHECK(manager.find(id)->metadata.name == "door");
    CHECK(manager.find(EntityId{}) == nullptr);
}

TEST_CASE("Removed entity IDs are stale and never reused", "[entity]") {
    EntityManager manager;
    const auto first = manager.create();
    REQUIRE(manager.destroy(first));
    const auto second = manager.create();

    CHECK(second > first);
    CHECK(manager.find(first) == nullptr);
    CHECK(manager.size() == 1);
    CHECK(manager.destroy(first).error().code == "entity.not_found");
    CHECK(manager.set_active(first, false).error().code == "entity.not_found");
    CHECK(manager.set_metadata(first, {}).error().code == "entity.not_found");
}

TEST_CASE("Entities update in creation order and skip inactive ones", "[entity]") {
    EntityManager manager;
    const auto a = manager.create();
    const auto b = manager.create({}, false);
    const auto c = manager.create();

    CHECK(manager.ids() == Ids{a, b, c});
    CHECK(visited(manager) == Ids{a, c});
    REQUIRE(manager.set_active(b, true));
    CHECK(visited(manager) == Ids{a, b, c});
}

TEST_CASE("Destruction during an update is deferred", "[entity]") {
    EntityManager manager;
    const auto a = manager.create({"a", std::nullopt});
    const auto b = manager.create();
    const auto c = manager.create();
    Ids seen;

    REQUIRE(manager.update([&](EntityId id) {
        seen.push_back(id);
        if (id != a) return;
        const auto* self = manager.find(a);
        REQUIRE(manager.destroy(a));
        REQUIRE(manager.destroy(a));
        REQUIRE(manager.destroy(b));
        CHECK(self->metadata.name == "a");
        CHECK(self->destroy_requested);
        CHECK(manager.size() == 3);
    }));

    CHECK(seen == Ids{a, c});
    CHECK(manager.ids() == Ids{c});
}

TEST_CASE("Entities created during an update wait for the next one", "[entity]") {
    EntityManager manager;
    const auto a = manager.create();
    EntityId spawned;
    EntityId short_lived;
    Ids seen;

    REQUIRE(manager.update([&](EntityId id) {
        seen.push_back(id);
        spawned = manager.create();
        short_lived = manager.create();
        CHECK(manager.find(spawned) != nullptr);
        REQUIRE(manager.destroy(short_lived));
    }));

    CHECK(seen == Ids{a});
    CHECK(visited(manager) == Ids{a, spawned});
    CHECK(manager.find(short_lived) == nullptr);
}

TEST_CASE("Activation changes apply within the current update", "[entity]") {
    EntityManager manager;
    const auto a = manager.create();
    const auto b = manager.create();
    const auto c = manager.create({}, false);
    Ids seen;

    REQUIRE(manager.update([&](EntityId id) {
        seen.push_back(id);
        if (id == a) {
            REQUIRE(manager.set_active(b, false));
            REQUIRE(manager.set_active(c, true));
        }
    }));

    CHECK(seen == Ids{a, c});
}

TEST_CASE("Destroy handler runs once per entity and may cascade", "[entity]") {
    EntityManager manager;
    const auto owner = manager.create();
    const auto owned = manager.create();
    Ids removed;
    manager.set_destroy_handler([&](EntityId id) {
        removed.push_back(id);
        CHECK(manager.find(id) != nullptr);
        CHECK(manager.update([](EntityId) {}).error().code == "entity.reentrant_update");
        if (id == owner) {
            REQUIRE(manager.destroy(owned));
            REQUIRE(manager.destroy(owner));
        }
    });

    REQUIRE(manager.destroy(owner));

    CHECK(removed == Ids{owner, owned});
    CHECK(manager.size() == 0);
}

TEST_CASE("Invalid updates fail and a throwing visitor is recoverable", "[entity]") {
    EntityManager manager;
    const auto a = manager.create();
    const auto b = manager.create();

    CHECK(manager.update({}).error().code == "entity.missing_visitor");
    REQUIRE(manager.update([&](EntityId) {
        CHECK(manager.update([](EntityId) {}).error().code == "entity.reentrant_update");
    }));

    CHECK_THROWS_AS(manager.update([&](EntityId) {
        REQUIRE(manager.destroy(a));
        throw std::runtime_error("visitor failed");
    }), std::runtime_error);
    CHECK(visited(manager) == Ids{b});
    CHECK(manager.find(a) == nullptr);
}
