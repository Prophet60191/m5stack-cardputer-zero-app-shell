// SPDX-License-Identifier: MIT
#pragma once

#include "home_menu.h"
#include "row_focus_style.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cp0_ui {

struct PageTheme {
    HomeMenuPalette home;
    uint32_t selected_fill, selected_accent, error_text;
    int selected_radius, stripe_width;
    const lv_font_t *small, *body, *title;
};

inline PageTheme theme_for(bool dark) {
    return {
        dark ? HomeMenuPalette{0x121214,0x111111,0xEDEBE7,0xFFAF32,0xA6A8AF,0x33353B}
             : HomeMenuPalette{0xFFFFFF,0xF7F7F8,0x1F2225,0x9B6008,0x555A5F,0xDEDFE3},
        dark ? row_focus::dark_fill : row_focus::light_fill,
        dark ? row_focus::dark_accent : row_focus::light_accent,
        dark ? 0xFF9B93u : 0x9D2727u,
        row_focus::radius, row_focus::stripe_width,
        &lv_font_montserrat_10, &lv_font_montserrat_12, &lv_font_montserrat_16
    };
}

namespace page_detail {

inline lv_obj_t* panel(lv_obj_t* parent) {
    auto* obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_remove_flag(obj, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_OVERFLOW_VISIBLE));
    lv_obj_set_scrollbar_mode(obj, LV_SCROLLBAR_MODE_OFF);
    return obj;
}

inline void fill(lv_obj_t* obj, uint32_t color, lv_opa_t opacity = LV_OPA_COVER) {
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(obj, opacity, 0);
}

// DOT mode temporarily edits its label buffer. Give parallel draw workers an
// immutable task-owned snapshot so a later layout query cannot shorten it mid-draw.
inline void snapshot_label_text(lv_event_t* event) {
    auto* task = lv_event_get_draw_task(event);
    auto* descriptor = lv_draw_task_get_label_dsc(task);
    if (!descriptor || descriptor->text_local || !descriptor->text) return;
    auto* copy = lv_strdup(descriptor->text);
    if (!copy) {
        descriptor->text = "";
        descriptor->opa = LV_OPA_TRANSP;
        return;
    }
    descriptor->text = copy;
    descriptor->text_local = true;
}

inline lv_obj_t* text(lv_obj_t* parent, const char* value, const lv_font_t* font, uint32_t color,
                      int width, int height) {
    auto* label = lv_label_create(parent);
    lv_obj_add_flag(label, LV_OBJ_FLAG_SEND_DRAW_TASK_EVENTS);
    lv_obj_add_event_cb(label, snapshot_label_text, LV_EVENT_DRAW_TASK_ADDED, nullptr);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_size(label, width, height);
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    lv_label_set_text(label, value ? value : "");
    return label;
}

} // namespace page_detail

// Non-owning handles; recreate after deleting or cleaning the LVGL parent.
class PageFrame {
public:
    static constexpr int header_height = 23;
    static constexpr int footer_height = 23;
    static constexpr int body_height = HomeMenu::height - header_height - footer_height;
    lv_obj_t *header{}, *body{}, *footer{}, *footer_label{};

    static PageFrame create(lv_obj_t* root, const PageTheme& theme, const char* title, const char* hint) {
        PageFrame frame;
        if (!root) return frame;
        using namespace page_detail;
        lv_obj_remove_flag(root, LV_OBJ_FLAG_SCROLLABLE);
        fill(root, theme.home.background);
        frame.header = panel(root);
        lv_obj_set_size(frame.header, HomeMenu::width, header_height);
        lv_obj_set_pos(frame.header, 0, 0);
        fill(frame.header, theme.home.bar);
        auto* title_label = text(frame.header, title, theme.body, theme.home.text, 304, 17);
        lv_obj_set_pos(title_label, 8, 4);
        auto* header_rule = panel(frame.header);
        lv_obj_set_size(header_rule, HomeMenu::width, 1);
        lv_obj_set_pos(header_rule, 0, header_height - 1);
        fill(header_rule, theme.home.border);

        frame.body = panel(root);
        lv_obj_set_size(frame.body, HomeMenu::width, body_height);
        lv_obj_set_pos(frame.body, 0, header_height);
        fill(frame.body, theme.home.background);
        // Generic pages may scroll this body; ScrollList uses its own window.
        lv_obj_add_flag(frame.body, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scroll_dir(frame.body, LV_DIR_VER);

        frame.footer = panel(root);
        lv_obj_set_size(frame.footer, HomeMenu::width, footer_height);
        lv_obj_set_pos(frame.footer, 0, HomeMenu::height - footer_height);
        fill(frame.footer, theme.home.bar);
        auto* footer_rule = panel(frame.footer);
        lv_obj_set_size(footer_rule, HomeMenu::width, 1);
        fill(footer_rule, theme.home.border);
        frame.footer_label = text(frame.footer, hint, theme.small, theme.home.muted, 304, 14);
        lv_obj_set_pos(frame.footer_label, 8, 5);
        return frame;
    }
};

// Choose a list presentation for the page; each row still owns its content.
// The action hint is independent of a setting's current value.
enum class RowStyle { Explanation, Setting };
struct ListItem {
    std::string title;
    std::string secondary; // A short description or the current setting value.
    bool opens = false;
    std::string helper; // Optional guidance below a setting row.
    std::string error; // Optional error; takes the place of guidance when shown.
    bool has_subtext() const { return !helper.empty() || !error.empty(); }
};

// A visible window of complete rows. The marker does not take focus or move
// the page chrome. Remount for a different item count or row presentation.
class ScrollList {
public:
    static constexpr std::size_t max_visible_rows = 4;

    static ScrollList create(lv_obj_t* body, const PageTheme& theme, RowStyle style,
                             const ListItem* items, std::size_t count) {
        ScrollList list;
        list.theme_ = theme;
        list.style_ = style;
        if (!body) return list;
        if (items && count) list.items_.assign(items, items + count);
        if (!list.explanation()) {
            const auto multiline = std::count_if(list.items_.begin(), list.items_.end(),
                [](const auto& item) { return item.has_subtext(); });
            list.setting_slots_ = multiline > 1 ? 3 : 4;
            list.has_subtext_ = multiline != 0;
        }
        using namespace page_detail;
        const bool explain = list.explanation();
        const int width = explain || list.has_overflow() ? 292 : 304;
        list.window_ = panel(body);
        lv_obj_set_size(list.window_, HomeMenu::width, PageFrame::body_height);
        for (std::size_t i = 0; i < list.visible_rows(); ++i) {
            auto& row = list.rows_[i];
            row.panel = panel(list.window_);
            lv_obj_set_pos(row.panel, 8, 5 + static_cast<int>(i) * list.row_step());
            lv_obj_set_size(row.panel, width, list.row_height());

            row.stripe = panel(row.panel);
            lv_obj_set_height(row.stripe, list.row_height());
            lv_obj_set_pos(row.stripe, 0, 0);
            lv_obj_set_style_radius(row.stripe, 1, 0);
            row.name = text(row.panel, "", &lv_font_montserrat_14, theme.home.text, explain ? 252 : 140, 18);
            lv_obj_set_pos(row.name, explain ? 11 : 8, explain ? 3 : 4);
            row.secondary = text(row.panel, "", explain ? theme.small : &lv_font_montserrat_14,
                                 explain ? theme.home.muted : theme.home.text, explain ? 252 : width - 165,
                                 explain ? 13 : 18);
            lv_obj_set_pos(row.secondary, explain ? 11 : 157, explain ? 22 : 4);
            lv_obj_set_style_text_align(row.secondary, explain ? LV_TEXT_ALIGN_LEFT : LV_TEXT_ALIGN_RIGHT, 0);
            row.chevron = text(row.panel, LV_SYMBOL_RIGHT, theme.small, theme.home.accent, 12, 16);
            if (explain) lv_obj_set_pos(row.chevron, 273, 9);
            else {
                lv_obj_add_flag(row.chevron, LV_OBJ_FLAG_HIDDEN);
                if (list.has_subtext_) {
                    row.helper = text(row.panel, "", theme.small, theme.home.muted, width - 16, 13);
                    lv_obj_set_pos(row.helper, 8, 22);
                }
            }
        }
        if (list.has_overflow()) {
            list.track_ = panel(list.window_);
            lv_obj_set_size(list.track_, 3, list.track_height());
            lv_obj_set_pos(list.track_, 309, 5);
            lv_obj_set_style_radius(list.track_, 2, 0);
            list.thumb_ = panel(list.track_);
            lv_obj_set_width(list.thumb_, 3);
            lv_obj_set_style_radius(list.thumb_, 2, 0);
        }
        list.draw();
        return list;
    }

    std::size_t selected() const { return selected_; }
    std::size_t first_visible() const { return first_; }
    void restore_window(std::size_t index, std::size_t first) {
        if (items_.empty()) return;
        first_ = std::min(first, has_overflow() ? items_.size() - visible_rows() : 0);
        select(std::min(index, items_.size() - 1));
    }
    std::size_t visible_rows() const { return explanation() ? 3 : setting_slots_; }
    bool has_overflow() const { return items_.size() > visible_rows(); }

    void move(int delta) {
        if (items_.empty() || !delta) return;
        auto index = static_cast<int64_t>(selected_) + delta;
        const auto count = static_cast<int64_t>(items_.size());
        index %= count;
        if (index < 0) index += count;
        select(static_cast<std::size_t>(index));
    }

    void select(std::size_t index) {
        if (index >= items_.size()) return;
        selected_ = index;
        if (selected_ < first_) first_ = selected_;
        else if (selected_ - first_ >= visible_rows()) first_ = selected_ - visible_rows() + 1;
        draw();
    }

    void set_theme(const PageTheme& theme) { theme_ = theme; draw(); }

private:
    struct TextState {
        std::string text;
        lv_label_long_mode_t mode = LV_LABEL_LONG_DOT;
        bool initialized = false;
    };
    struct Row {
        lv_obj_t *panel{}, *stripe{}, *name{}, *secondary{}, *chevron{}, *helper{};
        TextState name_state, secondary_state, helper_state;
    };
    PageTheme theme_{};
    RowStyle style_ = RowStyle::Setting;
    lv_obj_t *window_{}, *track_{}, *thumb_{};
    Row rows_[max_visible_rows]{};
    std::vector<ListItem> items_;
    std::size_t selected_{}, first_{}, setting_slots_ = 4;
    bool has_subtext_ = false;

    bool explanation() const { return style_ == RowStyle::Explanation; }
    int row_height() const { return explanation() ? 37 : 24; }
    int row_step() const { return explanation() ? 40 : 26; }
    int track_height() const {
        if (has_subtext_) return PageFrame::body_height - 10;
        return row_height() + (static_cast<int>(visible_rows()) - 1) * row_step();
    }

    static void row_text(lv_obj_t* label, TextState& state, std::string value, bool focused) {
        // Presentation only: preserve the full source/editor value in items_.
        for (char& c : value) if (c == '\n' || c == '\r' || c == '\t') c = ' ';
        const auto mode = focused ? LV_LABEL_LONG_SCROLL : LV_LABEL_LONG_DOT;
        if (state.initialized && state.mode == mode && state.text == value) return;
        // Native long-mode changes own animation reset/cleanup. Unchanged
        // refreshes must not restart the selected text at its beginning.
        lv_label_set_long_mode(label, mode);
        lv_label_set_text(label, value.c_str());
        state.text = std::move(value);
        state.mode = mode;
        state.initialized = true;
    }

    void draw() {
        if (!window_) return;
        using namespace page_detail;
        const auto accent = theme_.home.accent;
        int setting_y = 5;
        for (std::size_t i = 0; i < visible_rows(); ++i) {
            auto& row = rows_[i];
            const auto index = first_ + i;
            if (index >= items_.size()) {
                lv_obj_add_flag(row.panel, LV_OBJ_FLAG_HIDDEN);
                continue;
            }
            const auto& item = items_[index];
            const bool focused = index == selected_;
            lv_obj_remove_flag(row.panel, LV_OBJ_FLAG_HIDDEN);
            if (row.helper) {
                const bool expanded = item.has_subtext();
                const int height = expanded ? 36 : row_height();
                lv_obj_set_y(row.panel, setting_y);
                lv_obj_set_height(row.panel, height);
                lv_obj_set_height(row.stripe, height);
                setting_y += height + 2;
                if (expanded) {
                    lv_obj_remove_flag(row.helper, LV_OBJ_FLAG_HIDDEN);
                    const bool invalid = !item.error.empty();
                    row_text(row.helper, row.helper_state, invalid ? item.error : item.helper, focused);
                    lv_obj_set_style_text_color(row.helper,
                        lv_color_hex(invalid ? theme_.error_text : theme_.home.muted), 0);
                } else {
                    row_text(row.helper, row.helper_state, "", false);
                    lv_obj_add_flag(row.helper, LV_OBJ_FLAG_HIDDEN);
                }
            }
            lv_obj_set_style_radius(row.panel, theme_.selected_radius, LV_PART_MAIN);
            lv_obj_set_width(row.stripe, theme_.stripe_width);
            fill(row.panel, theme_.selected_fill, focused ? LV_OPA_COVER : LV_OPA_TRANSP);
            lv_obj_set_style_text_color(row.name, lv_color_hex(theme_.home.text), 0);
            row_text(row.name, row.name_state, item.title, focused);
            row_text(row.secondary, row.secondary_state, item.secondary, focused);
            if (explanation()) lv_obj_set_style_text_font(row.secondary, theme_.small, 0);
            lv_obj_set_style_text_color(row.secondary, lv_color_hex(explanation() ? theme_.home.muted : theme_.home.text), 0);
            fill(row.stripe, theme_.selected_accent);
            if (focused) lv_obj_remove_flag(row.stripe, LV_OBJ_FLAG_HIDDEN);
            else lv_obj_add_flag(row.stripe, LV_OBJ_FLAG_HIDDEN);
            const bool arrow = explanation() && item.opens;
            if (arrow) {
                lv_obj_remove_flag(row.chevron, LV_OBJ_FLAG_HIDDEN);
                lv_obj_set_style_text_color(row.chevron, lv_color_hex(focused ? accent : theme_.home.muted), 0);
            } else lv_obj_add_flag(row.chevron, LV_OBJ_FLAG_HIDDEN);
        }
        if (has_overflow()) {
            fill(track_, theme_.home.border);
            fill(thumb_, accent);
            const auto total=static_cast<std::size_t>(track_height());
            const auto proportional = static_cast<int>(total * visible_rows() / items_.size());
            const int thumb_height = proportional < 12 ? 12 : proportional;
            const auto top = first_ * (total - static_cast<std::size_t>(thumb_height)) / (items_.size() - visible_rows());
            lv_obj_set_height(thumb_, thumb_height);
            lv_obj_set_pos(thumb_, 0, static_cast<int>(top));
        }
    }
};

} // namespace cp0_ui
