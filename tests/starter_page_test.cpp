// SPDX-License-Identifier: MIT
#include "page_shell.h"
#include <cstdlib>
#include <cstring>

namespace {
void expect(bool ok) { if (!ok) std::abort(); }
void expect_highlight(lv_obj_t* row, const cp0_ui::PageTheme& theme, bool selected) {
    auto* stripe = lv_obj_get_child(row, 0);
    expect(lv_obj_get_style_radius(row, LV_PART_MAIN) == 6);
    expect(lv_obj_get_style_bg_opa(row, LV_PART_MAIN) == (selected ? LV_OPA_COVER : LV_OPA_TRANSP));
    expect(lv_obj_has_flag(stripe, LV_OBJ_FLAG_HIDDEN) != selected);
    if (selected) {
        expect(lv_color_eq(lv_obj_get_style_bg_color(row, LV_PART_MAIN), lv_color_hex(theme.selected_fill)));
        expect(lv_color_eq(lv_obj_get_style_bg_color(stripe, LV_PART_MAIN), lv_color_hex(theme.selected_accent)));
        expect(lv_obj_get_width(stripe) == 3 && lv_obj_get_y(stripe) == 5);
        expect(lv_obj_get_height(stripe) == std::min(24, lv_obj_get_height(row) - 10));
    }
}
}
int main() {
    lv_init();
    auto* display = lv_display_create(320,170);
    expect(display != nullptr);
    const cp0_ui::ListItem items[]{
        {"One","one value",true},{"Two","two value"},{"Three","three value"},
        {"Four","four value"},{"Five","five value"},{"Six","six value"},{"Seven","seven value"}
    };
    for (bool dark : {false,true}) {
        const auto theme = cp0_ui::theme_for(dark);
        expect(theme.selected_fill == (dark ? 0x30291Fu : 0xFFF2DCu));
        expect(theme.selected_accent == (dark ? 0xF6AC36u : 0x9A5B00u));
        expect(theme.small == &lv_font_montserrat_10 && theme.body == &lv_font_montserrat_12
               && theme.title == &lv_font_montserrat_16);
        for (auto style : {cp0_ui::RowStyle::Explanation,cp0_ui::RowStyle::Setting}) {
            const bool explain=style==cp0_ui::RowStyle::Explanation;
            const auto slots=explain ? 3u : 4u;
            for (auto count : {0u,slots,slots+1,7u}) {
                auto* root=lv_obj_create(lv_screen_active());
                lv_obj_remove_style_all(root);
                lv_obj_set_size(root,320,170);
                const auto frame=cp0_ui::PageFrame::create(root,theme,"Title","F / X  move");
                auto list=cp0_ui::ScrollList::create(frame.body,theme,style,items,count);
                lv_obj_update_layout(root);
                expect(lv_obj_get_y(frame.body)==23 && lv_obj_get_height(frame.body)==124);
                expect(lv_obj_get_y(frame.footer)==147);
                expect(list.visible_rows()==slots && list.has_overflow()==(count>slots));
                auto* window=lv_obj_get_child(frame.body,0);
                expect(lv_obj_get_child_count(window)==slots+(count>slots ? 1u : 0u));
                if (count) {
                    auto* row=lv_obj_get_child(window,0);
                    auto* subtitle=lv_obj_get_child(row,2);
                    expect_highlight(row, theme, true);
                    if (count > 1) expect_highlight(lv_obj_get_child(window,1), theme, false);
                    expect(lv_obj_get_width(row)==(explain||count>slots ? 292 : 304));
                    expect(lv_obj_get_height(row)==(explain ? 37 : 24));
                    expect(std::strcmp(lv_label_get_text(subtitle),"one value")==0);
                    expect(lv_obj_get_style_text_align(subtitle,LV_PART_MAIN)==(explain?LV_TEXT_ALIGN_LEFT:LV_TEXT_ALIGN_RIGHT));
                    expect(lv_obj_get_style_text_font(subtitle,LV_PART_MAIN)==(explain?theme.small:&lv_font_montserrat_14));
                    expect(lv_obj_has_flag(lv_obj_get_child(row,3),LV_OBJ_FLAG_HIDDEN)!=explain);
                }
                list.move(-1);
                expect(list.selected()==(count ? count-1 : 0));
                if(count) {
                    auto* row=lv_obj_get_child(window,static_cast<int32_t>(slots-1));
                    expect(!lv_obj_has_flag(row,LV_OBJ_FLAG_HIDDEN));
                    expect(!lv_obj_has_flag(lv_obj_get_child(row,0),LV_OBJ_FLAG_HIDDEN));
                    expect(std::strcmp(lv_label_get_text(lv_obj_get_child(row,1)),items[count-1].title.c_str())==0);
                    expect(lv_obj_has_flag(lv_obj_get_child(row,3),LV_OBJ_FLAG_HIDDEN));
                }
                list.move(1);
                expect(list.selected()==0);
                list.set_theme(cp0_ui::theme_for(!dark));
                expect(lv_obj_get_y(frame.footer)==147);
                lv_obj_delete(root);
            }
        }
    }
    for (bool dark : {false, true}) {
        auto* root = lv_obj_create(lv_screen_active());
        lv_obj_remove_style_all(root);
        lv_obj_set_size(root, 320, 170);
        const auto theme = cp0_ui::theme_for(dark);
        const auto frame = cp0_ui::PageFrame::create(root, theme, "Form", "Esc back");
        const cp0_ui::ListItem fields[]{
            {"Label", "example"}, {"Quantity", "1"},
            {"Category", "Research", false, "Use a short label."},
            {"Reference", "none"}, {"Note", "none"}};
        auto list = cp0_ui::ScrollList::create(frame.body, theme, cp0_ui::RowStyle::Setting, fields, 5);
        auto* window = lv_obj_get_child(frame.body, 0);
        auto* row = lv_obj_get_child(window, 2);
        auto* helper = lv_obj_get_child(row, 4);
        lv_obj_update_layout(root);
        expect(list.visible_rows() == 4 && list.has_overflow());
        expect(lv_obj_get_height(row) == 36);
        expect(std::strcmp(lv_label_get_text(helper), "Use a short label.") == 0);
        expect(std::strcmp(lv_label_get_text(lv_obj_get_child(row, 2)), "Research") == 0);
        expect(lv_obj_get_style_text_align(lv_obj_get_child(row, 2), LV_PART_MAIN) == LV_TEXT_ALIGN_RIGHT);
        expect(lv_obj_has_flag(lv_obj_get_child(lv_obj_get_child(window, 0), 4), LV_OBJ_FLAG_HIDDEN));
        list.restore_window(2, 1);
        expect(list.selected() == 2 && list.first_visible() == 1);
        expect(lv_obj_has_flag(helper, LV_OBJ_FLAG_HIDDEN));
        lv_obj_update_layout(root);
        expect_highlight(lv_obj_get_child(window, 1), theme, true);
        expect(lv_obj_get_y(frame.footer) == 147);
        lv_obj_delete(root);
    }
    lv_display_delete(display);
    lv_deinit();
}
