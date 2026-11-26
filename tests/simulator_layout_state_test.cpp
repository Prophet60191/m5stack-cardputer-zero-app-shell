// SPDX-License-Identifier: MIT
#include "starter_ui.h"
#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace {
void expect(bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "Simulator layout regression: %s\n", what);
        std::abort();
    }
}
void press(uint32_t key) {
    lv_indev_data_t event{};
    event.key = key;
    event.state = LV_INDEV_STATE_PRESSED;
    platform::route_key_input(&event);
    event.key = key;
    event.state = LV_INDEV_STATE_RELEASED;
    platform::route_key_input(&event);
}
lv_obj_t* child(lv_obj_t* parent, int index) {
    expect(parent != nullptr, "no parent widget");
    auto* result = lv_obj_get_child(parent, index);
    expect(result != nullptr, "no child widget");
    return result;
}
std::string_view label(lv_obj_t* item) {
    return lv_label_get_text(item);
}
int redraws = 0;
void replacement(starter::Ui& ui) {
    ++redraws;
    starter::Ui::layout_renderer().render(ui);
}
} // namespace

int main() {
    lv_init();
    auto* display = lv_display_create(320, 170);
    expect(display != nullptr, "display creation");
    auto* group = lv_group_create();
    lv_group_set_default(group);
    {
        viewmodel::BaseViewModel vm;
        starter::Ui ui(vm);
        auto* screen = lv_screen_active();
        auto* root = child(screen, 0);
        const auto editor = [&] { return child(child(root, 1), 0); };
        const auto title = [&] { return label(child(child(root, 0), 0)); };

        press(LV_KEY_ENTER); // Start form
        press(LV_KEY_DOWN);
        press(LV_KEY_DOWN);
        press(LV_KEY_ENTER); // Category editor
        expect(title() == "Edit category", "the editor is open");
        lv_textarea_set_text(editor(), "draft category");
        lv_textarea_set_cursor_pos(editor(), 5);
        auto next = starter::Ui::layout_renderer();
        next.render = replacement;
        ui.replace_renderer(next);
        expect(redraws == 1 && lv_screen_active() == screen && child(screen, 0) == root,
               "rendered in the existing screen and UI root");
        expect(title() == "Edit category", "current page and selected field");
        expect(std::string_view(lv_textarea_get_text(editor())) == "draft category", "unsaved text");
        expect(lv_textarea_get_cursor_pos(editor()) == 5, "caret position");
        expect(lv_group_get_focused(group) == editor(), "editor retains keyboard focus");

        press(LV_KEY_ENTER);
        expect(title() == "Example form (unsaved)", "form kept as an unsaved draft");
        auto* category = child(child(child(root, 1), 0), 2);
        expect(label(child(category, 2)) == "draft category", "field value copied into form");
        press(LV_KEY_DOWN);
        press(LV_KEY_DOWN);
        press(LV_KEY_UP); // Selected Reference, but viewport still begins at Quantity.
        const auto first_label = [&] { return label(child(child(child(child(root, 1), 0), 0), 1)); };
        expect(first_label() == "Quantity", "fixture scrolled past Label");
        ui.replace_renderer(next);
        expect(title() == "Example form (unsaved)", "same form after reload");
        expect(first_label() == "Quantity", "scroll position preserved");
        press(LV_KEY_ENTER);
        expect(title() == "Edit reference", "selected Reference preserved");
    }
    lv_group_delete(group);
    lv_display_delete(display);
    lv_deinit();
}
