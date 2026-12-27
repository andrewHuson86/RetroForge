#pragma once

#include <retroforge/core/container_definition.hpp>
#include <retroforge/engine/interaction.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace retroforge::engine {

// The interaction action that opens a container.
inline constexpr std::string_view container_open_action = "open";

enum class ContainerEventType : std::uint8_t { unlocked, locked, opened, closed };

struct ContainerEvent {
    ContainerEventType type{};
    core::AssetId container_id{};
};

// One container in a playthrough. It keeps its contents and state for as long as
// it lives and across saves; an entity refers to it with a
// ContainerReferenceComponent. Items move only while it is open, and a failed
// move changes neither side. The registry must outlive it. Not thread safe.
class Container {
public:
    // Called after each state change. It must not throw or destroy the container.
    using Listener = std::function<void(const ContainerEvent&)>;

    // A new container with the definition's contents, lock and a new identity.
    [[nodiscard]] static core::Result<std::unique_ptr<Container>> create(
        const core::AssetRegistry& registry, const core::AssetId& definition_id);
    // A saved container. Listeners are not saved.
    [[nodiscard]] static core::Result<std::unique_ptr<Container>> restore(
        const core::AssetRegistry& registry, std::string_view serialized);
    [[nodiscard]] core::Result<std::string> serialize() const;

    Container(const Container&) = delete; // A copy would duplicate items.
    Container& operator=(const Container&) = delete;

    [[nodiscard]] const core::AssetId& instance_id() const noexcept { return instance_id_; }
    [[nodiscard]] const core::ContainerDefinition& definition() const noexcept {
        return *definition_;
    }

    // The interface for UI: read the contents and subscribe to their changes.
    [[nodiscard]] const Inventory& contents() const noexcept { return inventory_; }
    void set_contents_listener(Inventory::Listener listener) {
        inventory_.set_listener(std::move(listener));
    }
    void set_listener(Listener listener) { listener_ = std::move(listener); }

    [[nodiscard]] bool locked() const noexcept { return locked_; }
    [[nodiscard]] bool opened() const noexcept { return opened_; }

    // Needs the key in holder, and uses one up if the definition says so.
    [[nodiscard]] core::Result<void> unlock(Inventory& holder);
    // Needs the key in holder and a closed container.
    [[nodiscard]] core::Result<void> lock(const Inventory& holder);
    // Fails while locked. Opening an open container does nothing.
    [[nodiscard]] core::Result<void> open();
    void close();

    // Moves units of one stack out of, or into, the container.
    [[nodiscard]] core::Result<void> take(Inventory& to, const core::AssetId& instance_id,
                                          std::uint32_t quantity);
    [[nodiscard]] core::Result<void> put(Inventory& from, const core::AssetId& instance_id,
                                         std::uint32_t quantity);
    // Moves as many units of every stack as fit; the rest stay. Returns the
    // number moved. Stops if a listener closes the container.
    [[nodiscard]] core::Result<std::uint64_t> collect_all(Inventory& to);

private:
    Container(const core::AssetRegistry& registry,
              std::shared_ptr<const core::ContainerDefinition> definition,
              const core::AssetId& instance_id)
        : definition_(std::move(definition)), instance_id_(instance_id), inventory_(registry) {}

    void notify(ContainerEventType type) const;

    std::shared_ptr<const core::ContainerDefinition> definition_;
    core::AssetId instance_id_;
    Inventory inventory_;
    bool locked_{};
    bool opened_{};
    Listener listener_;
};

struct ContainerOpening {
    InteractionEvent interaction;
    std::uint64_t collected{}; // Units moved by automatic collection.
};

// Opens the container that target stands for, as the "open" interaction. A locked
// container is unlocked with a key from the character's inventory. A refusal
// changes nothing. The interaction is reported before the container changes; the
// interaction's handler and listener must not change this container or the
// character's inventory.
[[nodiscard]] core::Result<ContainerOpening> open_container(
    Container& container, InteractionSystem& interactions, const ComponentManager& components,
    Character& character, core::EntityId actor, core::EntityId target, core::Vec2f facing);

} // namespace retroforge::engine
