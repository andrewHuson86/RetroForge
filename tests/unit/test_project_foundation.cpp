#include <retroforge/core/version.hpp>
#include <retroforge/editor/framework_identity.hpp>
#include <retroforge/engine/identity.hpp>
#include <catch2/catch_test_macros.hpp>
TEST_CASE("The project exposes a semantic version", "[foundation]") { REQUIRE(retroforge::core::version() == "0.1.0"); }
TEST_CASE("The engine links against the shared core", "[foundation]") { REQUIRE(retroforge::engine::identity() == "RetroForge Engine"); }
TEST_CASE("The editor framework is a separate library", "[foundation]") { REQUIRE(retroforge::editor::framework_identity() == "RetroForge Editor Framework"); }
