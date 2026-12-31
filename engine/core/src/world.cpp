#include <retroforge/engine/world.hpp>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace retroforge::engine {
namespace {

[[nodiscard]] core::Result<void> fail(const char* code, const char* message) {
    return core::Result<void>::failure({core::ErrorCategory::not_found, code, message});
}

template <typename Items>
[[nodiscard]] auto named(const Items& items, std::string_view name) {
    const auto found = std::find_if(items.begin(), items.end(),
                                    [&](const auto& item) { return item.name == name; });
    return found == items.end() ? nullptr : &*found;
}

[[nodiscard]] core::Vec2f world_point(core::Vec2i origin, core::Vec2i local) {
    return {static_cast<float>(origin.x) + static_cast<float>(local.x),
            static_cast<float>(origin.y) + static_cast<float>(local.y)};
}

} // namespace

core::Result<void> World::open(core::WorldData data, const core::AssetRegistry& registry) {
    if (const auto valid = core::validate_world(data, registry); !valid) return valid;
    std::map<std::string, Instance, std::less<>> instances;
    for (const auto& placement : data.pieces) {
        // validate_world has checked both the asset and its type.
        auto piece = std::dynamic_pointer_cast<const core::MapPieceDefinition>(
            registry.find(placement.piece_id).value());
        instances.emplace(placement.name, Instance{placement, std::move(piece), {}, false});
    }
    close();
    data_ = std::move(data);
    instances_ = std::move(instances);
    registry_ = &registry;
    return core::Result<void>::success();
}

void World::close() noexcept {
    map_.unload();
    for (const auto& [name, instance] : instances_) {
        // An object the game already destroyed is not an error.
        for (const auto& [object, state] : instance.objects) (void)entities_.destroy(state.id);
    }
    instances_.clear();
    data_ = {};
    current_.clear();
    registry_ = nullptr;
}

WorldState World::capture() const {
    WorldState state;
    state.current = current_;
    for (const auto& [name, instance] : instances_) {
        if (!instance.visited) continue;
        auto& objects = state.visited[name];
        for (const auto& [object, saved] : instance.objects) {
            const Entity* entity = entities_.find(saved.id);
            const auto* transform = components_.find<TransformComponent>(saved.id);
            if (!entity || entity->destroy_requested || !transform) continue;
            // Objects of sections that are not loaded are all inactive.
            objects.emplace(object, WorldObjectState{transform->position,
                                                     name == current_ ? entity->active
                                                                      : saved.active});
        }
    }
    return state;
}

core::Result<void> World::check(const WorldState& state) const {
    const auto bad = [] {
        return fail("world.invalid_state", "The saved state does not fit this world.");
    };
    if (!registry_) return fail("world.not_open", "No world is open.");
    if (!state.current.empty() && !state.visited.contains(state.current)) return bad();
    for (const auto& [name, objects] : state.visited) {
        const auto found = instances_.find(name);
        if (found == instances_.end()) return bad();
        for (const auto& [object, saved] : objects) {
            if (!named(found->second.piece->data().map.objects, object) ||
                !std::isfinite(saved.position.x) || !std::isfinite(saved.position.y)) {
                return bad();
            }
        }
    }
    return core::Result<void>::success();
}

core::Result<void> World::restore(const WorldState& state) {
    if (const auto valid = check(state); !valid) return valid;
    std::map<std::string, std::map<std::string, Object>> spawned;
    const auto discard = [&] {
        for (const auto& [name, objects] : spawned) {
            for (const auto& [object, made] : objects) (void)entities_.destroy(made.id);
        }
    };
    for (const auto& [name, objects] : state.visited) {
        const Instance& instance = instances_.find(name)->second;
        for (const auto& [object, saved] : objects) {
            const auto* placed = named(instance.piece->data().map.objects, object);
            const auto id = entities_.create({object, placed->asset_id}, false);
            spawned[name].emplace(object, Object{id, saved.active});
            TransformComponent transform;
            transform.position = saved.position;
            if (const auto attached = components_.attach<TransformComponent>(id, transform);
                !attached) {
                discard();
                return core::Result<void>::failure(attached.error());
            }
        }
    }
    if (state.current.empty()) {
        map_.unload();
    } else {
        const Instance& target = instances_.find(state.current)->second;
        auto metadata = target.piece->metadata();
        metadata.kind = core::AssetKind::map;
        if (const auto loaded = map_.load({std::move(metadata), target.piece->data().map},
                                          *registry_, target.placement.position);
            !loaded) {
            discard();
            return loaded;
        }
    }

    // Nothing below can fail.
    for (auto& [name, instance] : instances_) {
        for (const auto& [object, old] : instance.objects) (void)entities_.destroy(old.id);
        instance.objects = std::move(spawned[name]);
        instance.visited = state.visited.contains(name);
    }
    current_ = state.current;
    if (!current_.empty()) {
        for (const auto& [name, made] : instances_.find(current_)->second.objects) {
            (void)entities_.set_active(made.id, made.active);
        }
    }
    return core::Result<void>::success();
}

core::Result<void> World::enter(core::EntityId player, std::string_view instance,
                                std::string_view entry_point) {
    const auto found = instances_.find(instance);
    if (found == instances_.end()) return fail("world.not_found", "No such instance.");
    const auto* entry = named(found->second.piece->data().entry_points, entry_point);
    if (!entry) return fail("world.not_found", "No such entry point.");
    return move_to(player, found->first, entry->position);
}

core::Result<void> World::enter_location(core::EntityId player, std::string_view location) {
    const auto* found = named(data_.locations, location);
    if (!found) return fail("world.not_found", "No such location.");
    return move_to(player, found->instance, found->position);
}

core::Result<void> World::take_exit(core::EntityId player, std::string_view exit_point) {
    for (const auto& link : data_.connections) {
        if (link.from_instance == current_ && link.exit_point == exit_point) {
            return enter(player, link.to_instance, link.entry_point);
        }
    }
    return fail("world.no_connection", "This exit leads nowhere.");
}

core::Result<core::EntityId> World::find_object(std::string_view name) const {
    using Found = core::Result<core::EntityId>;
    if (const auto* reference = named(data_.objects, name)) {
        const auto& objects = instances_.find(reference->instance)->second.objects;
        const auto object = objects.find(reference->object);
        if (object != objects.end()) {
            const Entity* entity = entities_.find(object->second.id);
            if (entity && !entity->destroy_requested) return Found::success(object->second.id);
        }
    }
    return Found::failure(
        {core::ErrorCategory::not_found, "world.not_found", "No such object entity."});
}

core::Result<void> World::move_to(core::EntityId player, const std::string& instance,
                                  core::Vec2i local) {
    const Entity* entity = entities_.find(player);
    auto* transform = components_.find<TransformComponent>(player);
    if (!entity || entity->destroy_requested || !transform) {
        return fail("world.invalid_player", "The player needs an entity with a transform.");
    }
    for (const auto& [name, other] : instances_) {
        for (const auto& [object, state] : other.objects) {
            if (state.id == player) {
                return fail("world.invalid_player", "A world object cannot be the player.");
            }
        }
    }
    Instance& target = instances_.find(instance)->second;
    if (instance != current_) {
        if (const auto loaded = load_section(target); !loaded) return loaded;
    }
    transform->position = world_point(target.placement.position, local);
    return core::Result<void>::success();
}

core::Result<void> World::load_section(Instance& target) {
    const auto& piece = *target.piece;
    // Spawn the objects of a first visit, inactive, so a failure can undo them.
    std::map<std::string, Object> spawned;
    const auto discard = [&] {
        for (const auto& [name, state] : spawned) (void)entities_.destroy(state.id);
    };
    if (!target.visited) {
        for (const auto& object : piece.data().map.objects) {
            const auto id = entities_.create({object.name, object.asset_id}, false);
            spawned.emplace(object.name, Object{id, true});
            TransformComponent transform;
            transform.position = world_point(target.placement.position, object.position);
            const auto attached = components_.attach<TransformComponent>(id, transform);
            if (!attached) {
                discard();
                return core::Result<void>::failure(attached.error());
            }
        }
    }

    auto metadata = piece.metadata();
    metadata.kind = core::AssetKind::map;
    const auto loaded = map_.load({std::move(metadata), piece.data().map}, *registry_,
                                  target.placement.position);
    if (!loaded) {
        discard();
        return loaded;
    }

    // Nothing below can fail: missing entities were destroyed by the game.
    if (const auto previous = instances_.find(current_); previous != instances_.end()) {
        for (auto& [name, state] : previous->second.objects) {
            if (const Entity* entity = entities_.find(state.id)) {
                state.active = entity->active;
                (void)entities_.set_active(state.id, false);
            }
        }
    }
    if (!target.visited) {
        target.objects = std::move(spawned);
        target.visited = true;
    }
    for (const auto& [name, state] : target.objects) {
        (void)entities_.set_active(state.id, state.active);
    }
    current_ = target.placement.name;
    return core::Result<void>::success();
}

} // namespace retroforge::engine
