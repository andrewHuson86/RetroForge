#pragma once

#include <retroforge/core/equipment_definition.hpp>
#include <retroforge/core/math.hpp>
#include <retroforge/core/movement_capability.hpp>
#include <retroforge/engine/animation.hpp>
#include <retroforge/engine/component_manager.hpp>

#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace retroforge::engine {

// The initial component types. Apart from animation playback they hold data
// only; systems such as CollisionSystem and MovementSystem act on it.

struct TransformComponent final : Component {
    core::Vec2f position{}; // Logical pixels in the world.
};

struct SpriteRendererComponent final : Component {
    core::AssetId sprite_id{};
    int layer{};
    bool visible{true};
};

// Advances its controller on every update. It does not change the sprite
// renderer; the game reads controller.sprite_id().
struct AnimationComponent final : Component {
    AnimationController controller;
    AnimationUpdate last_update; // Events of the latest ComponentManager::update.

    void on_update_start() noexcept override { last_update = {}; }
    void update(const ComponentContext&, std::chrono::nanoseconds elapsed) override {
        last_update = controller.update(elapsed);
    }
};

inline constexpr std::uint32_t all_collision_layers = 0xFFFFFFFFU;

// Two colliders interact only if each one's mask shares a bit with the other's
// layer. A collider with layer 0 or mask 0 interacts with nothing.
struct ColliderComponent final : Component {
    core::BoundingBox bounds{}; // Relative to the transform position.
    bool solid{true};           // False for a trigger.
    std::uint32_t layer{1};     // Bits of the layers it is on.
    std::uint32_t mask{all_collision_layers}; // Layers it collides with.
    bool fixed{}; // Level geometry: two fixed colliders never give events.
};

// What an entity is asked to do, from input, AI or a script. In world space,
// +y down. Zero means stop.
struct MovementCommand {
    core::Vec2f direction{};
};

enum class MovementDirections { four, eight };
enum class MovementState { idle, moving, blocked };

// falling needs no capability. running needs walk and run.
enum class MovementMode { walking, running, jumping, falling, swimming, climbing };

// Capability bits.
namespace movement_capability = core::movement_capability;

// A slow, boost or restriction from an event, item or status. Effects combine in
// any order: speed scales multiply and blocked capabilities add up.
struct MovementEffect {
    std::string source; // Identifies the effect; one per source.
    float speed_scale{1.0F};
    std::uint32_t blocked_capabilities{};
    std::optional<std::chrono::nanoseconds> remaining; // Empty: until removed.
};

// Data for MovementSystem.
struct MovementComponent final : Component {
    MovementCommand command; // Kept until replaced.
    MovementDirections directions{MovementDirections::eight};
    float speed{};        // Walking, in logical pixels per second.
    float run_speed{};
    float swim_speed{};
    float climb_speed{};
    float air_speed{};    // Horizontal control while jumping or falling.
    float acceleration{}; // Logical pixels per second squared; 0 is instant.
    float deceleration{}; // Used when stopping; 0 is instant.
    std::uint32_t capabilities{movement_capability::walk};

    // Jumping and falling. Side view uses jump_speed and gravity; top-down uses
    // jump_duration.
    float jump_speed{};     // Initial upward speed.
    float gravity{};        // Logical pixels per second squared; 0 never falls.
    float max_fall_speed{}; // 0 is unlimited.
    std::chrono::nanoseconds jump_duration{};

    // Written by MovementSystem.
    core::Vec2f velocity{};
    MovementState state{MovementState::idle};
    // Change through MovementSystem::request_mode, apply_effect and
    // remove_effect, which validate.
    MovementMode mode{MovementMode::walking};
    std::vector<MovementEffect> effects;
    std::chrono::nanoseconds jump_remaining{};
};

// Marks a trigger collider as somewhere movers may swim or climb.
struct MovementAreaComponent final : Component {
    MovementMode mode{MovementMode::swimming}; // swimming or climbing.
};

struct HealthComponent final : Component {
    int current{};
    int maximum{};
};

struct StatisticsComponent final : Component {
    std::map<std::string, int> values;
};

// Names the Character an entity stands for in the current map section.
struct CharacterReferenceComponent final : Component {
    core::AssetId character_id{};
};

// Names the Container an entity stands for in the current map section.
struct ContainerReferenceComponent final : Component {
    core::AssetId container_id{};
};

struct InventoryReferenceComponent final : Component {
    core::AssetId inventory_id{};
};

struct EquipmentReferenceComponent final : Component {
    core::AssetId equipment_id{};
};

// One thing that can be done with an entity. InteractionSystem acts on it.
struct Interaction {
    std::string action; // The type, chosen by the game; matched by characters.
    float range{};      // Logical pixels, inclusive.
    bool enabled{true}; // Availability.
    std::string prompt; // Text to show the player; may be empty.
    bool must_face{};   // The actor must face the target.
    // If not zero, the actor must be on this side of the target.
    core::Vec2f side{};
    core::EquipmentStats required_statistics; // Minimum totals of the character.
    std::vector<core::AssetId> required_items; // Held, not consumed.
};

// The first interaction is the component itself. Actions should be unique; only
// the first of a repeated one is used.
struct InteractionComponent final : Component, Interaction {
    std::vector<Interaction> additional;
};

struct EventReceiverComponent final : Component {
    // Set by the owner of the behaviour. Outside ComponentManager::update it
    // must not remove this component or destroy its entity while running.
    std::function<void(core::EntityId, std::string_view)> handler;
};

// Registers every type above. Fails if any is already registered.
[[nodiscard]] core::Result<void> register_built_in_components(ComponentManager& components);

} // namespace retroforge::engine
