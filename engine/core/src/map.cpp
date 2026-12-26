#include <retroforge/engine/map.hpp>

#include <retroforge/engine/tile.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numeric>

namespace retroforge::engine {
namespace {

[[nodiscard]] core::Result<void> fail(const char* code, const char* message) {
    return core::Result<void>::failure({core::ErrorCategory::invalid_argument, code, message});
}

// Rounds towards negative infinity; divisor is positive.
[[nodiscard]] std::int64_t floor_divide(std::int64_t value, std::int64_t divisor) noexcept {
    return value / divisor - (value % divisor < 0 ? 1 : 0);
}

} // namespace

core::Result<void> Map::load(const core::MapDefinition& map,
                             const core::AssetRegistry& registry,
                             core::Vec2i origin) {
    if (const auto valid = map.validate(); !valid) return valid;
    std::vector<std::shared_ptr<const core::TileDefinition>> tiles;
    for (const auto& id : map.tile_ids()) {
        const auto asset = registry.find(id);
        if (!asset) return core::Result<void>::failure(asset.error());
        auto tile = std::dynamic_pointer_cast<const core::TileDefinition>(asset.value());
        if (!tile) return fail("map.not_a_tile", "A map tile asset is not a tile.");
        if (const auto valid = tile->validate(); !valid) return valid;
        if (tile->data().size != map.data().tile_size) {
            return fail("map.tile_size_mismatch", "A tile does not match the map's tile size.");
        }
        tiles.push_back(std::move(tile));
    }
    auto definition = std::make_unique<const core::MapDefinition>(map);

    // Build the new colliders before unloading, so a failure changes nothing.
    const core::MapData& data = definition->data();
    const auto width = static_cast<std::size_t>(data.size.x);
    const auto height = static_cast<std::size_t>(data.size.y);
    std::vector<core::EntityId> created;
    const auto discard = [&] {
        for (const auto id : created) (void)entities_.destroy(id);
    };
    for (const auto& layer : data.layers) {
        if (!layer.collision) continue;
        std::vector<bool> used(layer.cells.size());
        for (std::size_t y = 0; y < height; ++y) {
            for (std::size_t x = 0; x < width; ++x) {
                const std::size_t at = y * width + x;
                const auto cell = layer.cells[at];
                if (cell == 0 || used[at]) continue;
                const auto& tile = *tiles[cell - 1];
                auto collider = tile_collider(tile);
                if (!collider) continue;
                const auto area = tile_movement_area(tile);

                // Partial bounds leave gaps between cells, so they stay apart.
                const bool whole = tile.data().collision.bounds == core::RectI{} ||
                                   tile.data().collision.bounds ==
                                       core::RectI{0, 0, data.tile_size.x, data.tile_size.y};
                const auto same = [&](std::size_t column, std::size_t row) {
                    const std::size_t other = row * width + column;
                    return layer.cells[other] == cell && !used[other];
                };
                std::size_t columns = 1;
                std::size_t rows = 1;
                if (whole) {
                    while (x + columns < width && same(x + columns, y)) ++columns;
                    const auto full_row = [&](std::size_t row) {
                        for (std::size_t column = x; column < x + columns; ++column) {
                            if (!same(column, row)) return false;
                        }
                        return true;
                    };
                    while (y + rows < height && full_row(y + rows)) ++rows;
                }
                for (std::size_t row = y; row < y + rows; ++row) {
                    for (std::size_t column = x; column < x + columns; ++column) {
                        used[row * width + column] = true;
                    }
                }
                collider->bounds.maximum.x += static_cast<float>((columns - 1) *
                    static_cast<std::size_t>(data.tile_size.x));
                collider->bounds.maximum.y += static_cast<float>((rows - 1) *
                    static_cast<std::size_t>(data.tile_size.y));
                collider->fixed = true;

                const auto id = entities_.create({"tile", tile.id()});
                created.push_back(id);
                TransformComponent transform;
                transform.position = {
                    static_cast<float>(origin.x) +
                        static_cast<float>(x * static_cast<std::size_t>(data.tile_size.x)),
                    static_cast<float>(origin.y) +
                        static_cast<float>(y * static_cast<std::size_t>(data.tile_size.y))};
                const auto placed = components_.attach<TransformComponent>(id, transform);
                if (!placed) {
                    discard();
                    return core::Result<void>::failure(placed.error());
                }
                const auto attached = components_.attach<ColliderComponent>(id, *collider);
                if (!attached) {
                    discard();
                    return core::Result<void>::failure(attached.error());
                }
                if (area) {
                    const auto marked = components_.attach<MovementAreaComponent>(id, *area);
                    if (!marked) {
                        discard();
                        return core::Result<void>::failure(marked.error());
                    }
                }
            }
        }
    }

    std::vector<std::size_t> order(data.layers.size());
    std::iota(order.begin(), order.end(), std::size_t{});
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        return data.layers[a].depth < data.layers[b].depth;
    });

    std::vector<std::vector<std::size_t>> used_tiles;
    for (const auto& layer : data.layers) {
        std::vector<bool> present(tiles.size());
        for (const auto cell : layer.cells) {
            if (cell != 0) present[cell - 1] = true;
        }
        auto& list = used_tiles.emplace_back();
        for (std::size_t tile = 0; tile < present.size(); ++tile) {
            if (present[tile]) list.push_back(tile);
        }
    }

    unload();
    used_ = std::move(used_tiles);
    definition_ = std::move(definition);
    origin_ = origin;
    tiles_ = std::move(tiles);
    order_ = std::move(order);
    colliders_ = std::move(created);
    return core::Result<void>::success();
}

void Map::unload() noexcept {
    if (!definition_) return;
    // An entity the game already destroyed is not an error.
    for (const auto id : colliders_) (void)entities_.destroy(id);
    for (const auto id : entities_.ids()) {
        if (components_.find<MovementComponent>(id)) {
            (void)movement_.remove_effect(id, tile_effect_source);
        }
    }
    colliders_.clear();
    order_.clear();
    used_.clear();
    tiles_.clear();
    definition_.reset();
}

const core::TileDefinition* Map::tile_at(const core::MapLayer& layer,
                                         core::Vec2f point) const noexcept {
    const core::MapData& data = definition_->data();
    const float column = std::floor((point.x - static_cast<float>(origin_.x)) / static_cast<float>(data.tile_size.x));
    const float row = std::floor((point.y - static_cast<float>(origin_.y)) / static_cast<float>(data.tile_size.y));
    // Written so that NaN is outside.
    if (!(column >= 0.0F && column < static_cast<float>(data.size.x) && row >= 0.0F &&
          row < static_cast<float>(data.size.y))) {
        return nullptr;
    }
    const auto cell = layer.cells[static_cast<std::size_t>(row) *
                                      static_cast<std::size_t>(data.size.x) +
                                  static_cast<std::size_t>(column)];
    return cell == 0 ? nullptr : tiles_[cell - 1].get();
}

void Map::apply_tile_effects() {
    if (!definition_) return;
    const bool side = movement_.perspective() == MovementPerspective::side_view;
    for (const auto id : entities_.ids()) {
        const Entity* entity = entities_.find(id);
        if (!entity || !entity->active || entity->destroy_requested) continue;
        const auto* transform = components_.find<TransformComponent>(id);
        const auto* mover = components_.find<MovementComponent>(id);
        if (!transform || !mover) continue;

        std::optional<MovementEffect> effect;
        // A mover in the air stands on nothing.
        if (mover->mode != MovementMode::jumping && mover->mode != MovementMode::falling) {
            core::Vec2f point = transform->position;
            if (const auto* collider = components_.find<ColliderComponent>(id)) {
                const auto& box = collider->bounds;
                point = point + (box.minimum + box.maximum) * 0.5F;
                // Side view ground is under the feet.
                if (side && (mover->mode == MovementMode::walking ||
                             mover->mode == MovementMode::running)) {
                    point.y = transform->position.y + box.maximum.y + 0.03125F;
                }
            }
            for (auto it = order_.rbegin(); it != order_.rend() && !effect; ++it) {
                const auto& layer = definition_->data().layers[*it];
                if (!layer.collision) continue;
                if (const auto* tile = tile_at(layer, point)) effect = tile_movement_effect(*tile);
            }
        }
        // Neither can fail: the mover exists and tile data is validated.
        if (effect) {
            (void)movement_.apply_effect(id, std::move(*effect));
        } else {
            (void)movement_.remove_effect(id, tile_effect_source);
        }
    }
}

core::Result<std::size_t> Map::draw(PixelArtRenderer& renderer, core::RectI view,
                                    const TileImageSource& images) const {
    using Count = core::Result<std::size_t>;
    if (!definition_ || view.width <= 0 || view.height <= 0) return Count::success(0);
    const core::MapData& data = definition_->data();

    // The view relative to the map, wide enough for any origin.
    const std::int64_t view_x = std::int64_t{view.x} - origin_.x;
    const std::int64_t view_y = std::int64_t{view.y} - origin_.y;

    // One command per tile, placed as if its cell were at the origin.
    std::vector<std::optional<std::optional<SpriteDrawCommand>>> commands(tiles_.size());
    std::size_t queued = 0;
    for (const auto index : order_) {
        const auto& layer = data.layers[index];
        if (!layer.visible) continue;
        // Resolve the layer's tiles first: their sprites may overhang cells.
        std::int64_t left = 0;
        std::int64_t top = 0;
        std::int64_t right = data.tile_size.x;
        std::int64_t bottom = data.tile_size.y;
        for (const auto used : used_[index]) {
            if (commands[used]) continue;
            auto& command = commands[used].emplace();
            const auto& tile = *tiles_[used];
            if (!tile.data().visual.visible) continue;
            if (!images) {
                return Count::failure({core::ErrorCategory::invalid_argument,
                                       "map.no_image_source", "No tile image source."});
            }
            const auto image = images(tile);
            if (!image) return Count::failure(image.error());
            if (!image.value().sprite) continue;
            auto made = make_sprite_command(*image.value().sprite, image.value().texture, {},
                                            static_cast<int>(layer.depth));
            if (!made) return Count::failure(made.error());
            command = made.value();
            command->tint = tile.data().visual.tint;
        }
        for (const auto used : used_[index]) {
            if (!*commands[used]) continue;
            const auto& box = (*commands[used])->destination;
            left = std::min<std::int64_t>(left, box.x);
            top = std::min<std::int64_t>(top, box.y);
            right = std::max<std::int64_t>(right, std::int64_t{box.x} + box.width);
            bottom = std::max<std::int64_t>(bottom, std::int64_t{box.y} + box.height);
        }

        const std::int64_t tile_width = data.tile_size.x;
        const std::int64_t tile_height = data.tile_size.y;
        const auto first_column = std::max<std::int64_t>(
            0, floor_divide(view_x - right, tile_width) + 1);
        const auto first_row = std::max<std::int64_t>(
            0, floor_divide(view_y - bottom, tile_height) + 1);
        const auto last_column = std::min<std::int64_t>(
            data.size.x - 1,
            floor_divide(view_x + view.width - left - 1, tile_width));
        const auto last_row = std::min<std::int64_t>(
            data.size.y - 1,
            floor_divide(view_y + view.height - top - 1, tile_height));

        for (auto row = first_row; row <= last_row; ++row) {
            for (auto column = first_column; column <= last_column; ++column) {
                const auto cell = layer.cells[static_cast<std::size_t>(row * data.size.x + column)];
                if (cell == 0 || !*commands[cell - 1]) continue;
                SpriteDrawCommand command = **commands[cell - 1];
                const std::int64_t x = command.destination.x + column * tile_width - view_x;
                const std::int64_t y = command.destination.y + row * tile_height - view_y;
                // A small sprite can miss the view even when its cell is near.
                if (x >= view.width || y >= view.height ||
                    x + command.destination.width <= 0 || y + command.destination.height <= 0) {
                    continue;
                }
                command.destination.x = static_cast<std::int32_t>(x);
                command.destination.y = static_cast<std::int32_t>(y);
                if (const auto drawn = renderer.draw_sprite(command); !drawn) {
                    return Count::failure(drawn.error());
                }
                ++queued;
            }
        }
    }
    return Count::success(queued);
}

} // namespace retroforge::engine
