// SPDX-License-Identifier: MIT
#pragma once
#include "starter_ui.h"
#include "logger.h"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace starter {
// Watch mode only. The developer's local checkpoint is not app/device storage.
class SessionCheckpoint {
public:
    explicit SessionCheckpoint(Ui& ui) : ui_(ui) {
        const char* path = std::getenv("CP0_PREVIEW_SESSION");
        if (!path || !*path) return;
        path_ = path;
        std::error_code ec;
        const auto size = std::filesystem::file_size(path_, ec);
        if (!ec && size <= 4096) {
            std::ifstream input(path_, std::ios::binary);
            if (ui_.restore_preview(input)) LOG_INFO("Restored preview session");
        }
    }
    void save_if_changed() {
        if (path_.empty()) return;
        std::ostringstream snapshot;
        ui_.save_preview(snapshot);
        auto state = snapshot.str();
        if (state == saved_) return;
        auto temporary = path_;
        temporary += ".tmp";
        {
            std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
            file << state;
            file.close();
            if (!file) {
                if (saved_once_) LOG_WARN("Could not write preview session; last checkpoint kept");
                saved_once_ = false;
                return;
            }
        }
        std::error_code ec;
        std::filesystem::rename(temporary, path_, ec);
        if (!ec) {
            saved_ = std::move(state);
            saved_once_ = true;
        } else if (saved_once_) {
            LOG_WARN("Could not replace preview session; last checkpoint kept");
            saved_once_ = false;
        }
    }
private:
    Ui& ui_;
    std::filesystem::path path_;
    std::string saved_;
    bool saved_once_ = true;
};
} // namespace starter
