#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <retroforge/core/result.hpp>

namespace retroforge::core {

class FileSystem {
public:
    [[nodiscard]] static Result<std::string> read_text_file(const std::filesystem::path& path);
    [[nodiscard]] static Result<void> write_text_file(
        const std::filesystem::path& path, std::string_view contents);
    [[nodiscard]] static Result<void> atomic_write_text_file(
        const std::filesystem::path& path, std::string_view contents);

    [[nodiscard]] static Result<void> create_directories(const std::filesystem::path& path);
    [[nodiscard]] static Result<std::vector<std::filesystem::path>> enumerate_directory(
        const std::filesystem::path& path, bool recursive = false);

    [[nodiscard]] static std::string file_extension(const std::filesystem::path& path);
    [[nodiscard]] static Result<std::filesystem::path> resolve_relative_path(
        const std::filesystem::path& base_directory,
        const std::filesystem::path& relative_path);
    [[nodiscard]] static Result<std::filesystem::path> resolve_project_path(
        const std::filesystem::path& project_root,
        const std::filesystem::path& resource_path);
};

} // namespace retroforge::core
