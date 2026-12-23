#include <retroforge/core/enums.hpp>
#include <retroforge/core/identifiers.hpp>
#include <retroforge/core/logging.hpp>
#include <retroforge/core/math.hpp>
#include <retroforge/core/result.hpp>

#include <string>
#include <unordered_set>

#include <catch2/catch_test_macros.hpp>

using namespace retroforge::core;

TEST_CASE("Asset IDs generate, format, parse, and hash", "[core][identifiers]") {
    const auto generated = AssetId::generate();
    REQUIRE(generated);
    REQUIRE_FALSE(generated.value().is_null());

    const auto text = generated.value().to_string();
    REQUIRE(text.size() == 36);

    const auto parsed = AssetId::parse(text);
    REQUIRE(parsed);
    REQUIRE(parsed.value() == generated.value());

    const auto invalid = AssetId::parse("not-an-id");
    REQUIRE_FALSE(invalid);
    REQUIRE(invalid.error().category == ErrorCategory::invalid_argument);

    std::unordered_set<AssetId> ids;
    ids.insert(generated.value());
    REQUIRE(ids.contains(parsed.value()));
}

TEST_CASE("Strong entity and version identifiers compare and hash", "[core][identifiers]") {
    const EntityId first{42};
    const EntityId second{43};
    REQUIRE(first != second);
    REQUIRE(static_cast<bool>(first));

    const VersionId v1{1, 2, 3};
    const VersionId v2{1, 2, 4};
    REQUIRE(v1 < v2);

    std::unordered_set<EntityId> entities;
    entities.insert(first);
    REQUIRE(entities.contains(EntityId{42}));
}

TEST_CASE("Result represents success and failure", "[core][result]") {
    const auto success = Result<int>::success(17);
    REQUIRE(success);
    REQUIRE(success.value() == 17);

    const auto failure = Result<int>::failure(
        {ErrorCategory::not_found, "missing", "The requested item was not found."});
    REQUIRE_FALSE(failure);
    REQUIRE(failure.error().code == "missing");

    const auto void_success = Result<void>::success();
    REQUIRE(void_success);
    const auto void_failure = Result<void>::failure(
        {ErrorCategory::io, "write_failed", "Unable to write file."});
    REQUIRE_FALSE(void_failure);
    REQUIRE(void_failure.error().category == ErrorCategory::io);
}

TEST_CASE("Two-dimensional vectors support basic arithmetic", "[core][math]") {
    REQUIRE(Vec2i{2, 3} + Vec2i{4, 5} == Vec2i{6, 8});
    REQUIRE(Vec2i{7, 8} - Vec2i{2, 3} == Vec2i{5, 5});
    REQUIRE(Vec2i{2, 3} * 3 == Vec2i{6, 9});
    REQUIRE(Vec2f{1.0F, 2.0F} * 2.0F == Vec2f{2.0F, 4.0F});
}

TEST_CASE("Rectangles and bounding boxes detect positive-area intersections", "[core][math]") {
    REQUIRE(RectI{0, 0, 10, 10}.intersects(RectI{5, 5, 10, 10}));
    REQUIRE_FALSE(RectI{0, 0, 10, 10}.intersects(RectI{10, 0, 2, 2}));
    REQUIRE_FALSE(RectF{0, 0, -1, 2}.is_valid());

    const BoundingBox first{{0.0F, 0.0F}, {4.0F, 4.0F}};
    const BoundingBox second{{3.0F, 3.0F}, {8.0F, 8.0F}};
    const BoundingBox touching{{4.0F, 0.0F}, {6.0F, 2.0F}};
    REQUIRE(first.intersects(second));
    REQUIRE_FALSE(first.intersects(touching));

    REQUIRE(Color{10, 20, 30} == Color{10, 20, 30, 255});
    REQUIRE(Axis::horizontal != Axis::vertical);
    REQUIRE(Direction2D::left != Direction2D::right);
    REQUIRE(AssetKind::sprite != AssetKind::map);
}
