#include <retroforge/engine/entity_manager.hpp>

#include <utility>

namespace retroforge::engine {
namespace {

[[nodiscard]] core::Result<void> missing_entity() {
    return core::Result<void>::failure(
        {core::ErrorCategory::not_found, "entity.not_found",
         "No entity has this ID."});
}

} // namespace

core::EntityId EntityManager::create(EntityMetadata metadata, bool active) {
    const core::EntityId id{next_id_};
    entities_.emplace(id.value, Entity{id, std::move(metadata), active, false});
    ++next_id_;
    return id;
}

core::Result<void> EntityManager::destroy(core::EntityId id) {
    const auto found = entities_.find(id.value);
    if (found == entities_.end()) return missing_entity();
    if (!found->second.destroy_requested) {
        marked_.push_back(id);
        found->second.destroy_requested = true;
    }
    if (!updating_) remove_marked();
    return core::Result<void>::success();
}

const Entity* EntityManager::find(core::EntityId id) const noexcept {
    const auto found = entities_.find(id.value);
    return found == entities_.end() ? nullptr : &found->second;
}

core::Result<void> EntityManager::set_active(core::EntityId id, bool active) {
    const auto found = entities_.find(id.value);
    if (found == entities_.end()) return missing_entity();
    found->second.active = active;
    return core::Result<void>::success();
}

core::Result<void> EntityManager::set_metadata(core::EntityId id, EntityMetadata metadata) {
    const auto found = entities_.find(id.value);
    if (found == entities_.end()) return missing_entity();
    found->second.metadata = std::move(metadata);
    return core::Result<void>::success();
}

core::Result<void> EntityManager::update(const Visitor& visitor) {
    if (updating_ || removing_) {
        return core::Result<void>::failure(
            {core::ErrorCategory::invalid_argument, "entity.reentrant_update",
             "update cannot be called from a visitor or the destroy handler."});
    }
    if (!visitor) {
        return core::Result<void>::failure(
            {core::ErrorCategory::invalid_argument, "entity.missing_visitor",
             "update needs a visitor."});
    }

    struct Guard {
        bool& flag;
        ~Guard() { flag = false; }
    };
    {
        updating_ = true;
        const Guard guard{updating_};
        // Insertion keeps map iterators valid and removal is deferred.
        const auto limit = next_id_;
        for (auto it = entities_.begin(); it != entities_.end() && it->first < limit; ++it) {
            const Entity& entity = it->second;
            if (entity.active && !entity.destroy_requested) visitor(entity.id);
        }
    }
    remove_marked();
    return core::Result<void>::success();
}

void EntityManager::set_destroy_handler(Visitor handler) {
    destroy_handler_ = std::move(handler);
}

std::vector<core::EntityId> EntityManager::ids() const {
    std::vector<core::EntityId> result;
    result.reserve(entities_.size());
    for (const auto& [value, entity] : entities_) result.push_back(entity.id);
    return result;
}

void EntityManager::remove_marked() noexcept {
    // A destroy from the handler only queues; this loop picks it up.
    if (removing_) return;
    removing_ = true;
    while (!marked_.empty()) {
        const auto id = marked_.front();
        marked_.pop_front();
        if (destroy_handler_) destroy_handler_(id);
        entities_.erase(id.value);
    }
    removing_ = false;
}

} // namespace retroforge::engine
