/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <string>
#include <utility>

namespace app {

struct ApplicationConfig {
    bool dark_mode = false;
};

bool load_application_config(const std::string& path,
                             ApplicationConfig& config,
                             std::string& error);
bool save_application_config(const std::string& path,
                             const ApplicationConfig& config,
                             std::string& error);

// A failed save remains pending; retry without pretending the disk changed.
class DarkModePersistence {
public:
    DarkModePersistence(std::string path, bool initial)
        : path_(std::move(path)), saved_(initial), requested_(initial) {}
    void request(bool value) { requested_ = value; }
    bool pending() const { return !path_.empty() && requested_ != saved_; }
    bool flush(std::string& error);
private:
    std::string path_;
    bool saved_, requested_;
};

} // namespace app
