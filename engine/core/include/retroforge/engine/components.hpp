#pragma once

#include <retroforge/core/math.hpp>
#include <retroforge/engine/animation.hpp>
#include <retroforge/engine/component_manager.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>

namespace retroforge::engine {

// The initial component types. Apart from animation playback they hold data
// only; the systems that act on it come in later phases.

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
};

struct MovementComponent final : Component {
    core::Vec2f direction{}; // Requested by whatever controls the entity.
    float speed{};           // Logical pixels per second.
};

struct HealthComponent final : Component {
    int current{};
    int maximum{};
};

struct StatisticsComponent final : Component {
    std::map<std::string, int> values;
};

struct InventoryReferenceComponent final : Component {
    core::AssetId inventory_id{};
};

struct EquipmentReferenceComponent final : Component {
    core::AssetId equipment_id{};
};

struct InteractionComponent final : Component {
    std::string action;
    float range{}; // Logical pixels.
    bool enabled{true};
};

struct EventReceiverComponent final : Component {
    // Set by the owner of the behaviour. Outside ComponentManager::update it
    // must not remove this component or destroy its entity while running.
    std::function<void(core::EntityId, std::string_view)> handler;
};

// Registers every type above. Fails if any is already registered.
[[nodiscard]] core::Result<void> register_built_in_components(ComponentManager& components);

} // namespace retroforge::engine
