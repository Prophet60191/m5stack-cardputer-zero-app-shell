// SPDX-License-Identifier: MIT
#pragma once

#include "home_menu.h"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cp0_ui {

struct PageTheme {
    HomeMenuPalette home;
    uint32_t selected_fill;
    const lv_font_t *small, *body, *title;
};

inline PageTheme theme_for(bool dark) {
    return {
        dark ? HomeMenuPalette{0x121214,0x111111,0xEDEBE7,0xFFAF32,0xA6A8AF,0x33353B}
             : HomeMenuPalette{0xFFFFFF,0xF7F7F8,0x1F2225,0x9B6008,0x555A5F,0xDEDFE3},
        dark ? 0x252428u : 0xF1F1F2u,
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

inline lv_obj_t* text(lv_obj_t* parent, const char* value, const lv_font_t* font, uint32_t color,
                      int width, int height) {
    auto* label = lv_label_create(parent);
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
    lv_obj_t *header{}, *body{}, *footer{};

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
        auto* footer_label = text(frame.footer, hint, theme.small, theme.home.muted, 304, 14);
        lv_obj_set_pos(footer_label, 8, 5);
        return frame;
    }
};

// A fixed-size visible window with an indexed keyboard list. Keeping only
// complete rows in the window avoids partial text at the edges and makes the
// fixed thumb independent of LVGL's platform/input scrolling.
class ScrollList {
public:
    static constexpr std::size_t visible_rows = 4;
    static constexpr int row_height = 26, row_step = 29, row_top = 5;

    static ScrollList create(lv_obj_t* body, const PageTheme& theme,
                             const char* const* labels, std::size_t count) {
        ScrollList list;
        list.theme_ = theme;
        if (!body) return list;
        list.labels_.reserve(count);
        for (std::size_t i = 0; i < count; ++i)
            list.labels_.emplace_back(labels && labels[i] ? labels[i] : "");
        using namespace page_detail;
        list.window_ = panel(body);
        lv_obj_set_size(list.window_, HomeMenu::width, PageFrame::body_height);
        for (std::size_t i = 0; i < visible_rows; ++i) {
            auto& row = list.rows_[i];
            row.panel = panel(list.window_);
            lv_obj_set_pos(row.panel, 8, row_top + static_cast<int>(i) * row_step);
            lv_obj_set_size(row.panel, list.overflow() ? 292 : 304, row_height);
            lv_obj_set_style_radius(row.panel, 5, 0);
            row.stripe = panel(row.panel);
            lv_obj_set_size(row.stripe, 3, 16);
            lv_obj_set_pos(row.stripe, 0, 5);
            lv_obj_set_style_radius(row.stripe, 2, 0);
            row.name = text(row.panel, "", theme.body, theme.home.text, list.overflow() ? 258 : 270, 17);
            lv_obj_set_pos(row.name, 11, 5);
            row.chevron = text(row.panel, ">", theme.body, theme.home.accent, 10, 17);
            lv_obj_align(row.chevron, LV_ALIGN_RIGHT_MID, -8, 0);
        }
        if (list.overflow()) {
            list.track_ = panel(list.window_);
            lv_obj_set_size(list.track_, 3, track_height);
            lv_obj_set_pos(list.track_, 309, row_top);
            lv_obj_set_style_radius(list.track_, 2, 0);
            list.thumb_ = panel(list.track_);
            lv_obj_set_width(list.thumb_, 3);
            lv_obj_set_style_radius(list.thumb_, 2, 0);
        }
        list.draw();
        return list;
    }

    std::size_t selected() const { return selected_; } // 0 when empty

    void move(int delta) {
        if (labels_.empty() || !delta) return;
        auto index = static_cast<int64_t>(selected_) + delta;
        const auto count = static_cast<int64_t>(labels_.size());
        index %= count;
        if (index < 0) index += count;
        select(static_cast<std::size_t>(index));
    }

    void select(std::size_t index) {
        if (index >= labels_.size()) return;
        selected_ = index;
        if (selected_ < first_) first_ = selected_;
        else if (selected_ - first_ >= visible_rows) first_ = selected_ - visible_rows + 1;
        draw();
    }

    void set_theme(const PageTheme& theme) {
        theme_ = theme;
        draw();
    }

private:
    struct Row { lv_obj_t *panel{}, *stripe{}, *name{}, *chevron{}; };
    static constexpr int track_height = row_height + (static_cast<int>(visible_rows) - 1) * row_step;
    PageTheme theme_{};
    lv_obj_t *window_{}, *track_{}, *thumb_{};
    Row rows_[visible_rows]{};
    std::vector<std::string> labels_;
    std::size_t selected_{}, first_{};

    bool overflow() const { return labels_.size() > visible_rows; }

    void draw() {
        if (!window_) return;
        using namespace page_detail;
        for (std::size_t i = 0; i < visible_rows; ++i) {
            const auto& row = rows_[i];
            const auto index = first_ + i;
            if (index >= labels_.size()) {
                lv_obj_add_flag(row.panel, LV_OBJ_FLAG_HIDDEN);
                continue;
            }
            lv_obj_remove_flag(row.panel, LV_OBJ_FLAG_HIDDEN);
            const bool focused = index == selected_;
            fill(row.panel, theme_.selected_fill, focused ? LV_OPA_COVER : LV_OPA_TRANSP);
            lv_obj_set_style_text_font(row.name, theme_.body, 0);
            lv_obj_set_style_text_color(row.name, lv_color_hex(theme_.home.text), 0);
            lv_label_set_text(row.name, labels_[index].c_str());
            lv_obj_set_style_text_font(row.chevron, theme_.body, 0);
            lv_obj_set_style_text_color(row.chevron, lv_color_hex(theme_.home.accent), 0);
            fill(row.stripe, theme_.home.accent);
            if (focused) {
                lv_obj_remove_flag(row.stripe, LV_OBJ_FLAG_HIDDEN);
                lv_obj_remove_flag(row.chevron, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(row.stripe, LV_OBJ_FLAG_HIDDEN);
                lv_obj_add_flag(row.chevron, LV_OBJ_FLAG_HIDDEN);
            }
        }
        if (overflow()) {
            fill(track_, theme_.home.border);
            fill(thumb_, theme_.home.accent);
            const auto proportional = static_cast<int>(track_height * visible_rows / labels_.size());
            const int thumb_height = proportional < 12 ? 12 : proportional;
            const auto top = first_ * (track_height - thumb_height) / (labels_.size() - visible_rows);
            lv_obj_set_height(thumb_, thumb_height);
            lv_obj_set_pos(thumb_, 0, static_cast<int>(top));
        }
    }
};

} // namespace cp0_ui
