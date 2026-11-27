// SPDX-License-Identifier: MIT
#pragma once
#include "starter_navigation.h"
#include "../shared/page_shell.h"
#include "../shared/detail_page.h"
#include "../shared/form_draft.h"
#include "base_viewmodel.h"
#include "device_status.h"
#include "linux_input.h"
#include "screenshot_service.h"
#include "theme.h"
#include <array>
#include <iosfwd>
#include <string>

namespace starter {
using ExampleValues = std::array<std::string,5>;
inline constexpr std::size_t quantity_field = 1;
inline constexpr std::size_t scrolling_detail = 4;
inline constexpr const char* scrolling_footer(bool read) {
    return read ? "Marked as read    Esc  back" : "1  Mark as read    Esc  back";
}



class Ui {
public:
    struct Renderer {
        void (*render)(Ui&);
        void (*update_home)(Ui&, int);
    };
    static Renderer layout_renderer() {
        return {[](Ui& ui) { ui.render_layout(); },
                [](Ui& ui, int direction) { ui.update_home_layout(direction); }};
    }
    void replace_renderer(Renderer renderer) {
        if (editor_) keep_draft();
        const auto* old_list = active_list();
        const auto selected = old_list ? old_list->selected() : 0;
        const auto first = old_list ? old_list->first_visible() : 0;
        auto* old_body = !old_list && !editor_ && nav_.page() != Page::Home
            ? lv_obj_get_child(root_, 1) : nullptr;
        const auto body_scroll = old_body ? lv_obj_get_scroll_y(old_body) : 0;
        renderer_ = renderer;
        quit_armed_ = false;
        render();
        if (auto* list = active_list()) list->restore_window(selected, first);
        else if (body_scroll) {
            lv_obj_update_layout(root_);
            if (auto* body = lv_obj_get_child(root_, 1))
                lv_obj_scroll_to_y(body, body_scroll, LV_ANIM_OFF);
        }
    }
#if USE_DESKTOP
    void save_preview(std::ostream&) const;
    bool restore_preview(std::istream&);
#endif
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
    cp0_ui::DetailPage detail_;
    std::size_t about_index_ = 0, about_first_ = 0, settings_index_ = 0;
    lv_obj_t* root_{};
    lv_timer_t* battery_timer_{};
    int battery_ = -1;
    lv_obj_t* editor_{};
    cp0_ui::FormDraft<ExampleValues> form_{ExampleValues{"Example","1","","",""}};
    std::string field_buffer_;
    std::size_t form_index_ = 0, discard_index_ = 0;
    bool saved_feedback_ = false;
    bool show_quantity_error_ = false;
    bool scrolling_read_ = false;
    uint32_t draft_cursor_{};
    bool quit_armed_{};

    const cp0_ui::ScrollList* active_list() const {
        switch (nav_.page()) {
        case Page::Start: return &form_list_;
        case Page::Settings: return &settings_list_;
        case Page::About: return &about_list_;
        case Page::ConfirmDiscard: return &discard_list_;
        default: return nullptr;
        }
    }
    cp0_ui::ScrollList* active_list() {
        return const_cast<cp0_ui::ScrollList*>(static_cast<const Ui&>(*this).active_list());
    }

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
                keep_draft();
                form_.draft()[form_index_] = field_buffer_;
                if (form_index_ == quantity_field && !field_buffer_.empty()) show_quantity_error_ = false;
                saved_feedback_ = false;
                nav_.back(); render(); return true;
            }
            // Keep global non-text controls and focus cycling out of the draft.
            if (k == LV_KEY_NEXT || k == LV_KEY_PREV ||
                (k >= platform::kSpecialKeyBase && k < platform::kSpecialKeyBase+256)) return true;
            return false;
        }
        if (k == platform::kKeyPageUp || k == platform::kKeyPageDown) {
            for (int i=0;i<3;++i) key(k == platform::kKeyPageUp ? LV_KEY_UP : LV_KEY_DOWN, false);
            return true;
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
            about_index_ = about_list_.selected();
            about_first_ = about_list_.first_visible();
            if (select) { nav_.show_about_detail(); render(); return true; }
        } else if (page == Page::AboutDetail) {
            if (k == LV_KEY_UP || k == 'f' || k == 'F') detail_.scroll_step(-1);
            else if (k == LV_KEY_DOWN || k == 'x' || k == 'X') detail_.scroll_step(1);
            else if (k == '1' && about_index_ == scrolling_detail && !scrolling_read_) {
                scrolling_read_ = true;
                detail_.set_footer_hint(scrolling_footer(scrolling_read_));
            }
        } else if (page == Page::Start) {
            if (k == LV_KEY_UP || k == 'f' || k == 'F') form_list_.move(-1);
            else if (k == LV_KEY_DOWN || k == 'x' || k == 'X') form_list_.move(1);
            form_index_ = form_list_.selected();
            if (k == '1') {
                // Demo validation and storage belong to the app. A real app
                // also has to persist successfully before calling mark_saved.
                show_quantity_error_ = form_.draft()[quantity_field].empty();
                if (show_quantity_error_) {
                    form_index_ = quantity_field;
                    saved_feedback_ = false;
                } else {
                    form_.mark_saved();
                    saved_feedback_ = true;
                }
                render();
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
                    form_.discard();
                    show_quantity_error_ = false;
                    saved_feedback_ = false;
                    nav_.back();
                }
                render();
            }
        }
        return true;
    }
    void update_home(int direction) { renderer_.update_home(*this, direction); }
    void render() { renderer_.render(*this); }
    void update_home_layout(int direction);
    void render_layout();
    void label(lv_obj_t*, const char*, int, const lv_font_t*, uint32_t);

    static Renderer builtin_renderer();
    Renderer renderer_ = builtin_renderer();

};
} // namespace starter
