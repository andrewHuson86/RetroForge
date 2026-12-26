#include <retroforge/core/world_definition.hpp>

#include <retroforge/core/asset_registry.hpp>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <utility>

namespace retroforge::core {
namespace {

[[nodiscard]] Result<void> fail(const char* code, std::string message) {
    return Result<void>::failure({ErrorCategory::invalid_argument, code, std::move(message)});
}

[[nodiscard]] bool blank(const std::string& text) {
    return std::all_of(text.begin(), text.end(),
                       [](unsigned char c) { return std::isspace(c) != 0; });
}

struct Placed {
    std::shared_ptr<const MapPieceDefinition> piece;
    std::int64_t left{}, top{}, right{}, bottom{};
};

template <typename Items>
[[nodiscard]] bool has_name(const Items& items, const std::string& name) {
    return std::any_of(items.begin(), items.end(),
                       [&](const auto& item) { return item.name == name; });
}

} // namespace

Result<void> validate_world(const WorldData& world, const AssetRegistry& registry) {
    std::map<std::string, Placed> placed;
    for (const auto& instance : world.pieces) {
        if (blank(instance.name) || placed.contains(instance.name)) {
            return fail("world.invalid_instance", "Instances need unique names.");
        }
        const auto asset = registry.find(instance.piece_id);
        if (!asset) return Result<void>::failure(asset.error());
        auto piece = std::dynamic_pointer_cast<const MapPieceDefinition>(asset.value());
        if (!piece) return fail("world.not_a_map_piece", instance.name + " is not a map piece.");
        if (const auto valid = piece->validate(); !valid) return valid;
        const auto& map = piece->data().map;
        const Placed area{piece, instance.position.x, instance.position.y,
            instance.position.x + std::int64_t{map.size.x} * map.tile_size.x,
            instance.position.y + std::int64_t{map.size.y} * map.tile_size.y};
        constexpr std::int64_t limit = std::numeric_limits<std::int32_t>::max();
        if (area.right > limit || area.bottom > limit) {
            return fail("world.out_of_range", instance.name + " is outside the world.");
        }
        for (const auto& [name, other] : placed) {
            if (area.left < other.right && other.left < area.right &&
                area.top < other.bottom && other.top < area.bottom) {
                return fail("world.overlap", instance.name + " overlaps " + name + ".");
            }
        }
        placed.emplace(instance.name, area);
    }

    std::set<std::string> names;
    std::set<std::pair<std::string, std::string>> exits;
    for (const auto& link : world.connections) {
        const auto from = placed.find(link.from_instance);
        const auto to = placed.find(link.to_instance);
        if (blank(link.name) || !names.insert(link.name).second || from == placed.end() ||
            to == placed.end() ||
            !has_name(from->second.piece->data().exit_points, link.exit_point) ||
            !has_name(to->second.piece->data().entry_points, link.entry_point) ||
            !exits.emplace(link.from_instance, link.exit_point).second) {
            return fail("world.invalid_connection", "Invalid connection: " + link.name);
        }
    }

    names.clear();
    for (const auto& location : world.locations) {
        const auto at = placed.find(location.instance);
        if (blank(location.name) || !names.insert(location.name).second || at == placed.end() ||
            location.position.x < 0 || location.position.y < 0 ||
            location.position.x >= at->second.right - at->second.left ||
            location.position.y >= at->second.bottom - at->second.top) {
            return fail("world.invalid_location", "Invalid location: " + location.name);
        }
    }

    names.clear();
    for (const auto& reference : world.objects) {
        const auto at = placed.find(reference.instance);
        if (blank(reference.name) || !names.insert(reference.name).second || at == placed.end() ||
            !has_name(at->second.piece->data().map.objects, reference.object)) {
            return fail("world.invalid_object", "Invalid object reference: " + reference.name);
        }
    }
    return Result<void>::success();
}

} // namespace retroforge::core
