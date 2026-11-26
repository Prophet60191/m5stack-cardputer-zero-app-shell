// SPDX-License-Identifier: MIT
#include "page_shell.h"
#include <cstdlib>
#include <cstring>

namespace {
void expect(bool ok) { if (!ok) std::abort(); }
}
int main() {
    lv_init();
    auto* display = lv_display_create(320,170);
    expect(display != nullptr);
    const char* labels[]{"One","Two","Three","Four","Five","Six","Seven"};
    for (bool dark : {false,true}) {
        const auto theme = cp0_ui::theme_for(dark);
        expect(theme.small == &lv_font_montserrat_10 && theme.body == &lv_font_montserrat_12 && theme.title == &lv_font_montserrat_16);
        for (std::size_t count : {0u,4u,5u,7u}) {
            auto* root=lv_obj_create(lv_screen_active());
            lv_obj_remove_style_all(root);
            lv_obj_set_size(root,320,170);
            const auto frame=cp0_ui::PageFrame::create(root,theme,"Title","F / X  move");
            auto list=cp0_ui::ScrollList::create(frame.body,theme,labels,count);
            lv_obj_update_layout(root);
            expect(lv_obj_get_y(frame.body)==23 && lv_obj_get_height(frame.body)==124);
            expect(lv_obj_get_y(frame.footer)==147);
            auto* window=lv_obj_get_child(frame.body,0);
            expect(lv_obj_get_child_count(window)==(count>4 ? 5u : 4u));
            list.move(-1);
            expect(list.selected()==(count ? count-1 : 0));
            if(count) {
                const auto row_slot=count>=4 ? 3 : count-1;
                auto* row=lv_obj_get_child(window,static_cast<int32_t>(row_slot));
                expect(!lv_obj_has_flag(row,LV_OBJ_FLAG_HIDDEN));
                expect(!lv_obj_has_flag(lv_obj_get_child(row,0),LV_OBJ_FLAG_HIDDEN));
                expect(std::strcmp(lv_label_get_text(lv_obj_get_child(row,1)),labels[count-1])==0);
            }
            list.move(1);
            expect(list.selected()==0);
            list.set_theme(cp0_ui::theme_for(!dark));
            expect(lv_obj_get_y(frame.footer)==147);
            lv_obj_delete(root);
        }
    }
    lv_display_delete(display);
    lv_deinit();
}
