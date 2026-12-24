#pragma once

#include <retroforge/core/identifiers.hpp>
#include <retroforge/core/result.hpp>

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace retroforge::engine {

struct EntityMetadata {
    std::string name; // For people and diagnostics; need not be unique.
    std::optional<core::AssetId> definition_id; // Asset it was created from.

    friend bool operator==(const EntityMetadata&, const EntityMetadata&) = default;
};

struct Entity {
    core::EntityId id;
    EntityMetadata metadata;
    bool active{true};
    bool destroy_requested{};
};

// Owns the runtime entities of one world. IDs start at 1, increase in creation
// order and are never reused, so a stale ID never names another entity. IDs from
// different managers are unrelated. Not thread safe.
class EntityManager {
public:
    using Visitor = std::function<void(core::EntityId)>;

    EntityManager() = default;
    EntityManager(const EntityManager&) = delete;
    EntityManager& operator=(const EntityManager&) = delete;
    // Destroying the manager does not call the destroy handler.
    ~EntityManager() = default;

    // Usable at once. One created during an update is first visited by the next.
    core::EntityId create(EntityMetadata metadata = {}, bool active = true);

    // Outside an update the entity is removed before this returns. During one it
    // is marked, not visited again, and removed when the update ends. Repeating
    // the request before removal succeeds; an unknown or removed ID is not_found.
    [[nodiscard]] core::Result<void> destroy(core::EntityId id);

    // Null for an unknown or removed ID. The pointer is valid until removal.
    [[nodiscard]] const Entity* find(core::EntityId id) const noexcept;

    [[nodiscard]] core::Result<void> set_active(core::EntityId id, bool active);
    [[nodiscard]] core::Result<void> set_metadata(core::EntityId id, EntityMetadata metadata);

    // Visits entities in creation order, skipping those that are inactive or
    // marked for destruction when their turn comes. Fails if called from a
    // visitor or the destroy handler. If the visitor throws, the exception
    // propagates and marked entities are removed by the next update or destroy.
    [[nodiscard]] core::Result<void> update(const Visitor& visitor);

    // Called once per entity just before removal, while find still returns it,
    // so owners of per-entity data can release it. It may create and destroy
    // entities, but must not throw or replace the handler.
    void set_destroy_handler(Visitor handler);

    [[nodiscard]] std::size_t size() const noexcept { return entities_.size(); }
    // All IDs in creation order, including inactive and marked entities.
    [[nodiscard]] std::vector<core::EntityId> ids() const;

private:
    void remove_marked() noexcept;

    std::map<std::uint64_t, Entity> entities_; // Key order is creation order.
    std::deque<core::EntityId> marked_;
    Visitor destroy_handler_;
    std::uint64_t next_id_{1};
    bool updating_{};
    bool removing_{};
};

} // namespace retroforge::engine
