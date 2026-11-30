// SPDX-License-Identifier: MIT
#include "page_shell.h"
#include "src/widgets/label/lv_label_private.h"
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace {
void deleted(lv_event_t* e) { ++*static_cast<int*>(lv_event_get_user_data(e)); }
void expect(bool ok) { if (!ok) std::abort(); }
void expect_text_snapshot(lv_event_t* event) {
    auto* descriptor=lv_draw_task_get_label_dsc(lv_event_get_draw_task(event));
    if(!descriptor) return;
    expect(descriptor->text_local && descriptor->text!=lv_label_get_text(static_cast<lv_obj_t*>(lv_event_get_current_target(event))));
    ++*static_cast<unsigned*>(lv_event_get_user_data(event));
}
void expect_highlight(lv_obj_t* row, const cp0_ui::PageTheme& theme, bool selected) {
    auto* stripe = lv_obj_get_child(row, 0);
    expect(lv_obj_get_style_radius(row, LV_PART_MAIN) == 6);
    expect(lv_obj_get_style_bg_opa(row, LV_PART_MAIN) == (selected ? LV_OPA_COVER : LV_OPA_TRANSP));
    expect(lv_obj_has_flag(stripe, LV_OBJ_FLAG_HIDDEN) != selected);
    if (selected) {
        expect(lv_color_eq(lv_obj_get_style_bg_color(row, LV_PART_MAIN), lv_color_hex(theme.selected_fill)));
        expect(lv_color_eq(lv_obj_get_style_bg_color(stripe, LV_PART_MAIN), lv_color_hex(theme.home.accent)));
        expect(lv_obj_get_width(stripe) == 3 && lv_obj_get_y(stripe) == 0);
        expect(lv_obj_get_height(stripe) == lv_obj_get_height(row));
    }
}
}
int main() {
    lv_init();
    auto* display = lv_display_create(320,170);
    expect(display != nullptr);
    static uint32_t pixels[320 * 170];
    lv_display_set_color_format(display, LV_COLOR_FORMAT_XRGB8888);
    lv_display_set_buffers(display, pixels, nullptr, sizeof(pixels), LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display, [](lv_display_t* d, const lv_area_t*, uint8_t*) { lv_display_flush_ready(d); });
    const cp0_ui::ListItem items[]{
        {"One","one value",true},{"Two","two value"},{"Three","three value"},
        {"Four","four value"},{"Five","five value"},{"Six","six value"},{"Seven","seven value"}
    };
    for (bool dark : {false,true}) {
        const auto theme = cp0_ui::theme_for(dark);
        expect(theme.selected_fill == (dark ? 0x252428u : 0xF1F1F2u));
        expect(theme.home.accent == (dark ? 0xFFAF32u : 0x9B6008u));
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
                int deletions = 0;
                for (uint32_t row = 0; row < slots; ++row)
                    lv_obj_add_event_cb(lv_obj_get_child(window, row), deleted, LV_EVENT_DELETE, &deletions);
                list.move(-1);
                expect(deletions == 0);
                expect(list.selected()==(count ? count-1 : 0));
                if(count) {
                    auto* row=lv_obj_get_child(window,static_cast<int32_t>(slots-1));
                    expect(!lv_obj_has_flag(row,LV_OBJ_FLAG_HIDDEN));
                    expect(!lv_obj_has_flag(lv_obj_get_child(row,0),LV_OBJ_FLAG_HIDDEN));
                    expect(std::strcmp(lv_label_get_text(lv_obj_get_child(row,1)),items[count-1].title.c_str())==0);
                    expect(lv_obj_has_flag(lv_obj_get_child(row,3),LV_OBJ_FLAG_HIDDEN));
                }
                list.move(1);
                expect(list.selected()==0 && deletions == 0);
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
    for (bool dark : {false,true}) for (auto style : {cp0_ui::RowStyle::Explanation,cp0_ui::RowStyle::Setting}) {
        const auto before = lv_anim_count_running();
        auto* root=lv_obj_create(lv_screen_active());
        lv_obj_remove_style_all(root);
        lv_obj_set_size(root,320,170);
        const auto frame=cp0_ui::PageFrame::create(root,cp0_ui::theme_for(dark),"Long entries","Enter edit   Esc back");
        const std::string long_text="Beginning " + std::string(60,'W') + " END";
        const cp0_ui::ListItem rows[]{
            {long_text,long_text,false,"First line\nSecond line " + long_text},
            {long_text,long_text,false,"",long_text}, {"Short","Short"},
            {"Fourth","4"},{"Fifth","5"},{"Sixth","6"}};
        auto list=cp0_ui::ScrollList::create(frame.body,cp0_ui::theme_for(dark),style,rows,6);
        lv_obj_update_layout(root);
        auto* window=lv_obj_get_child(frame.body,0);
        auto* selected=lv_obj_get_child(window,0);
        auto* name=lv_obj_get_child(selected,1);
        auto* value=lv_obj_get_child(selected,2);
        auto* inactive=lv_obj_get_child(lv_obj_get_child(window,1),1);
        unsigned snapshots=0;
        lv_obj_add_event_cb(name,expect_text_snapshot,LV_EVENT_DRAW_TASK_ADDED,&snapshots);
        if(style==cp0_ui::RowStyle::Setting)
            expect(lv_obj_get_x(value)-lv_obj_get_x(name)-lv_obj_get_width(name)>=8);
        expect(lv_label_get_long_mode(name)==LV_LABEL_LONG_SCROLL);
        expect(lv_label_get_long_mode(value)==LV_LABEL_LONG_SCROLL);
        expect(lv_label_get_long_mode(inactive)==LV_LABEL_LONG_DOT);
        expect(lv_anim_get(name,nullptr) && lv_anim_get(value,nullptr));
        expect(!lv_anim_get(inactive,nullptr));
        for(int step=0;step<6;++step){lv_tick_inc(500);lv_timer_handler();}
        const auto capture = [&](const char* stage) {
          lv_tick_inc(35);lv_timer_handler();
          lv_refr_now(display);
          if (const auto* directory=std::getenv("CP0_PAGE_TEST_RENDER_DIR")) {
            std::filesystem::create_directories(directory);
            const auto filename=std::string(dark ? "dark-" : "light-") +
                (style==cp0_ui::RowStyle::Setting ? "setting-" : "explanation-") + stage + ".ppm";
            std::ofstream output(std::filesystem::path(directory)/filename,std::ios::binary);
            output << "P6\n320 170\n255\n";
            for (const auto pixel : pixels) {
                const char rgb[]{static_cast<char>(pixel>>16),static_cast<char>(pixel>>8),static_cast<char>(pixel)};
                output.write(rgb,3);
            }
            expect(output.good());
          }
        };
        capture("top");
        expect(snapshots>0);
        const auto offset=reinterpret_cast<lv_label_t*>(name)->offset;
        expect(offset.x<0 && offset.y==0);
        list.select(0);lv_obj_update_layout(root);
        expect(reinterpret_cast<lv_label_t*>(name)->offset.x==offset.x);
        expect(std::strcmp(lv_label_get_text(name),long_text.c_str())==0);
        if(style==cp0_ui::RowStyle::Setting){
            auto* helper=lv_obj_get_child(selected,4);
            expect(lv_label_get_long_mode(helper)==LV_LABEL_LONG_SCROLL);
            expect(std::strchr(lv_label_get_text(helper),'\n')==nullptr);
        }
        int deletions=0;
        for(uint32_t i=0;i<list.visible_rows();++i)lv_obj_add_event_cb(lv_obj_get_child(window,i),deleted,LV_EVENT_DELETE,&deletions);
        list.move(1);lv_obj_update_layout(root);
        expect(deletions==0 && list.selected()==1);
        if(style==cp0_ui::RowStyle::Setting){
            auto* error=lv_obj_get_child(lv_obj_get_child(window,1),4);
            expect(lv_label_get_long_mode(error)==LV_LABEL_LONG_SCROLL && lv_anim_get(error,nullptr));
            expect(std::strcmp(lv_label_get_text(error),long_text.c_str())==0);
        }
        expect(rows[0].title==long_text && rows[0].helper.find('\n')!=std::string::npos);
        capture("error");
        expect(!lv_anim_get(name,nullptr));
        list.select(3);lv_obj_update_layout(root);capture("middle");
        list.select(0);list.move(-1);expect(list.selected()==5 && deletions==0);
        lv_obj_update_layout(root);capture("end");
        lv_obj_delete(root);
        expect(lv_anim_count_running()==before);
    }
    lv_display_delete(display);
    lv_deinit();
}
