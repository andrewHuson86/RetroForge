#include <retroforge/core/filesystem.hpp>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>
#ifdef _WIN32
#include <cwctype>
#endif

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <retroforge/core/identifiers.hpp>

namespace retroforge::core {
namespace {

Error make_error(ErrorCategory category, std::string code, std::string message) {
    return {category, std::move(code), std::move(message)};
}

Error filesystem_error(const std::error_code& ec, const std::filesystem::path& path,
                       std::string operation) {
    ErrorCategory category = ErrorCategory::io;
    if (ec == std::errc::no_such_file_or_directory) category = ErrorCategory::not_found;
    else if (ec == std::errc::permission_denied) category = ErrorCategory::permission_denied;
    else if (ec == std::errc::file_exists) category = ErrorCategory::already_exists;
    return make_error(category, "filesystem_error",
        operation + " '" + path.string() + "': " + ec.message());
}

bool path_has_prefix(const std::filesystem::path& root,
                     const std::filesystem::path& candidate) {
    auto root_it = root.begin();
    auto candidate_it = candidate.begin();
    for (; root_it != root.end(); ++root_it, ++candidate_it) {
        if (candidate_it == candidate.end()) return false;
#ifdef _WIN32
        auto a = root_it->wstring();
        auto b = candidate_it->wstring();
        std::transform(a.begin(), a.end(), a.begin(),
            [](wchar_t ch) { return static_cast<wchar_t>(std::towlower(ch)); });
        std::transform(b.begin(), b.end(), b.begin(),
            [](wchar_t ch) { return static_cast<wchar_t>(std::towlower(ch)); });
        if (a != b) return false;
#else
        if (*root_it != *candidate_it) return false;
#endif
    }
    return true;
}

Result<std::filesystem::path> canonical_path(const std::filesystem::path& path) {
    std::error_code ec;
    auto result = std::filesystem::weakly_canonical(path, ec);
    if (ec) return Result<std::filesystem::path>::failure(
        filesystem_error(ec, path, "Unable to resolve path"));
    return Result<std::filesystem::path>::success(std::move(result));
}

} // namespace

Result<std::string> FileSystem::read_text_file(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) {
        std::error_code ec;
        const auto status = std::filesystem::status(path, ec);
        if (ec) return Result<std::string>::failure(filesystem_error(ec, path, "Unable to open"));
        if (!std::filesystem::exists(status))
            return Result<std::string>::failure(make_error(
                ErrorCategory::not_found, "file_not_found", "File does not exist: " + path.string()));
        return Result<std::string>::failure(make_error(
            ErrorCategory::io, "file_open_failed", "Unable to open file: " + path.string()));
    }
    std::string contents{std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}};
    if (stream.bad()) return Result<std::string>::failure(make_error(
        ErrorCategory::io, "file_read_failed", "Unable to read file: " + path.string()));
    return Result<std::string>::success(std::move(contents));
}

Result<void> FileSystem::write_text_file(
    const std::filesystem::path& path, std::string_view contents) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream) return Result<void>::failure(make_error(
        ErrorCategory::io, "file_open_failed", "Unable to open file for writing: " + path.string()));
    stream.write(contents.data(), static_cast<std::streamsize>(contents.size()));
    stream.flush();
    if (!stream) return Result<void>::failure(make_error(
        ErrorCategory::io, "file_write_failed", "Unable to write file: " + path.string()));
    return Result<void>::success();
}

Result<void> FileSystem::atomic_write_text_file(
    const std::filesystem::path& path, std::string_view contents) {
    static std::atomic<unsigned long long> sequence{0};
    const auto id = AssetId::generate();
    if (!id) return Result<void>::failure(id.error());

    const auto parent = path.has_parent_path() ? path.parent_path() : std::filesystem::current_path();
    const auto temporary = parent / (path.filename().string() + ".tmp-" +
        id.value().to_string() + "-" + std::to_string(sequence.fetch_add(1)));

    auto written = write_text_file(temporary, contents);
    if (!written) return written;

#ifdef _WIN32
    const auto source = temporary.wstring();
    const auto destination = path.wstring();
    if (!MoveFileExW(source.c_str(), destination.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        const auto code = std::error_code(static_cast<int>(GetLastError()), std::system_category());
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        return Result<void>::failure(filesystem_error(code, path, "Unable to atomically replace"));
    }
#else
    std::error_code ec;
    std::filesystem::rename(temporary, path, ec);
    if (ec) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        return Result<void>::failure(filesystem_error(ec, path, "Unable to atomically replace"));
    }
#endif
    return Result<void>::success();
}

Result<void> FileSystem::create_directories(const std::filesystem::path& path) {
    std::error_code ec;
    std::filesystem::create_directories(path, ec);
    if (ec) return Result<void>::failure(filesystem_error(ec, path, "Unable to create directories"));
    if (!std::filesystem::is_directory(path, ec) || ec)
        return Result<void>::failure(make_error(
            ErrorCategory::already_exists, "not_a_directory", "Path exists but is not a directory: " + path.string()));
    return Result<void>::success();
}

Result<std::vector<std::filesystem::path>> FileSystem::enumerate_directory(
    const std::filesystem::path& path, bool recursive) {
    std::error_code ec;
    if (!std::filesystem::is_directory(path, ec) || ec) {
        if (ec) return Result<std::vector<std::filesystem::path>>::failure(
            filesystem_error(ec, path, "Unable to inspect directory"));
        return Result<std::vector<std::filesystem::path>>::failure(make_error(
            ErrorCategory::not_found, "directory_not_found", "Directory does not exist: " + path.string()));
    }

    std::vector<std::filesystem::path> entries;
    if (recursive) {
        std::filesystem::recursive_directory_iterator it(path, ec), end;
        for (; it != end && !ec; it.increment(ec)) entries.push_back(it->path());
    } else {
        std::filesystem::directory_iterator it(path, ec), end;
        for (; it != end && !ec; it.increment(ec)) entries.push_back(it->path());
    }
    if (ec) return Result<std::vector<std::filesystem::path>>::failure(
        filesystem_error(ec, path, "Unable to enumerate directory"));
    std::sort(entries.begin(), entries.end());
    return Result<std::vector<std::filesystem::path>>::success(std::move(entries));
}

std::string FileSystem::file_extension(const std::filesystem::path& path) {
    auto extension = path.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
        [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return extension;
}

Result<std::filesystem::path> FileSystem::resolve_relative_path(
    const std::filesystem::path& base_directory,
    const std::filesystem::path& relative_path) {
    if (relative_path.empty() || relative_path.is_absolute() || relative_path.has_root_name())
        return Result<std::filesystem::path>::failure(make_error(
            ErrorCategory::invalid_argument, "invalid_relative_path",
            "Expected a non-empty relative path."));
    return canonical_path(base_directory / relative_path);
}

Result<std::filesystem::path> FileSystem::resolve_project_path(
    const std::filesystem::path& project_root,
    const std::filesystem::path& resource_path) {
    if (resource_path.empty() || resource_path.is_absolute() || resource_path.has_root_name())
        return Result<std::filesystem::path>::failure(make_error(
            ErrorCategory::invalid_argument, "invalid_resource_path",
            "Resource paths must be non-empty and relative to the project root."));

    std::error_code root_ec;
    if (!std::filesystem::is_directory(project_root, root_ec) || root_ec) {
        if (root_ec) return Result<std::filesystem::path>::failure(
            filesystem_error(root_ec, project_root, "Unable to inspect project root"));
        return Result<std::filesystem::path>::failure(make_error(
            ErrorCategory::not_found, "project_root_not_found",
            "Project root is not an existing directory: " + project_root.string()));
    }

    auto root = canonical_path(project_root);
    if (!root) return root;
    auto candidate = canonical_path(root.value() / resource_path);
    if (!candidate) return candidate;
    if (!path_has_prefix(root.value(), candidate.value()))
        return Result<std::filesystem::path>::failure(make_error(
            ErrorCategory::permission_denied, "resource_path_escape",
            "Resource path resolves outside the project root: " + resource_path.string()));
    return candidate;
}

} // namespace retroforge::core
