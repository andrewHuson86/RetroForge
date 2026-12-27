#include <retroforge/engine/container.hpp>

#include <algorithm>
#include <utility>

#include <nlohmann/json.hpp>

namespace retroforge::engine {
namespace {

using Json = nlohmann::ordered_json;
using Done = core::Result<void>;
using Made = core::Result<std::unique_ptr<Container>>;

core::Error error(const char* code, const char* message) {
    return {core::ErrorCategory::invalid_argument, code, message};
}

Done reject(const char* code, const char* message) {
    return Done::failure(error(code, message));
}

Done not_open() { return reject("container.not_open", "The container is not open."); }

core::Error unreadable() {
    return {core::ErrorCategory::serialization, "container.invalid_document",
            "The container document is invalid."};
}

bool read_id(const Json& object, const char* key, core::AssetId& output) {
    const auto value = object.find(key);
    if (value == object.end() || !value->is_string()) return false;
    const auto id = core::AssetId::parse(value->get<std::string>());
    if (!id || id.value().is_null()) return false;
    output = id.value();
    return true;
}

} // namespace

Made Container::create(const core::AssetRegistry& registry, const core::AssetId& definition_id) {
    const auto asset = registry.find(definition_id);
    if (!asset) return Made::failure(asset.error());
    auto definition = std::dynamic_pointer_cast<const core::ContainerDefinition>(asset.value());
    if (!definition) {
        return Made::failure(
            error("container.not_a_container", "The asset is not a container definition."));
    }
    if (const auto valid = definition->validate(); !valid) return Made::failure(valid.error());
    const auto id = core::AssetId::generate();
    if (!id) return Made::failure(id.error());

    std::unique_ptr<Container> made(new Container(registry, std::move(definition), id.value()));
    const core::ContainerData& data = made->definition().data();
    InventoryLimits limits;
    if (data.max_stacks != 0) limits.max_stacks = data.max_stacks;
    if (data.max_weight != 0) limits.max_weight = data.max_weight;
    if (const auto set = made->inventory_.set_limits(std::move(limits)); !set) {
        return Made::failure(set.error());
    }
    for (const auto& [name, quantity] : data.contents) {
        const auto added =
            made->inventory_.add(*made->definition().content_id(name), quantity);
        if (!added) return Made::failure(added.error());
    }
    made->locked_ = data.locked;
    return Made::success(std::move(made));
}

core::Result<std::string> Container::serialize() const {
    using Text = core::Result<std::string>;
    const auto inventory = inventory_.serialize();
    if (!inventory) return inventory;
    const Json document = {{"format_version", 1},
                           {"container",
                            {{"instance_id", instance_id_.to_string()},
                             {"definition_id", definition_->id().to_string()},
                             {"locked", locked_},
                             {"opened", opened_},
                             {"inventory", Json::parse(inventory.value())}}}};
    // Every string is an ID or came from the inventory's own dump.
    return Text::success(document.dump(2));
}

Made Container::restore(const core::AssetRegistry& registry, std::string_view serialized) {
    const auto bad = [] { return Made::failure(unreadable()); };
    const Json document = Json::parse(serialized.begin(), serialized.end(), nullptr, false);
    if (!document.is_object() || !document.contains("format_version") ||
        document["format_version"] != 1 || !document.contains("container")) {
        return bad();
    }
    const Json& saved = document["container"];
    if (!saved.is_object()) return bad();
    core::AssetId instance_id;
    core::AssetId definition_id;
    if (!read_id(saved, "instance_id", instance_id) ||
        !read_id(saved, "definition_id", definition_id) || !saved.contains("locked") ||
        !saved["locked"].is_boolean() || !saved.contains("opened") ||
        !saved["opened"].is_boolean() || !saved.contains("inventory")) {
        return bad();
    }
    const bool locked = saved["locked"].get<bool>();
    const bool opened = saved["opened"].get<bool>();

    auto created = create(registry, definition_id);
    if (!created) return created;
    Container& made = *created.value();
    if (locked && (opened || !made.definition().key_id())) return bad();
    made.instance_id_ = instance_id;
    made.locked_ = locked;
    made.opened_ = opened;
    // The document parsed, so its text is valid UTF-8 and dump() cannot throw.
    if (const auto loaded = made.inventory_.load(saved["inventory"].dump()); !loaded) {
        return Made::failure(loaded.error());
    }
    return created;
}

void Container::notify(ContainerEventType type) const {
    // A copy, so the listener may replace itself.
    if (const Listener listener = listener_) listener({type, instance_id_});
}

core::Result<void> Container::unlock(Inventory& holder) {
    if (!locked_) return reject("container.not_locked", "The container is not locked.");
    // A locked container always has a key.
    const core::AssetId key = *definition_->key_id();
    if (holder.count(key) == 0) return reject("container.locked", "The key is missing.");
    // Unlocked first, so the holder's listener sees the finished state.
    locked_ = false;
    if (definition_->data().consume_key) {
        if (const auto used = holder.remove_item(key, 1); !used) {
            locked_ = true;
            return used;
        }
    }
    notify(ContainerEventType::unlocked);
    return Done::success();
}

core::Result<void> Container::lock(const Inventory& holder) {
    const auto key = definition_->key_id();
    if (!key) return reject("container.no_lock", "The container has no lock.");
    if (opened_ || locked_) {
        return reject("container.cannot_lock", "Only a closed, unlocked container can be locked.");
    }
    if (holder.count(*key) == 0) return reject("container.locked", "The key is missing.");
    locked_ = true;
    notify(ContainerEventType::locked);
    return Done::success();
}

core::Result<void> Container::open() {
    if (locked_) return reject("container.locked", "The container is locked.");
    if (opened_) return Done::success();
    opened_ = true;
    notify(ContainerEventType::opened);
    return Done::success();
}

void Container::close() {
    if (!opened_) return;
    opened_ = false;
    notify(ContainerEventType::closed);
}

core::Result<void> Container::take(Inventory& to, const core::AssetId& instance_id,
                                   std::uint32_t quantity) {
    if (!opened_) return not_open();
    return inventory_.transfer_quantity(to, instance_id, quantity);
}

core::Result<void> Container::put(Inventory& from, const core::AssetId& instance_id,
                                  std::uint32_t quantity) {
    if (!opened_) return not_open();
    return from.transfer_quantity(inventory_, instance_id, quantity);
}

core::Result<std::uint64_t> Container::collect_all(Inventory& to) {
    using Moved = core::Result<std::uint64_t>;
    if (!opened_) return Moved::failure(not_open().error());
    std::uint64_t moved = 0;
    // A copy, because each transfer changes the stacks.
    const auto stacks = inventory_.stacks();
    for (const auto& stack : stacks) {
        // A contents listener may have closed the container.
        if (!opened_) break;
        // Halving finds the largest amount that fits without copying the limits.
        std::uint32_t step = stack.quantity;
        while (step != 0 && opened_) {
            const ItemInstance* left = inventory_.find(stack.instance_id);
            if (!left) break;
            const auto units = std::min(step, left->quantity);
            if (inventory_.transfer_quantity(to, stack.instance_id, units)) {
                moved += units;
            } else {
                step = units / 2;
            }
        }
    }
    return Moved::success(moved);
}

core::Result<ContainerOpening> open_container(Container& container,
                                              InteractionSystem& interactions,
                                              const ComponentManager& components,
                                              Character& character, core::EntityId actor,
                                              core::EntityId target, core::Vec2f facing) {
    using Opened = core::Result<ContainerOpening>;
    const auto* reference = components.find<ContainerReferenceComponent>(target);
    if (!reference || reference->container_id != container.instance_id()) {
        return Opened::failure(
            error("container.wrong_target", "The entity does not stand for the container."));
    }
    const auto allowed =
        interactions.check(character, actor, target, container_open_action, facing);
    if (!allowed) return Opened::failure(allowed.error());
    if (container.locked() &&
        character.inventory().count(*container.definition().key_id()) == 0) {
        return Opened::failure(error("container.locked", "The key is missing."));
    }
    // Before unlocking, which may consume an item the interaction requires.
    auto reported =
        interactions.interact(character, actor, target, container_open_action, facing);
    if (!reported) return Opened::failure(reported.error());
    if (container.locked()) {
        const auto unlocked = container.unlock(character.inventory());
        if (!unlocked) return Opened::failure(unlocked.error());
    }
    if (const auto done = container.open(); !done) return Opened::failure(done.error());
    ContainerOpening opening{std::move(reported.value()), 0};
        // An opened listener may have closed it again.
    if (container.definition().data().auto_collect && container.opened()) {
        const auto collected = container.collect_all(character.inventory());
        if (!collected) return Opened::failure(collected.error());
        opening.collected = collected.value();
    }
    return Opened::success(std::move(opening));
}

} // namespace retroforge::engine
