// SPDX-License-Identifier: MIT
#pragma once

#include "page_shell.h"

namespace cp0_ui {

// Detail with a fixed title and optional action hint: only the body scrolls. The cue appears
// only when the wrapped text exceeds the available height.
class DetailPage {
public:
    static DetailPage create(lv_obj_t* root, const PageTheme& theme,
                             const char* title, const char* text, const char* footer_hint = "Esc  back") {
        DetailPage detail;
        detail.frame_ = PageFrame::create(root, theme, title, footer_hint);
        auto* body = detail.frame_.body;
        if (!body) return detail;
        lv_obj_remove_flag(body, LV_OBJ_FLAG_SCROLL_ELASTIC);
        lv_obj_set_style_pad_bottom(body, 8, LV_PART_MAIN);
        lv_obj_set_scrollbar_mode(body, LV_SCROLLBAR_MODE_AUTO);
        lv_obj_set_style_width(body, 3, LV_PART_SCROLLBAR);
        lv_obj_set_style_pad_right(body, 7, LV_PART_SCROLLBAR);
        lv_obj_set_style_pad_top(body, 5, LV_PART_SCROLLBAR);
        lv_obj_set_style_pad_bottom(body, 5, LV_PART_SCROLLBAR);
        lv_obj_set_style_radius(body, 2, LV_PART_SCROLLBAR);
        lv_obj_set_style_bg_opa(body, LV_OPA_COVER, LV_PART_SCROLLBAR);
        lv_obj_set_style_bg_color(body, lv_color_hex(theme.home.accent), LV_PART_SCROLLBAR);

        auto* label = lv_label_create(body);
        lv_obj_set_pos(label, 8, 8);
        lv_obj_set_width(label, HomeMenu::width - 28);
        lv_obj_set_height(label, LV_SIZE_CONTENT);
        lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_font(label, theme.body, 0);
        lv_obj_set_style_text_color(label, lv_color_hex(theme.home.text), 0);
        lv_label_set_text(label, text ? text : "");
        return detail;
    }

    // Change feedback without recreating the page or moving the reading viewport.
    void set_footer_hint(const char* hint) {
        if (frame_.footer_label) lv_label_set_text(frame_.footer_label, hint ? hint : "");
    }

    void scroll_step(int direction) {
        if (!frame_.body) return;
        constexpr int step = 26;
        lv_obj_scroll_to_y(frame_.body, lv_obj_get_scroll_y(frame_.body) + direction * step, LV_ANIM_OFF);
    }

private:
    PageFrame frame_{};
};

} // namespace cp0_ui
