#include <retroforge/engine/components.hpp>

namespace retroforge::engine {

core::Result<void> register_built_in_components(ComponentManager& components) {
    auto result = core::Result<void>::success();
    const auto add = [&]<typename T>(const char* name) {
        if (result) result = components.register_type<T>(name);
    };
    add.operator()<TransformComponent>("transform");
    add.operator()<SpriteRendererComponent>("sprite_renderer");
    add.operator()<AnimationComponent>("animation_controller");
    add.operator()<ColliderComponent>("collider");
    add.operator()<MovementComponent>("movement_controller");
    add.operator()<MovementAreaComponent>("movement_area");
    add.operator()<HealthComponent>("health");
    add.operator()<StatisticsComponent>("statistics");
    add.operator()<InventoryReferenceComponent>("inventory_reference");
    add.operator()<CharacterReferenceComponent>("character_reference");
    add.operator()<ContainerReferenceComponent>("container_reference");
    add.operator()<EquipmentReferenceComponent>("equipment_reference");
    add.operator()<InteractionComponent>("interaction");
    add.operator()<EventReceiverComponent>("event_receiver");
    return result;
}

} // namespace retroforge::engine
