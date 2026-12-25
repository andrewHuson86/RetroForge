#include <retroforge/engine/collision.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace retroforge::engine {
namespace {

[[nodiscard]] bool usable(const core::BoundingBox& box) noexcept {
    return std::isfinite(box.minimum.x) && std::isfinite(box.minimum.y) &&
           std::isfinite(box.maximum.x) && std::isfinite(box.maximum.y) &&
           box.minimum.x < box.maximum.x && box.minimum.y < box.maximum.y;
}

[[nodiscard]] bool filtered_in(const ColliderComponent& a, const ColliderComponent& b) noexcept {
    return (a.layer & b.mask) != 0 && (b.layer & a.mask) != 0;
}

// Narrows [enter, exit] to the times at which the two intervals overlap.
[[nodiscard]] bool clip(double minimum, double maximum, double other_minimum,
                        double other_maximum, double delta, double& enter,
                        double& exit) noexcept {
    if (delta == 0.0) return minimum < other_maximum && maximum > other_minimum;
    double first = (other_minimum - maximum) / delta;
    double last = (other_maximum - minimum) / delta;
    if (first > last) std::swap(first, last);
    enter = std::max(enter, first);
    exit = std::min(exit, last);
    return true;
}

} // namespace

std::optional<CollisionSystem::Body> CollisionSystem::body(core::EntityId id) const noexcept {
    const Entity* entity = entities_.find(id);
    if (!entity || !entity->active || entity->destroy_requested) return std::nullopt;
    const auto* transform = components_.find<TransformComponent>(id);
    const auto* collider = components_.find<ColliderComponent>(id);
    if (!transform || !collider) return std::nullopt;
    const core::BoundingBox box{collider->bounds.minimum + transform->position,
                                collider->bounds.maximum + transform->position};
    if (!usable(box)) return std::nullopt;
    return Body{id, box, collider};
}

std::vector<CollisionSystem::Body> CollisionSystem::bodies() const {
    std::vector<Body> result;
    for (const auto id : entities_.ids()) {
        if (const auto found = body(id)) result.push_back(*found);
    }
    return result;
}

std::vector<CollisionEvent> CollisionSystem::update() {
    const auto all = bodies();
    Pairs current;
    for (std::size_t i = 0; i < all.size(); ++i) {
        for (std::size_t j = i + 1; j < all.size(); ++j) {
            const auto& a = all[i];
            const auto& b = all[j];
            if (a.collider->fixed && b.collider->fixed) continue;
            if (!filtered_in(*a.collider, *b.collider) || !a.box.intersects(b.box)) continue;
            const auto kind = a.collider->solid && b.collider->solid ? CollisionKind::solid
                                                                     : CollisionKind::trigger;
            current.emplace(std::pair{a.id.value, b.id.value}, kind);
        }
    }

    std::vector<CollisionEvent> events;
    const auto add = [&](CollisionPhase phase, const Pairs::value_type& pair) {
        events.push_back({phase, pair.second, core::EntityId{pair.first.first},
                          core::EntityId{pair.first.second}});
    };
    // Both maps are ordered by pair, so merge them.
    auto old = previous_.cbegin();
    auto now = current.cbegin();
    while (old != previous_.cend() || now != current.cend()) {
        if (now == current.cend() || (old != previous_.cend() && old->first < now->first)) {
            add(CollisionPhase::ended, *old++);
        } else if (old == previous_.cend() || now->first < old->first) {
            add(CollisionPhase::began, *now++);
        } else {
            if (old->second == now->second) {
                add(CollisionPhase::stayed, *now);
            } else {
                add(CollisionPhase::ended, *old);
                add(CollisionPhase::began, *now);
            }
            ++old;
            ++now;
        }
    }
    previous_ = std::move(current);
    return events;
}

std::vector<core::EntityId> CollisionSystem::query_box(const core::BoundingBox& area,
                                                       std::uint32_t mask) const {
    std::vector<core::EntityId> result;
    if (!usable(area)) return result;
    for (const auto& candidate : bodies()) {
        if ((candidate.collider->layer & mask) != 0 && area.intersects(candidate.box)) {
            result.push_back(candidate.id);
        }
    }
    return result;
}

std::vector<core::EntityId> CollisionSystem::query_point(core::Vec2f point,
                                                         std::uint32_t mask) const {
    std::vector<core::EntityId> result;
    for (const auto& candidate : bodies()) {
        const auto& box = candidate.box;
        if ((candidate.collider->layer & mask) != 0 && point.x > box.minimum.x &&
            point.x < box.maximum.x && point.y > box.minimum.y && point.y < box.maximum.y) {
            result.push_back(candidate.id);
        }
    }
    return result;
}

std::vector<SweepHit> CollisionSystem::sweep(core::EntityId entity,
                                             core::Vec2f displacement) const {
    std::vector<SweepHit> hits;
    const auto moving = body(entity);
    if (!moving || !std::isfinite(displacement.x) || !std::isfinite(displacement.y)) return hits;
    const auto& box = moving->box;
    for (const auto& other : bodies()) {
        if (other.id == entity || !filtered_in(*moving->collider, *other.collider)) continue;
        double enter = -std::numeric_limits<double>::infinity();
        double exit = std::numeric_limits<double>::infinity();
        if (!clip(box.minimum.x, box.maximum.x, other.box.minimum.x, other.box.maximum.x,
                  displacement.x, enter, exit) ||
            !clip(box.minimum.y, box.maximum.y, other.box.minimum.y, other.box.maximum.y,
                  displacement.y, enter, exit)) {
            continue;
        }
        if (enter >= exit || exit <= 0.0 || enter >= 1.0) continue;
        hits.push_back({other.id,
                        moving->collider->solid && other.collider->solid ? CollisionKind::solid
                                                                         : CollisionKind::trigger,
                        // A time just below 1 must not round up to it.
                        std::min(static_cast<float>(std::max(enter, 0.0)),
                                 std::nextafter(1.0F, 0.0F))});
    }
    // Stable: equal times stay in ID order.
    std::stable_sort(hits.begin(), hits.end(),
                     [](const SweepHit& a, const SweepHit& b) { return a.time < b.time; });
    return hits;
}

} // namespace retroforge::engine
