// SPDX-License-Identifier: MIT
#pragma once
#include "starter_navigation.h"
#include "../shared/home_menu.h"
#include "base_viewmodel.h"
#include "device_status.h"
#include "linux_input.h"
#include "screenshot_service.h"

namespace starter {
struct MenuItem { const char* icon; const char* title; const char* subtitle; };
inline constexpr MenuItem items[] = {
    {LV_SYMBOL_PLAY, "Start", "Open the example screen"},
    {LV_SYMBOL_SETTINGS, "Settings", "Switch between light and dark"},
    {LV_SYMBOL_FILE, "About", "See what this shell includes"},
};
static_assert(sizeof(items) / sizeof(items[0]) == Navigation::menu_count);

class Ui {
public:
    explicit Ui(viewmodel::BaseViewModel& view_model) : vm_(view_model) {
        root_ = lv_obj_create(lv_screen_active());
        lv_obj_remove_style_all(root_);
        lv_obj_set_size(root_, cp0_ui::HomeMenu::width, cp0_ui::HomeMenu::height);
        lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
        platform::set_nav_shortcut_mode(true);
        platform::set_global_key_listener(on_key, this);
        read_battery();
        render();
        battery_timer_ = lv_timer_create(on_battery, 5000, this);
    }
    ~Ui() {
        platform::clear_global_key_listener(on_key, this);
        platform::set_nav_shortcut_mode(false);
        if (battery_timer_) lv_timer_delete(battery_timer_);
        lv_obj_delete(root_);
    }
    Ui(const Ui&) = delete;
    Ui& operator=(const Ui&) = delete;

private:
    viewmodel::BaseViewModel& vm_;
    Navigation nav_;
    cp0_ui::HomeMenu home_;
    lv_obj_t* root_{};
    lv_timer_t* battery_timer_{};
    int battery_ = -1;

    cp0_ui::HomeMenuPalette colors() const {
        return vm_.is_dark_mode()
            ? cp0_ui::HomeMenuPalette{0x121214,0x111111,0xEDEBE7,0xFFAF32,0xA6A8AF,0x33353B}
            : cp0_ui::HomeMenuPalette{0xFFFFFF,0xF7F7F8,0x1F2225,0x9B6008,0x555A5F,0xDEDFE3};
    }
    void read_battery() {
        const auto data = platform::read_device_status();
        battery_ = data.battery_present ? data.battery_percent : -1;
        if (nav_.page() == Page::Home) home_.set_battery(battery_);
    }
    static void on_battery(lv_timer_t* timer) {
        static_cast<Ui*>(lv_timer_get_user_data(timer))->read_battery();
    }
    static bool on_key(uint32_t key, const char*, bool held, void* data) {
        return static_cast<Ui*>(data)->key(key, held);
    }
    bool key(uint32_t k, bool held) {
        if (held) {
            if (k == LV_KEY_ESC && nav_.page() == Page::Home) vm_.request_quit();
            return true;
        }
        if (k == platform::kKeyPrintScreen) {
            platform::screenshot::capture_active_screen();
            return true;
        }
        if (k == platform::kKeyHelp || k == 'H' || k == 'h') {
            nav_.help(); render(); return true;
        }
        if (k == LV_KEY_ESC) {
            nav_.back(); render(); return true;
        }
        if (nav_.page() == Page::Home) {
            if (k == LV_KEY_LEFT || k == 'Z' || k == 'z') { nav_.move(-1); update_home(-1); }
            else if (k == LV_KEY_RIGHT || k == 'C' || k == 'c') { nav_.move(1); update_home(1); }
            else if (k == LV_KEY_ENTER || k == '8') { nav_.open(); render(); }
        } else if (nav_.page() == Page::Settings && (k == LV_KEY_ENTER || k == '8')) {
            vm_.set_dark_mode(!vm_.is_dark_mode()); render();
        }
        return true;
    }
    void update_home(int direction) {
        constexpr auto count = Navigation::menu_count;
        const auto i = nav_.selected();
        home_.set_item(i, items[(i+count-1)%count].icon, items[i].icon,
                       items[(i+1)%count].icon, items[i].title, items[i].subtitle);
        home_.animate(direction);
    }
    void label(const char* text, int y, const lv_font_t* font, uint32_t ink) {
        auto* l = lv_label_create(root_);
        lv_obj_set_pos(l, 8, y);
        lv_obj_set_width(l, 304);
        lv_obj_set_style_text_color(l, lv_color_hex(ink), 0);
        lv_obj_set_style_text_font(l, font, 0);
        lv_label_set_text(l, text);
    }
    void render() {
        home_ = {};
        lv_obj_clean(root_);
        const auto palette = colors();
        if (nav_.page() == Page::Home) {
            home_ = cp0_ui::HomeMenu::create(root_, palette, Navigation::menu_count,
                LV_SYMBOL_HOME, STARTER_DISPLAY_NAME, "Z / C  choose    Enter  open    Fn+H  help");
            home_.set_battery(battery_);
            update_home(0);
            return;
        }
        lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(root_, lv_color_hex(palette.background), 0);
        const char *title="", *body="", *footer="Esc  back";
        switch (nav_.page()) {
        case Page::Start:
            title="Start"; body="This is the first destination.\nReplace this screen with your app's first task."; break;
        case Page::Settings:
            title="Settings";
            body=vm_.is_dark_mode() ? "Appearance: dark" : "Appearance: light";
            footer="Enter  change theme    Esc  back"; break;
        case Page::About:
            title="About"; body="Official Template foundation.\nShared NFC Tools-style home menu.\nNo extra services or hardware required."; break;
        case Page::Help:
            title="Keyboard help"; body="Home: Z / C or Left / Right, then Enter\nFn+H: help   Esc: back\nHold Esc on home to quit."; break;
        case Page::Home: return;
        }
        label(title, 8, &lv_font_montserrat_16, palette.text);
        label(body, 45, &lv_font_montserrat_12, palette.text);
        label(footer, 153, &lv_font_montserrat_10, palette.muted);
    }
};
} // namespace starter
