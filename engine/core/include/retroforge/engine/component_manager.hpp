#pragma once

#include <retroforge/engine/entity_manager.hpp>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <type_traits>
#include <typeindex>
#include <utility>
#include <vector>

namespace retroforge::engine {

class ComponentManager;

// What a component may reach: its owner and, through the manager, other
// components. Valid only for the duration of the call.
struct ComponentContext {
    core::EntityId entity;
    ComponentManager& components;
};

// Base of built-in and custom components. Derive from it, register the type with
// a ComponentManager, then attach it.
class Component {
public:
    virtual ~Component() = default;

    // Called once, after the component can be found.
    virtual void on_attach(const ComponentContext&) noexcept {}
    // Called once before release, while the component can still be found.
    virtual void on_detach(const ComponentContext&) noexcept {}
    // Called on every component, including those of inactive entities, when
    // ComponentManager::update starts. Discard results that last one update.
    virtual void on_update_start() noexcept {}
    // Called by ComponentManager::update with the simulation step.
    virtual void update(const ComponentContext&, std::chrono::nanoseconds) {}

protected:
    Component() = default;
    Component(const Component&) = default;
    Component(Component&&) = default;
    Component& operator=(const Component&) = default;
    Component& operator=(Component&&) = default;
};

// Owns the components of one EntityManager's entities, at most one of each type
// per entity. It takes the entity manager's destroy handler, so use one
// ComponentManager per EntityManager and do not replace the handler. The entity
// manager must outlive it. Do not destroy it from a component callback. Not
// thread safe.
//
// Attaching takes effect at once, but a component attached during update is
// first updated by the next. Removing during update stops further updates; the
// component stays findable until the update ends. Outside update, removal is
// immediate.
//
// Pointers returned by attach and find are valid until the component is removed.
class ComponentManager {
public:
    explicit ComponentManager(EntityManager& entities);
    ComponentManager(const ComponentManager&) = delete;
    ComponentManager& operator=(const ComponentManager&) = delete;
    // Detaches every remaining component.
    ~ComponentManager();

    // Makes T attachable. The type and the name must both be new.
    template <typename T>
    [[nodiscard]] core::Result<void> register_type(std::string name) {
        static_assert(std::is_base_of_v<Component, T> && !std::is_same_v<Component, T>);
        return register_type(typeid(T), std::move(name));
    }

    // Fails for an unregistered type, an unknown or dying entity, or a second
    // component of the same type. Also fails if on_attach removes it or destroys
    // the entity, even where that removal is deferred.
    template <typename T>
    [[nodiscard]] core::Result<T*> attach(core::EntityId id, T component = {}) {
        static_assert(std::is_base_of_v<Component, T> && !std::is_same_v<Component, T>);
        auto owned = std::make_shared<T>(std::move(component));
        const auto attached = attach(id, typeid(T), owned);
        if (!attached) return core::Result<T*>::failure(attached.error());
        return core::Result<T*>::success(owned.get());
    }

    template <typename T>
    [[nodiscard]] T* find(core::EntityId id) noexcept {
        return static_cast<T*>(find(id, typeid(T)));
    }
    template <typename T>
    [[nodiscard]] const T* find(core::EntityId id) const noexcept {
        return static_cast<const T*>(find(id, typeid(T)));
    }

    // Fails with component.not_found if the entity has no component of type T.
    template <typename T>
    [[nodiscard]] core::Result<void> remove(core::EntityId id) {
        return remove(id, typeid(T));
    }

    [[nodiscard]] std::size_t count(core::EntityId id) const noexcept;

    // Updates components of active entities: entities in creation order, then
    // components in attachment order. Uses EntityManager::update, so it cannot
    // be nested in another update. If a component throws, the exception
    // propagates and pending removals are applied by the next update.
    [[nodiscard]] core::Result<void> update(std::chrono::nanoseconds elapsed);

private:
    struct Slot {
        std::type_index type;
        std::shared_ptr<Component> component;
        std::uint64_t serial{};
        bool remove_requested{};
        bool detaching{};
    };
    using Slots = std::vector<std::shared_ptr<Slot>>;

    core::Result<void> register_type(std::type_index type, std::string name);
    core::Result<void> attach(core::EntityId id, std::type_index type,
                              std::shared_ptr<Component> component);
    core::Result<void> remove(core::EntityId id, std::type_index type);
    [[nodiscard]] std::shared_ptr<Slot> slot(core::EntityId id,
                                             std::type_index type) const noexcept;
    [[nodiscard]] Component* find(core::EntityId id, std::type_index type) const noexcept;
    void detach(core::EntityId id, const std::shared_ptr<Slot>& target) noexcept;
    void release(core::EntityId id) noexcept;
    void apply_removals() noexcept;

    EntityManager& entities_;
    std::map<std::type_index, std::string> types_;
    std::map<std::uint64_t, Slots> components_;
    std::vector<std::pair<core::EntityId, std::shared_ptr<Slot>>> removals_;
    std::uint64_t next_serial_{1};
    bool updating_{};
    bool closing_{};
};

} // namespace retroforge::engine
