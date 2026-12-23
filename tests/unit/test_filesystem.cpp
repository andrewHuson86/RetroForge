#include <retroforge/core/filesystem.hpp>

#include <chrono>
#include <filesystem>
#include <string>

#include <catch2/catch_test_macros.hpp>

using namespace retroforge::core;

namespace {
class TemporaryDirectory {
public:
    TemporaryDirectory() {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        path = std::filesystem::temp_directory_path() /
            ("retroforge-test-" + std::to_string(stamp));
        std::filesystem::create_directories(path);
    }
    ~TemporaryDirectory() {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }
    std::filesystem::path path;
};
}

TEST_CASE("Text files can be written and read", "[core][filesystem]") {
    TemporaryDirectory temp;
    const auto file = temp.path / "nested" / "sample.txt";
    REQUIRE(FileSystem::create_directories(file.parent_path()));
    REQUIRE(FileSystem::write_text_file(file, "RetroForge"));
    const auto contents = FileSystem::read_text_file(file);
    REQUIRE(contents);
    REQUIRE(contents.value() == "RetroForge");
}

TEST_CASE("Missing files return a not-found error", "[core][filesystem]") {
    TemporaryDirectory temp;
    const auto result = FileSystem::read_text_file(temp.path / "missing.txt");
    REQUIRE_FALSE(result);
    REQUIRE(result.error().category == ErrorCategory::not_found);
}

TEST_CASE("Atomic writes replace existing files", "[core][filesystem]") {
    TemporaryDirectory temp;
    const auto file = temp.path / "atomic.txt";
    REQUIRE(FileSystem::write_text_file(file, "old"));
    REQUIRE(FileSystem::atomic_write_text_file(file, "new"));
    const auto contents = FileSystem::read_text_file(file);
    REQUIRE(contents);
    REQUIRE(contents.value() == "new");
}

TEST_CASE("Directory enumeration is sorted and supports recursion", "[core][filesystem]") {
    TemporaryDirectory temp;
    REQUIRE(FileSystem::create_directories(temp.path / "sub"));
    REQUIRE(FileSystem::write_text_file(temp.path / "b.txt", "b"));
    REQUIRE(FileSystem::write_text_file(temp.path / "a.txt", "a"));
    REQUIRE(FileSystem::write_text_file(temp.path / "sub" / "c.txt", "c"));

    const auto direct = FileSystem::enumerate_directory(temp.path);
    REQUIRE(direct);
    REQUIRE(direct.value().size() == 3);
    REQUIRE(direct.value()[0].filename() == "a.txt");

    const auto recursive = FileSystem::enumerate_directory(temp.path, true);
    REQUIRE(recursive);
    REQUIRE(recursive.value().size() == 4);
}

TEST_CASE("Path helpers resolve relative paths and reject project escapes", "[core][filesystem]") {
    TemporaryDirectory temp;
    REQUIRE(FileSystem::create_directories(temp.path / "assets"));
    const auto resolved = FileSystem::resolve_relative_path(temp.path, "assets/sprite.png");
    REQUIRE(resolved);
    REQUIRE(resolved.value().filename() == "sprite.png");

    const auto inside = FileSystem::resolve_project_path(temp.path, "assets/sprite.png");
    REQUIRE(inside);
    REQUIRE(inside.value().parent_path().filename() == "assets");

    const auto traversal = FileSystem::resolve_project_path(temp.path, "../outside.txt");
    REQUIRE_FALSE(traversal);
    REQUIRE(traversal.error().category == ErrorCategory::permission_denied);

    const auto absolute = FileSystem::resolve_project_path(temp.path, temp.path / "absolute.txt");
    REQUIRE_FALSE(absolute);
}

TEST_CASE("File extension detection is case insensitive", "[core][filesystem]") {
    REQUIRE(FileSystem::file_extension("sprites/Hero.PNG") == ".png");
    REQUIRE(FileSystem::file_extension("README") == "");
}
