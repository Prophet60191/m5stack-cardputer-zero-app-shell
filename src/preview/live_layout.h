// SPDX-License-Identifier: MIT
#pragma once
#include "starter_ui.h"
#include "logger.h"
#include <cstdio>
#include <cstdlib>
#include <dlfcn.h>
#include <fstream>
#include <string>

namespace starter {
// Called only on the LVGL thread, between event handling and rendering.
class LiveLayout {
public:
    explicit LiveLayout(Ui& ui) : ui_(ui), request_(std::getenv("CP0_PREVIEW_LAYOUT")) {}
    ~LiveLayout() {
        if (handle_) dlclose(handle_);
    }
    LiveLayout(const LiveLayout&) = delete;
    LiveLayout& operator=(const LiveLayout&) = delete;

    void poll() {
        if (!request_) return;
        const auto tick = lv_tick_get();
        if (tick - last_poll_ < 250) return;
        last_poll_ = tick;
        std::string path;
        if (!std::getline(std::ifstream(request_), path) || path.empty() || path == attempted_) return;
        attempted_ = path;
        auto* next = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
        if (!next) {
            LOG_WARN("preview layout kept unchanged: {}", dlerror());
            return;
        }
        using Load = Ui::Renderer (*)();
        const auto load = reinterpret_cast<Load>(dlsym(next, "cp0_preview_layout_v1"));
        const auto renderer = load ? load() : Ui::Renderer{};
        if (!renderer.render || !renderer.update_home) {
            LOG_WARN("preview layout kept unchanged: invalid renderer");
            dlclose(next);
            return;
        }
        // Replacing the layout deletes the old widgets before unloading any
        // code/data they might reference. Ui itself and the window stay alive.
        ui_.replace_renderer(renderer);
        if (handle_) dlclose(handle_);
        handle_ = next;
        LOG_INFO("Preview layout refreshed in place");
        std::fflush(stdout);
    }

private:
    Ui& ui_;
    const char* request_{};
    void* handle_{};
    uint32_t last_poll_{};
    std::string attempted_;
};
} // namespace starter
