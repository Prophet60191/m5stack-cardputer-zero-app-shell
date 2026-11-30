/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "application_config.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <cerrno>
#include <cstdlib>
#include <cstdint>
#include <sstream>
#include <stdexcept>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <random>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#include <vector>

namespace app {
namespace {

constexpr std::size_t max_config_bytes = 1024 * 1024;
void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
#ifdef _WIN32
std::string read_existing_config(const std::string& path) {
    std::error_code error;
    const auto status = std::filesystem::symlink_status(path, error);
    if (error == std::errc::no_such_file_or_directory || (!error && status.type() == std::filesystem::file_type::not_found)) return {};
    require(!error && std::filesystem::is_regular_file(status), "preferences must be a regular file");
    std::ifstream input(std::filesystem::path(path), std::ios::binary);
    require(input.good(), "could not read existing preferences");
    std::string content; char buffer[8192];
    while (input.read(buffer, sizeof(buffer)) || input.gcount()) {
        const auto count = static_cast<std::size_t>(input.gcount());
        require(count <= max_config_bytes - content.size(), "preferences exceed 1 MiB");
        content.append(buffer, count);
    }
    require(input.eof() && !input.bad(), "failed while reading preferences");
    return content;
}
void replace_config(const std::filesystem::path& path, const std::string& content) {
    require(content.size() <= max_config_bytes, "preferences exceed 1 MiB");
    struct Handle {
        HANDLE value = INVALID_HANDLE_VALUE;
        ~Handle() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
    } output;
    std::wstring temporary; std::random_device random;
    for (unsigned attempt = 0; attempt < 32; ++attempt) {
        temporary = path.wstring() + L".tmp." + std::to_wstring(random()) + L"-" + std::to_wstring(random());
        output.value = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                  FILE_ATTRIBUTE_NORMAL, nullptr);
        if (output.value != INVALID_HANDLE_VALUE) break;
        require(GetLastError() == ERROR_FILE_EXISTS, "could not create temporary preferences");
    }
    require(output.value != INVALID_HANDLE_VALUE, "could not create unique temporary preferences");
    try {
        std::size_t offset = 0;
        while (offset < content.size()) {
            DWORD count = 0;
            require(WriteFile(output.value, content.data() + offset,
                              static_cast<DWORD>(content.size() - offset), &count, nullptr) && count,
                    "failed while writing temporary preferences");
            offset += count;
        }
        require(FlushFileBuffers(output.value), "could not sync preferences");
        const auto handle = output.value; output.value = INVALID_HANDLE_VALUE;
        require(CloseHandle(handle), "could not close preferences");
        require(MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH),
                "could not replace preferences");
    } catch (...) {
        if (output.value != INVALID_HANDLE_VALUE) { CloseHandle(output.value); output.value = INVALID_HANDLE_VALUE; }
        DeleteFileW(temporary.c_str());
        throw;
    }
}
#else
struct Descriptor {
    int fd;
    explicit Descriptor(int value) : fd(value) {}
    ~Descriptor() { if (fd >= 0) close(fd); }
    Descriptor(const Descriptor&) = delete;
    Descriptor& operator=(const Descriptor&) = delete;
};
std::string read_existing_config(const std::string& path) {
    Descriptor input(open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NONBLOCK | O_NOFOLLOW));
    if (input.fd < 0 && errno == ENOENT) return {};
    require(input.fd >= 0, "could not read existing preferences");
    struct stat info{};
    require(fstat(input.fd, &info) == 0 && S_ISREG(info.st_mode) && info.st_size >= 0,
            "preferences must be a regular file");
    require(static_cast<uintmax_t>(info.st_size) <= max_config_bytes, "preferences exceed 1 MiB");
    std::string content;
    char buffer[8192];
    for (;;) {
        const auto count = read(input.fd, buffer, sizeof(buffer));
        if (count < 0 && errno == EINTR) continue;
        require(count >= 0, "failed while reading preferences");
        if (!count) return content;
        require(static_cast<std::size_t>(count) <= max_config_bytes - content.size(), "preferences exceed 1 MiB");
        content.append(buffer, static_cast<std::size_t>(count));
    }
}
void replace_config(const std::filesystem::path& path, const std::string& content) {
    require(content.size() <= max_config_bytes, "preferences exceed 1 MiB");
    const auto parent = path.has_parent_path() ? path.parent_path() : std::filesystem::path(".");
    Descriptor directory(open(parent.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC));
    require(directory.fd >= 0, "could not open preferences directory");
    std::string pattern = path.string() + ".tmp.XXXXXX";
    std::vector<char> temporary(pattern.begin(), pattern.end()); temporary.push_back(0);
    Descriptor output(mkstemp(temporary.data()));
    require(output.fd >= 0, "could not create temporary preferences");
    try {
        require(fcntl(output.fd, F_SETFD, FD_CLOEXEC) == 0 && fchmod(output.fd, 0600) == 0,
                "could not protect temporary preferences");
        std::size_t offset = 0;
        while (offset < content.size()) {
            const auto count = write(output.fd, content.data() + offset, content.size() - offset);
            if (count < 0 && errno == EINTR) continue;
            require(count > 0, "failed while writing temporary preferences");
            offset += static_cast<std::size_t>(count);
        }
        require(fsync(output.fd) == 0, "could not sync preferences");
        const int fd = output.fd; output.fd = -1;
        require(close(fd) == 0, "could not close preferences");
        require(rename(temporary.data(), path.c_str()) == 0, "could not replace preferences");
        require(fsync(directory.fd) == 0, "could not sync preferences directory");
    } catch (...) {
        unlink(temporary.data());
        throw;
    }
}
#endif

std::string trim(std::string value) {
    const auto is_not_space = [](unsigned char character) {
        return !std::isspace(character);
    };

    value.erase(value.begin(), std::find_if(value.begin(), value.end(), is_not_space));
    value.erase(std::find_if(value.rbegin(), value.rend(), is_not_space).base(), value.end());
    return value;
}

std::string lowercase(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char character) {
        return static_cast<char>(std::tolower(character));
    });
    return value;
}

bool parse_bool(const std::string& value, bool& result) {
    const auto normalized = lowercase(trim(value));
    if (normalized == "yes" || normalized == "true" || normalized == "1") {
        result = true;
        return true;
    }
    if (normalized == "no" || normalized == "false" || normalized == "0") {
        result = false;
        return true;
    }
    return false;
}

bool is_section(const std::string& line, const std::string& expected) {
    const auto normalized = trim(line);
    return normalized.size() >= 2 && normalized.front() == '[' && normalized.back() == ']' &&
           lowercase(trim(normalized.substr(1, normalized.size() - 2))) == expected;
}

bool is_key(const std::string& line, const std::string& expected) {
    const auto separator = line.find('=');
    return separator != std::string::npos &&
           lowercase(trim(line.substr(0, separator))) == expected;
}

} // namespace

bool load_application_config(const std::string& path,
                             ApplicationConfig& config,
                             std::string& error) {
    error.clear();
    std::ifstream input(path);
    if (!input) {
        error = "could not open file";
        return false;
    }

    std::string section;
    std::string line;
    std::size_t line_number = 0;
    while (std::getline(input, line)) {
        ++line_number;
        line = trim(line);
        if (line.empty() || line.front() == '#' || line.front() == ';') {
            continue;
        }

        if (line.front() == '[' && line.back() == ']') {
            section = lowercase(trim(line.substr(1, line.size() - 2)));
            continue;
        }

        const auto separator = line.find('=');
        if (separator == std::string::npos) {
            continue;
        }

        const auto key = lowercase(trim(line.substr(0, separator)));
        if (section == "application" && key == "dark_mode") {
            if (!parse_bool(line.substr(separator + 1), config.dark_mode)) {
                error = "invalid dark_mode value at line " + std::to_string(line_number);
                return false;
            }
        }
    }

    return true;
}

bool save_application_config(const std::string& path,
                             const ApplicationConfig& config,
                             std::string& error) {
    error.clear();

    const std::filesystem::path config_path(path);
    const auto parent = config_path.parent_path();
    if (!parent.empty()) {
        std::error_code filesystem_error;
        std::filesystem::create_directories(parent, filesystem_error);
        if (filesystem_error) {
            error = "could not create parent directory: " + filesystem_error.message();
            return false;
        }
    }

    std::vector<std::string> lines;
    std::string existing;
    try { existing = read_existing_config(path); }
    catch (const std::exception& failure) { error = failure.what(); return false; }
    std::istringstream input(existing);
    std::string line;
    while (std::getline(input, line)) {
        lines.push_back(line);
    }

    std::vector<std::string> updated;
    bool in_application_section = false;
    bool found_application_section = false;
    bool wrote_dark_mode = false;
    const std::string dark_mode_line = config.dark_mode ? "dark_mode=yes" : "dark_mode=no";

    for (const auto& current_line : lines) {
        const auto normalized = trim(current_line);
        const bool section_header = normalized.size() >= 2 && normalized.front() == '[' &&
                                    normalized.back() == ']';
        if (section_header) {
            if (in_application_section && !wrote_dark_mode) {
                updated.push_back(dark_mode_line);
                wrote_dark_mode = true;
            }
            in_application_section = is_section(current_line, "application");
            found_application_section = found_application_section || in_application_section;
        }

        if (in_application_section && is_key(current_line, "dark_mode")) {
            if (!wrote_dark_mode) {
                updated.push_back(dark_mode_line);
                wrote_dark_mode = true;
            }
            continue;
        }
        updated.push_back(current_line);
    }

    if (!wrote_dark_mode) {
        if (!updated.empty() && !updated.back().empty()) {
            updated.emplace_back();
        }
        if (!found_application_section) {
            updated.emplace_back("[application]");
        }
        updated.push_back(dark_mode_line);
    }

    std::string content;
    for (const auto& updated_line : updated) {
        content += updated_line + '\n';
    }
    try { replace_config(config_path, content); }
    catch (const std::exception& failure) { error = failure.what(); return false; }

    return true;
}

bool DarkModePersistence::flush(std::string& error) {
    error.clear();
    if (!pending()) return true;
    ApplicationConfig config;
    config.dark_mode = requested_;
    if (!save_application_config(path_, config, error)) return false;
    saved_ = requested_;
    return true;
}

} // namespace app
