#pragma once

#include <retroforge/core/map_piece_definition.hpp>

#include <string>
#include <vector>

namespace retroforge::core {

// One instance of a map piece. The name identifies the instance in the world.
struct PlacedPiece {
    std::string name;
    AssetId piece_id{};
    Vec2i position{}; // World pixels of the piece's top left.

    friend bool operator==(const PlacedPiece&, const PlacedPiece&) = default;
};

// One way, from an exit point of one instance to an entry point of another (or
// the same). A two-way passage is two connections.
struct WorldConnection {
    std::string name;
    std::string from_instance, exit_point;
    std::string to_instance, entry_point;

    friend bool operator==(const WorldConnection&, const WorldConnection&) = default;
};

struct NamedLocation {
    std::string name;
    std::string instance;
    Vec2i position{}; // Pixels from the instance's top left.

    friend bool operator==(const NamedLocation&, const NamedLocation&) = default;
};

// A world-wide name for one object placement of one instance.
struct WorldObjectReference {
    std::string name;
    std::string instance;
    std::string object;

    friend bool operator==(const WorldObjectReference&, const WorldObjectReference&) = default;
};

struct WorldData {
    std::vector<PlacedPiece> pieces;
    std::vector<WorldConnection> connections;
    std::vector<NamedLocation> locations;
    std::vector<WorldObjectReference> objects;

    friend bool operator==(const WorldData&, const WorldData&) = default;
};

// Checks names, that every piece is a valid map piece in the registry, that
// pieces do not overlap or leave the 32-bit coordinate range, that each exit
// leads to at most one place and that every reference resolves.
[[nodiscard]] Result<void> validate_world(const WorldData& world, const AssetRegistry& registry);

} // namespace retroforge::core
