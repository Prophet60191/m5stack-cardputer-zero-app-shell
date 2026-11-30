/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */

#include "app.h"

#include "application_config.h"
#include "asset_manager.h"
#include "logger.h"
#include "linux_input.h"
#include "system_keys/bridge.h"
#include "screenshot_service.h"
#include "base_viewmodel.h"
#include "theme.h"
#include "starter_ui.h"

#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>

#if USE_DESKTOP
#include "desktop_simulator_frame.h"
#include "../preview/session_checkpoint.h"
#include <fstream>
#endif
#ifdef CP0_LIVE_LAYOUT
#include "../preview/live_layout.h"
#include <optional>
#endif

#if !USE_DESKTOP
#if APP_USE_DRM
#include "src/drivers/display/drm/lv_linux_drm.h"
#else
#include "src/drivers/display/fb/lv_linux_fbdev.h"
#endif
#endif

#ifndef APP_FRAMEBUFFER_DEVICE
#define APP_FRAMEBUFFER_DEVICE "/dev/fb0"
#endif

#ifndef APP_DRM_DEVICE
#define APP_DRM_DEVICE "/dev/dri/card0"
#endif

#ifndef APP_DRM_CONNECTOR_ID
#define APP_DRM_CONNECTOR_ID -1
#endif

#ifndef APP_CONFIG_FILE
#define APP_CONFIG_FILE "template-app.conf"
#endif

namespace app {
namespace {

void quit_requested_observer(lv_observer_t* observer, lv_subject_t* subject) {
    auto* running = static_cast<bool*>(lv_observer_get_user_data(observer));
    if (running && lv_subject_get_int(subject)) {
        *running = false;
    }
}

struct PreferenceState {
    DarkModePersistence persistence;
    bool reported_failure = false;
};

void flush_preferences(PreferenceState& state) {
    if (!state.persistence.pending()) return;
    std::string error;
    if (state.persistence.flush(error)) {
        LOG_INFO("Saved appearance preference");
        state.reported_failure = false;
    } else if (!state.reported_failure) {
        LOG_WARN("Could not save appearance preference: {}; retrying", error);
        state.reported_failure = true;
    }
}

std::string writable_config_path() {
    if (const char* xdg_config_home = std::getenv("XDG_CONFIG_HOME")) {
        const std::filesystem::path root(xdg_config_home);
        if (!root.empty() && root.is_absolute()) {
            return (root / STARTER_PACKAGE_ID / "preferences.conf").string();
        }
    }
    if (const char* home = std::getenv("HOME")) {
        const std::filesystem::path root(home);
        if (!root.empty() && root.is_absolute()) {
            return (root / ".config" / STARTER_PACKAGE_ID / "preferences.conf").string();
        }
    }
    return {};
}

void persist_dark_mode_observer(lv_observer_t* observer, lv_subject_t* subject) {
    auto* state = static_cast<PreferenceState*>(lv_observer_get_user_data(observer));
    if (!state) return;
    state->persistence.request(lv_subject_get_int(subject) != 0);
    flush_preferences(*state);
}

#if !USE_DESKTOP
lv_display_t* init_device_display() {
#if APP_USE_DRM
    auto* display = lv_linux_drm_create();
    if (!display) {
        return nullptr;
    }

    if (lv_linux_drm_set_file(display, APP_DRM_DEVICE, APP_DRM_CONNECTOR_ID) != LV_RESULT_OK) {
        lv_display_delete(display);
        return nullptr;
    }

    platform::init_key_input(display);
    return display;
#else
    auto* display = lv_linux_fbdev_create();
    if (!display) {
        return nullptr;
    }

    if (lv_linux_fbdev_set_file(display, APP_FRAMEBUFFER_DEVICE) != LV_RESULT_OK) {
        lv_display_delete(display);
        return nullptr;
    }

    platform::init_key_input(display);
    return display;
#endif
}
#endif

} // namespace

int Application::run() {
    logger::Logger::init();
    logger::Logger::set_tag(STARTER_PACKAGE_ID);

    lv_init();

    AssetManager assets;
    for (const auto& root : assets.roots()) {
        LOG_INFO("asset root: {}", root.string());
    }

    viewmodel::BaseViewModel view_model;
    const std::string user_config_path = writable_config_path();
    std::string loaded_config_path = APP_CONFIG_FILE;
    if (!user_config_path.empty() && user_config_path != APP_CONFIG_FILE) {
        std::error_code filesystem_error;
        if (std::filesystem::is_regular_file(user_config_path, filesystem_error)) {
            loaded_config_path = user_config_path;
        }
    }

    ApplicationConfig config;
    std::string config_error;
    if (load_application_config(loaded_config_path, config, config_error)) {
        view_model.set_dark_mode(config.dark_mode);
        LOG_INFO("loaded config: {} (dark_mode={})",
                 loaded_config_path,
                 config.dark_mode ? "yes" : "no");
    } else {
        LOG_WARN("failed to load config {}: {}; using defaults", loaded_config_path, config_error);
    }

#if USE_DESKTOP
    DesktopSimulatorFrame simulator_frame(assets);
    auto* display = simulator_frame.display();
#else
    auto* display = init_device_display();
#endif
    if (!display) {
        LOG_ERROR("failed to initialize display");
        return 1;
    }

    cp0keys::Bridge system_keys;
    auto* standard_font = assets.load_standard_font(14);
    view::apply_lvgl_theme(display,
                           view_model.is_dark_mode(),
                           standard_font ? standard_font : LV_FONT_DEFAULT);

#if USE_DESKTOP
    simulator_frame.bind_dark_mode(view_model.dark_mode_subject());
#endif

#ifdef CP0_LIVE_LAYOUT
    std::optional<starter::LiveLayout> live_layout;
#endif
    starter::Ui starter_ui(view_model);
#if USE_DESKTOP
    starter::SessionCheckpoint checkpoint(starter_ui);
    auto checkpoint_tick = lv_tick_get();
    const char* preview_status_file = std::getenv("CP0_PREVIEW_STATUS");
    std::string preview_status;
#endif
#ifdef CP0_LIVE_LAYOUT
    live_layout.emplace(starter_ui);
#endif

    PreferenceState dark_mode_persistence{{user_config_path, view_model.is_dark_mode()}};
    auto preference_retry_tick = lv_tick_get();
    auto* dark_mode_observer = lv_subject_add_observer(view_model.dark_mode_subject(),
                                                        persist_dark_mode_observer,
                                                        &dark_mode_persistence);

    bool running = true;
    auto* quit_observer = lv_subject_add_observer(view_model.quit_requested_subject(),
                                                  quit_requested_observer,
                                                  &running);

    LOG_INFO("LVGL app started at {}x{}", lv_display_get_horizontal_resolution(display),
             lv_display_get_vertical_resolution(display));
    while (running
#if USE_DESKTOP
           && simulator_frame.process_events()
#endif
    ) {
#ifdef CP0_LIVE_LAYOUT
        live_layout->poll();
#endif
        lv_timer_handler();
        if (lv_tick_get() - preference_retry_tick >= 1000) {
            flush_preferences(dark_mode_persistence);
            preference_retry_tick = lv_tick_get();
        }
#if USE_DESKTOP
        const auto tick = lv_tick_get();
        if (tick - checkpoint_tick >= 250) {
            checkpoint.save_if_changed();
            checkpoint_tick = tick;
            if (preview_status_file) {
                std::string state;
                if (std::getline(std::ifstream(preview_status_file), state) && state != preview_status) {
                    simulator_frame.show_watch_status(state.c_str());
                    preview_status = std::move(state);
                }
            }
        }
#endif
        lv_delay_ms(5);
    }

#if USE_DESKTOP
    checkpoint.save_if_changed();
#endif
    flush_preferences(dark_mode_persistence);
    if (quit_observer) {
        lv_observer_remove(quit_observer);
    }
    if (dark_mode_observer) {
        lv_observer_remove(dark_mode_observer);
    }

    return 0;
}

} // namespace app
