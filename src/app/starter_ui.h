// SPDX-License-Identifier: MIT
#pragma once
#include "starter_navigation.h"
#include "../shared/page_shell.h"
#include "../shared/form_draft.h"
#include "base_viewmodel.h"
#include "device_status.h"
#include "linux_input.h"
#include "screenshot_service.h"
#include "theme.h"
#include <array>
#include <string>

namespace starter {
struct MenuItem { const char* icon; const char* title; const char* subtitle; };
inline constexpr MenuItem items[] = {
    {LV_SYMBOL_PLAY, "Start", "Open the example screen"},
    {LV_SYMBOL_SETTINGS, "Settings", "Switch between light and dark"},
    {LV_SYMBOL_FILE, "About", "See what this shell includes"},
};
static_assert(sizeof(items) / sizeof(items[0]) == Navigation::menu_count);
inline constexpr const char* about_labels[] = {
    "Platform", "Home menu", "Keyboard", "Theme", "Scrolling", "Package identity", "Next steps"
};
inline const cp0_ui::ListItem about_items[] = {
    {"Platform","Official Template foundation",true},
    {"Home menu","The optional NFC-style carousel",true},
    {"Keyboard","Navigation and typing stay separate",true},
    {"Theme","Shared light and dark roles",true},
    {"Scrolling","See how lists handle overflow",true},
    {"Package identity","Give your app a unique ID",true},
    {"Next steps","Continue with the App Guide",true},
};
static_assert(sizeof(about_items)/sizeof(*about_items)==sizeof(about_labels)/sizeof(*about_labels));
inline constexpr const char* about_details[] = {
    "Built on the official Cardputer Zero C++/LVGL Template.",
    "The carousel is a reusable example, not a requirement.",
    "The same key can be a shortcut or a character, depending on the page.",
    "Shared colors and font roles keep every page readable in both themes.",
    "This list wraps and keeps the selected row visible. Its position indicator appears only when there are more rows than can fit on the screen.",
    "Give your app its own ID so you can install it alongside this shell.",
    "Read the App Guide for setup, design choices and troubleshooting."
};
static_assert(sizeof(about_labels)==sizeof(about_details));
// Local, synthetic form values. They demonstrate the interaction contract,
// not what fields or durable storage a real app must use.
inline constexpr const char* form_fields[]{"Label","Quantity","Category","Reference","Note"};
inline constexpr const char* editor_titles[]{"Edit label","Edit quantity","Edit category","Edit reference","Edit note"};
using ExampleValues = std::array<std::string,5>;



class Ui {
public:
    explicit Ui(viewmodel::BaseViewModel& view_model) : vm_(view_model) {
        root_ = lv_obj_create(lv_screen_active());
        lv_obj_remove_style_all(root_);
        lv_obj_set_size(root_, cp0_ui::HomeMenu::width, cp0_ui::HomeMenu::height);
        lv_obj_remove_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
        platform::set_nav_shortcut_mode(true);
        platform::set_global_key_listener(on_key, this);
        platform::set_text_entry_query(is_editing, this);
        read_battery();
        render();
        battery_timer_ = lv_timer_create(on_battery, 5000, this);
    }
    ~Ui() {
        platform::clear_global_key_listener(on_key, this);
        platform::clear_text_entry_query(is_editing, this);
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
    cp0_ui::ScrollList about_list_, settings_list_, form_list_, discard_list_;
    std::size_t about_index_ = 0, settings_index_ = 0;
    lv_obj_t* root_{};
    lv_timer_t* battery_timer_{};
    int battery_ = -1;
    lv_obj_t* editor_{};
    cp0_ui::FormDraft<ExampleValues> form_{ExampleValues{"Example","1","","",""}};
    std::string field_buffer_;
    std::size_t form_index_ = 0, discard_index_ = 0;
    bool saved_feedback_ = false;
    uint32_t draft_cursor_{};
    bool quit_armed_{};

    static bool is_editing(void* data) {
        return static_cast<Ui*>(data)->nav_.page() == Page::EditLabel;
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
    void keep_draft() {
        field_buffer_ = lv_textarea_get_text(editor_);
        draft_cursor_ = lv_textarea_get_cursor_pos(editor_);
    }
    bool key(uint32_t k, bool held) {
        const auto page = nav_.page();
        if (held) {
            if (k == LV_KEY_ESC && quit_armed_ && page == Page::Home) vm_.request_quit();
            return page != Page::EditLabel || k == LV_KEY_ESC;
        }
        if (k == platform::kKeyPrintScreen) {
            platform::screenshot::capture_active_screen(); return true;
        }
        if (k == platform::kKeyHelp || (page != Page::EditLabel && (k == 'H' || k == 'h'))) {
            if (page == Page::EditLabel) keep_draft();
            nav_.help(); render(); return true;
        }
        if (k == LV_KEY_ESC) {
            quit_armed_ = page == Page::Home;
            if (page == Page::EditLabel) { field_buffer_.clear(); draft_cursor_ = 0; }
            if (page == Page::Start && form_.dirty()) {
                discard_index_ = 0; // Returning to edit is always the default.
                nav_.confirm_discard();
            } else {
                nav_.back();
            }
            render(); return true;
        }
        if (page == Page::EditLabel) {
            if (k == LV_KEY_ENTER) {
                keep_draft(); form_.draft()[form_index_] = field_buffer_; saved_feedback_ = false;
                nav_.back(); render(); return true;
            }
            // Keep global non-text controls and focus cycling out of the draft.
            if (k == LV_KEY_NEXT || k == LV_KEY_PREV ||
                (k >= platform::kSpecialKeyBase && k < platform::kSpecialKeyBase+256)) return true;
            return false;
        }
        const bool select = k == LV_KEY_ENTER || k == '8';
        if (page == Page::Home) {
            if (k == LV_KEY_LEFT || k == 'Z' || k == 'z') { nav_.move(-1); update_home(-1); }
            else if (k == LV_KEY_RIGHT || k == 'C' || k == 'c') { nav_.move(1); update_home(1); }
            else if (select) { nav_.open(); render(); }
        } else if (page == Page::Settings) {
            if (k == LV_KEY_UP || k == 'f' || k == 'F') settings_list_.move(-1);
            else if (k == LV_KEY_DOWN || k == 'x' || k == 'X') settings_list_.move(1);
            settings_index_ = settings_list_.selected();
            if (select && settings_index_ == 0) {
                vm_.set_dark_mode(!vm_.is_dark_mode());
                view::apply_lvgl_theme(lv_obj_get_display(root_), vm_.is_dark_mode(), cp0_ui::theme_for(vm_.is_dark_mode()).body);
                render();
            }
        } else if (page == Page::About) {
            if (k == LV_KEY_UP || k == 'f' || k == 'F') about_list_.move(-1);
            else if (k == LV_KEY_DOWN || k == 'x' || k == 'X') about_list_.move(1);
            else if (select) { nav_.show_about_detail(); render(); return true; }
            about_index_ = about_list_.selected();
        } else if (page == Page::Start) {
            if (k == LV_KEY_UP || k == 'f' || k == 'F') form_list_.move(-1);
            else if (k == LV_KEY_DOWN || k == 'x' || k == 'X') form_list_.move(1);
            form_index_ = form_list_.selected();
            if (k == '1') {
                // Demo storage is session-only. A real app validates and writes
                // successfully before it calls mark_saved.
                form_.mark_saved(); saved_feedback_ = true; render();
            } else if (select) {
                field_buffer_ = form_.draft()[form_index_];
                draft_cursor_ = LV_TEXTAREA_CURSOR_LAST;
                nav_.edit_label(); render();
            }
        } else if (page == Page::ConfirmDiscard) {
            if (k == LV_KEY_UP || k == 'f' || k == 'F') discard_list_.move(-1);
            else if (k == LV_KEY_DOWN || k == 'x' || k == 'X') discard_list_.move(1);
            discard_index_ = discard_list_.selected();
            if (k == LV_KEY_ENTER) {
                nav_.back(); // Keep editing.
                if (discard_index_ == 1) {
                    form_.discard(); saved_feedback_ = false; nav_.back();
                }
                render();
            }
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
    void label(lv_obj_t* parent, const char* text, int y, const lv_font_t* font, uint32_t ink) {
        auto* l = lv_label_create(parent);
        lv_obj_set_pos(l, 8, y);
        lv_obj_set_width(l, 304);
        lv_obj_set_style_text_color(l, lv_color_hex(ink), 0);
        lv_obj_set_style_text_font(l, font, 0);
        lv_label_set_text(l, text);
    }
    void render() {
        home_ = {};
        about_list_ = {};
        settings_list_ = {};
        form_list_ = {};
        discard_list_ = {};
        if (editor_) {
            if (auto* group = lv_group_get_default()) lv_group_set_editing(group, false);
            editor_ = nullptr;
        }
        lv_obj_clean(root_);
        const auto theme = cp0_ui::theme_for(vm_.is_dark_mode());
        const auto& palette = theme.home;
        if (nav_.page() == Page::Home) {
            home_ = cp0_ui::HomeMenu::create(root_, palette, Navigation::menu_count,
                LV_SYMBOL_HOME, STARTER_DISPLAY_NAME, "Z / C  choose    Enter  open    Fn+H  help");
            home_.set_battery(battery_);
            update_home(0);
            return;
        }
        const char *title="", *body="", *footer="Esc  back";
        switch (nav_.page()) {
        case Page::Start: {
            const char* status = form_.dirty() ? "Example form (unsaved)" :
                                 saved_feedback_ ? "Example form (saved for this run)" : "Example form";
            const auto frame = cp0_ui::PageFrame::create(root_, theme, status,
                "F / X  move    Enter  edit    1  save form    Esc  back");
            std::array<cp0_ui::ListItem,5> fields;
            for (std::size_t i=0; i<fields.size(); ++i)
                fields[i] = {form_fields[i], form_.draft()[i].empty() ? "Not set" : form_.draft()[i]};
            form_list_=cp0_ui::ScrollList::create(frame.body,theme,cp0_ui::RowStyle::Setting,fields.data(),fields.size());
            form_list_.select(form_index_);
            return;
        }
        case Page::ConfirmDiscard: {
            const auto frame=cp0_ui::PageFrame::create(root_,theme,"Leave without saving?",
                "F / X  choose    Enter  confirm    Esc  keep editing");
            const cp0_ui::ListItem options[]{
                {"Keep editing", "Return to the form"},
                {"Discard changes", "Restore the last saved values"}
            };
            discard_list_=cp0_ui::ScrollList::create(frame.body,theme,cp0_ui::RowStyle::Explanation,options,2);
            discard_list_.select(discard_index_);
            return;
        }
        case Page::Settings: {
            const auto frame = cp0_ui::PageFrame::create(root_, theme, "Settings", "F / X  move    Enter  change    Esc  back");
            const cp0_ui::ListItem options[]{
                {"Appearance",vm_.is_dark_mode() ? "Dark" : "Light"},
                {"App version",STARTER_VERSION}
            };
            settings_list_ = cp0_ui::ScrollList::create(frame.body, theme, cp0_ui::RowStyle::Setting, options, 2);
            settings_list_.select(settings_index_);
            return;
        }
        case Page::About: {
            const auto frame = cp0_ui::PageFrame::create(root_, theme, "About", "F / X  move    Enter  open    Esc  back");
            about_list_ = cp0_ui::ScrollList::create(frame.body, theme, cp0_ui::RowStyle::Explanation, about_items, sizeof(about_items)/sizeof(*about_items));
            about_list_.select(about_index_);
            return;
        }
        case Page::AboutDetail:
            title=about_labels[about_index_]; body=about_details[about_index_]; break;
        case Page::Help:
            title="Keyboard help"; body="Home: Z / C or Left / Right, then Enter\nLists: F / X or Up / Down\nFn+H: help   Esc: back\nHold Esc on home to quit."; break;
        case Page::EditLabel: {
            const auto frame = cp0_ui::PageFrame::create(root_, theme, editor_titles[form_index_], "Enter  keep field    Esc  cancel edit    Fn+H  help");
            editor_ = lv_textarea_create(frame.body);
            lv_obj_set_pos(editor_, 8, 20);
            lv_obj_set_size(editor_, 304, 40);
            lv_textarea_set_one_line(editor_, true);
            lv_textarea_set_max_length(editor_, form_index_ == 1 ? 3 : 32);
            if (form_index_ == 1) lv_textarea_set_accepted_chars(editor_, "0123456789");
            lv_textarea_set_placeholder_text(editor_, form_index_ == 1 ? "Type digits" : "Type a short value");
            lv_obj_set_style_text_font(editor_, theme.body, 0);
            lv_obj_set_style_text_color(editor_, lv_color_hex(palette.text), 0);
            lv_obj_set_style_bg_color(editor_, lv_color_hex(palette.bar), 0);
            lv_obj_set_style_border_color(editor_, lv_color_hex(palette.accent), 0);
            for (const lv_style_selector_t state : {LV_STATE_FOCUSED, LV_STATE_FOCUS_KEY, LV_STATE_EDITED}) {
                lv_obj_set_style_outline_color(editor_, lv_color_hex(palette.accent), state);
                lv_obj_set_style_outline_width(editor_, 1, state);
            }
            lv_obj_set_style_text_color(editor_, lv_color_hex(palette.muted), LV_PART_TEXTAREA_PLACEHOLDER);
            lv_obj_set_style_bg_color(editor_, lv_color_hex(palette.accent), LV_PART_CURSOR);
            lv_obj_set_style_bg_opa(editor_, LV_OPA_COVER, LV_PART_CURSOR);
            lv_textarea_set_text(editor_, field_buffer_.c_str());
            lv_textarea_set_cursor_pos(editor_, draft_cursor_);
            if (auto* group = lv_group_get_default()) {
                if (lv_obj_get_group(editor_) != group) lv_group_add_obj(group, editor_);
                lv_group_focus_obj(editor_);
                lv_group_set_editing(group, true);
            }
            return;
        }
        case Page::Home: return;
        }
        const auto frame = cp0_ui::PageFrame::create(root_, theme, title, footer);
        label(frame.body, body, 18, theme.body, palette.text);
    }
};
} // namespace starter
