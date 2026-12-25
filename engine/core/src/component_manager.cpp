#include <retroforge/engine/component_manager.hpp>

#include <algorithm>

namespace retroforge::engine {
namespace {

[[nodiscard]] core::Result<void> fail(core::ErrorCategory category, const char* code,
                                      const char* message) {
    return core::Result<void>::failure({category, code, message});
}

} // namespace

ComponentManager::ComponentManager(EntityManager& entities) : entities_(entities) {
    entities_.set_destroy_handler([this](core::EntityId id) { release(id); });
}

ComponentManager::~ComponentManager() {
    closing_ = true;
    while (!components_.empty()) release(core::EntityId{components_.begin()->first});
    entities_.set_destroy_handler({});
}

core::Result<void> ComponentManager::register_type(std::type_index type, std::string name) {
    if (name.empty()) {
        return fail(core::ErrorCategory::invalid_argument, "component.invalid_name",
                    "A component type needs a name.");
    }
    const bool taken = types_.contains(type) ||
        std::any_of(types_.begin(), types_.end(),
                    [&](const auto& entry) { return entry.second == name; });
    if (taken) {
        return fail(core::ErrorCategory::already_exists, "component.type_registered",
                    "This component type or name is already registered.");
    }
    types_.emplace(type, std::move(name));
    return core::Result<void>::success();
}

core::Result<void> ComponentManager::attach(core::EntityId id, std::type_index type,
                                            std::shared_ptr<Component> component) {
    if (!types_.contains(type)) {
        return fail(core::ErrorCategory::not_found, "component.unregistered_type",
                    "The component type is not registered.");
    }
    const Entity* entity = entities_.find(id);
    if (!entity) {
        return fail(core::ErrorCategory::not_found, "entity.not_found",
                    "No entity has this ID.");
    }
    if (closing_ || entity->destroy_requested) {
        return fail(core::ErrorCategory::invalid_argument, "component.entity_destroyed",
                    "Cannot attach to an entity that is being destroyed.");
    }
    if (slot(id, type)) {
        return fail(core::ErrorCategory::already_exists, "component.duplicate",
                    "The entity already has a component of this type.");
    }
    const auto added = std::make_shared<Slot>(Slot{type, std::move(component), next_serial_++});
    components_[id.value].push_back(added);
    added->component->on_attach({id, *this});
    // During an update the removal is only requested at this point.
    const Entity* owner = entities_.find(id);
    if (slot(id, type) != added || added->remove_requested || owner->destroy_requested) {
        return fail(core::ErrorCategory::invalid_argument, "component.removed_during_attach",
                    "The component or its entity was removed by on_attach.");
    }
    return core::Result<void>::success();
}

core::Result<void> ComponentManager::remove(core::EntityId id, std::type_index type) {
    const auto target = slot(id, type);
    if (!target) {
        return fail(core::ErrorCategory::not_found, "component.not_found",
                    "The entity has no component of this type.");
    }
    if (!updating_) {
        detach(id, target);
    } else if (!target->remove_requested) {
        removals_.emplace_back(id, target);
        target->remove_requested = true;
    }
    return core::Result<void>::success();
}

std::shared_ptr<ComponentManager::Slot> ComponentManager::slot(
    core::EntityId id, std::type_index type) const noexcept {
    const auto found = components_.find(id.value);
    if (found == components_.end()) return nullptr;
    for (const auto& candidate : found->second) {
        if (candidate->type == type) return candidate;
    }
    return nullptr;
}

Component* ComponentManager::find(core::EntityId id, std::type_index type) const noexcept {
    const auto found = slot(id, type);
    return found ? found->component.get() : nullptr;
}

std::size_t ComponentManager::count(core::EntityId id) const noexcept {
    const auto found = components_.find(id.value);
    return found == components_.end() ? 0 : found->second.size();
}

void ComponentManager::detach(core::EntityId id, const std::shared_ptr<Slot>& target) noexcept {
    // A nested removal of the same component has nothing left to do.
    if (target->detaching) return;
    target->detaching = true;
    target->component->on_detach({id, *this});
    // on_detach may have changed the map, so look the entity up again.
    const auto found = components_.find(id.value);
    if (found == components_.end()) return;
    std::erase(found->second, target);
    if (found->second.empty()) components_.erase(found);
}

void ComponentManager::release(core::EntityId id) noexcept {
    // Last attached, first detached. One already detaching is left to its caller.
    for (;;) {
        const auto found = components_.find(id.value);
        if (found == components_.end()) return;
        const auto& slots = found->second;
        const auto next = std::find_if(slots.rbegin(), slots.rend(),
                                       [](const auto& s) { return !s->detaching; });
        if (next == slots.rend()) return;
        const auto target = *next; // Keeps the component alive through on_detach.
        detach(id, target);
    }
}

void ComponentManager::apply_removals() noexcept {
    while (!removals_.empty()) {
        const auto [id, target] = std::move(removals_.back());
        removals_.pop_back();
        // Skip one already released with its entity.
        if (slot(id, target->type) == target) detach(id, target);
    }
}

core::Result<void> ComponentManager::update(std::chrono::nanoseconds elapsed) {
    if (updating_) {
        return fail(core::ErrorCategory::invalid_argument, "component.reentrant_update",
                    "update cannot be called from a component update.");
    }
    apply_removals();
    for (const auto& [id, slots] : components_) {
        for (const auto& current : slots) current->component->on_update_start();
    }

    struct Guard {
        bool& flag;
        ~Guard() { flag = false; }
    };
    {
        updating_ = true;
        const Guard guard{updating_};
        const auto limit = next_serial_;
        const auto result = entities_.update([&](core::EntityId id) {
            const auto found = components_.find(id.value);
            if (found == components_.end()) return;
            const Slots snapshot = found->second; // Components may attach more.
            for (const auto& current : snapshot) {
                const Entity* entity = entities_.find(id);
                if (!entity || !entity->active || entity->destroy_requested) break;
                if (current->serial >= limit || current->remove_requested ||
                    current->detaching) continue;
                current->component->update({id, *this}, elapsed);
            }
        });
        if (!result) return result;
    }
    apply_removals();
    return core::Result<void>::success();
}

} // namespace retroforge::engine
