#pragma once

#include <retroforge/core/world_definition.hpp>
#include <retroforge/engine/map.hpp>

#include <cstddef>
#include <map>
#include <string>
#include <string_view>

namespace retroforge::engine {

// A world of placed map pieces with one section (instance) loaded at a time.
//
// The loaded section has its colliders and an active entity, with a
// TransformComponent, for each object placement. Leaving a section removes the
// colliders and deactivates the objects instead of destroying them, so their
// components last and a later visit reuses them. An object the game destroys
// stays destroyed. State lasts while the world is open; it is not saved.
//
// A transition only sets the position of the player's transform. The player
// must be the game's own entity, not a world object. The entities, components,
// movement system and registry must outlive this. Not thread safe. Do not call
// open, close or a transition during an entity or component update.
class World {
public:
    World(EntityManager& entities, ComponentManager& components, MovementSystem& movement)
        : entities_(entities), components_(components), map_(entities, components, movement) {}
    ~World() { close(); }
    World(const World&) = delete;
    World& operator=(const World&) = delete;

    // Validates and replaces any open world. No section is loaded until a
    // transition. On failure nothing changes.
    [[nodiscard]] core::Result<void> open(core::WorldData data,
                                          const core::AssetRegistry& registry);
    // Unloads the section and destroys every object entity of the world.
    void close() noexcept;

    // Transitions. Each loads the target section if needed, then moves the
    // player there. On failure nothing changes.
    [[nodiscard]] core::Result<void> enter(core::EntityId player, std::string_view instance,
                                           std::string_view entry_point);
    [[nodiscard]] core::Result<void> enter_location(core::EntityId player,
                                                    std::string_view location);
    // Follows the connection from this exit point of the loaded section.
    [[nodiscard]] core::Result<void> take_exit(core::EntityId player,
                                               std::string_view exit_point);

    // Empty if no section is loaded.
    [[nodiscard]] const std::string& current_instance() const noexcept { return current_; }
    // The entity of a world object reference. Fails with world.not_found for an
    // unknown name, a section not yet visited or a destroyed object.
    [[nodiscard]] core::Result<core::EntityId> find_object(std::string_view name) const;

    // As Map, for the loaded section.
    void apply_tile_effects() { map_.apply_tile_effects(); }
    [[nodiscard]] core::Result<std::size_t> draw(PixelArtRenderer& renderer, core::RectI view,
                                                 const TileImageSource& images) const {
        return map_.draw(renderer, view, images);
    }

private:
    struct Object {
        core::EntityId id;
        bool active{true}; // Restored when the section is loaded again.
    };
    struct Instance {
        core::PlacedPiece placement;
        std::shared_ptr<const core::MapPieceDefinition> piece;
        std::map<std::string, Object> objects; // Empty until first visited.
        bool visited{};
    };

    [[nodiscard]] core::Result<void> move_to(core::EntityId player, const std::string& instance,
                                             core::Vec2i local);
    [[nodiscard]] core::Result<void> load_section(Instance& target);

    EntityManager& entities_;
    ComponentManager& components_;
    Map map_;
    const core::AssetRegistry* registry_{};
    core::WorldData data_;
    std::map<std::string, Instance, std::less<>> instances_;
    std::string current_;
};

} // namespace retroforge::engine
