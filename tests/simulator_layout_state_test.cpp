// SPDX-License-Identifier: MIT
#include "starter_ui.h"
#include "../src/preview/session_checkpoint.h"
#include <filesystem>
#include <fstream>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <sstream>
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
        // Exercise the actual preview checkpoint writer, not a parallel implementation.
        const auto checkpoint_dir = std::filesystem::temp_directory_path() /
            ("cp0-checkpoint-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        expect(std::filesystem::create_directory(checkpoint_dir), "checkpoint directory");
        const auto checkpoint_path = (checkpoint_dir / "session.txt").string();
        const char* previous_env = std::getenv("CP0_PREVIEW_SESSION");
        const bool had_previous_env = previous_env != nullptr;
        const std::string previous = previous_env ? previous_env : "";
#ifdef _WIN32
        _putenv_s("CP0_PREVIEW_SESSION", checkpoint_path.c_str());
#else
        setenv("CP0_PREVIEW_SESSION", checkpoint_path.c_str(), 1);
#endif
        {
            starter::SessionCheckpoint checkpoint(ui);
            checkpoint.save_if_changed();
            expect(std::filesystem::is_regular_file(checkpoint_path), "initial checkpoint saved");
            std::filesystem::remove(checkpoint_path);
            checkpoint.save_if_changed();
            expect(!std::filesystem::exists(checkpoint_path), "unchanged checkpoint does not write");
            press(LV_KEY_RIGHT);
            checkpoint.save_if_changed();
            expect(std::filesystem::is_regular_file(checkpoint_path), "changed checkpoint saved");
            press(LV_KEY_LEFT); // Restore the original Home selection.
        }
#ifdef _WIN32
        _putenv_s("CP0_PREVIEW_SESSION", previous.c_str());
#else
        if (had_previous_env) setenv("CP0_PREVIEW_SESSION", previous.c_str(), 1);
        else unsetenv("CP0_PREVIEW_SESSION");
#endif
        std::filesystem::remove_all(checkpoint_dir);
        auto* screen = lv_screen_active();
        auto* root = child(screen, 0);
        const auto editor = [&] { return child(child(root, 1), 0); };
        const auto title = [&] { return label(child(child(root, 0), 0)); };

        press(LV_KEY_ENTER); // Start form
        const auto first_row = [&] { return child(child(child(root, 1), 0), 0); };
        auto* start_row = first_row();
        const auto start_fill = lv_obj_get_style_bg_color(start_row, LV_PART_MAIN);
        const auto start_stripe = lv_obj_get_style_bg_color(child(start_row, 0), LV_PART_MAIN);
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

        press(LV_KEY_ESC);
        press(LV_KEY_UP);
        press(LV_KEY_UP);
        press(LV_KEY_ENTER);
        expect(title() == "Edit quantity", "quantity editor open");
        lv_textarea_set_text(editor(), "");
        press(LV_KEY_ENTER);
        press(LV_KEY_DOWN); // Attempt Save from a different row.
        press('1');
        expect(title() == "Example form (unsaved)", "invalid save keeps the draft on the form");
        auto* list = child(child(root, 1), 0);
        expect(label(child(child(list, 1), 4)) == "Enter a quantity", "inline error text");
        expect(label(child(child(list, 2), 2)) == "draft category", "other field retained");
        press(LV_KEY_ENTER);
        expect(title() == "Edit quantity", "failed save focuses Quantity");
        press(LV_KEY_ESC);
        expect(label(child(child(child(child(root, 1), 0), 1), 4)) == "Enter a quantity",
               "canceling the editor keeps the error");
        press(LV_KEY_ENTER);
        lv_textarea_set_text(editor(), "4");
        press(LV_KEY_ENTER);
        expect(title() == "Example form (unsaved)", "correcting a field does not save the form");
        auto* corrected = child(child(child(child(root, 1), 0), 1), 4);
        expect(lv_obj_has_flag(corrected, LV_OBJ_FLAG_HIDDEN), "error clears once corrected");
        press('1');
        expect(title() == "Example form (saved for this run)", "corrected form saves");

        press(LV_KEY_ENTER);
        lv_textarea_set_text(editor(), "42");
        lv_textarea_set_cursor_pos(editor(), 1);
        std::stringstream checkpoint;
        ui.save_preview(checkpoint);
        press(LV_KEY_ESC);
        press(LV_KEY_ESC);
        expect(ui.restore_preview(checkpoint), "checkpoint restores");
        expect(title() == "Edit quantity", "checkpoint returns to the open editor");
        expect(std::string_view(lv_textarea_get_text(editor())) == "42", "checkpoint restores draft");
        expect(lv_textarea_get_cursor_pos(editor()) == 1, "checkpoint restores caret");
        press(LV_KEY_ESC);
        expect(title() == "Example form (saved for this run)", "checkpoint keeps saved state separate");
        std::stringstream bad("CP0_PREVIEW_1\n99 0 0 0 0 0 0 0 0 0 0\n");
        expect(!ui.restore_preview(bad), "invalid checkpoint is not applied");
        expect(title() == "Example form (saved for this run)", "bad checkpoint leaves UI alone");

        press(LV_KEY_ESC);
        press(LV_KEY_LEFT);
        press(LV_KEY_ENTER); // About.
        expect(title() == "About", "About menu opens");
        lv_obj_update_layout(root);
        auto* about_row = first_row();
        auto* about_stripe = child(about_row, 0);
        expect(lv_color_eq(lv_obj_get_style_bg_color(about_row, LV_PART_MAIN), start_fill),
               "About uses the Start selected-row fill");
        expect(lv_color_eq(lv_obj_get_style_bg_color(about_stripe, LV_PART_MAIN), start_stripe) &&
                   lv_obj_get_y(about_stripe) == 0 &&
                   lv_obj_get_height(about_stripe) == lv_obj_get_height(about_row),
               "About uses the Start full-height stripe");
        press(LV_KEY_ENTER); // Platform is short.
        auto* body = child(root, 1);
        const auto footer_text = [&] { return label(child(child(root, 2), 1)); };
        expect(footer_text() == "Esc  back", "read-only detail has Back only");
        press('1');
        expect(footer_text() == "Esc  back", "read-only detail ignores action key");
        lv_obj_update_layout(root);
        lv_area_t horizontal{}, vertical{};
        lv_obj_get_scrollbar_area(body, &horizontal, &vertical);
        expect(lv_area_get_size(&vertical) <= 0, "short detail has no scroll indicator");
        press(LV_KEY_DOWN);
        expect(lv_obj_get_scroll_y(body) == 0, "short detail does not scroll");
        press(LV_KEY_ESC);
        for (int i = 0; i < 6; ++i) press(LV_KEY_DOWN);
        press(LV_KEY_UP);
        press(LV_KEY_UP); // Scrolling selected in the first visible slot.
        expect(first_label() == "Scrolling", "fixture About viewport");
        press(LV_KEY_ENTER);
        expect(title() == "Scrolling", "opens selected detail");
        body = child(root, 1);
        auto* header = child(root, 0);
        auto* footer = child(root, 2);
        lv_obj_update_layout(root);
        lv_obj_get_scrollbar_area(body, &horizontal, &vertical);
        expect(lv_area_get_size(&vertical) > 0, "overflow detail shows a scroll indicator");
        press(LV_KEY_DOWN);
        expect(lv_obj_get_scroll_y(body) > 0, "Down moves the text");
        const auto scroll = lv_obj_get_scroll_y(body);
        lv_obj_update_layout(root);
        expect(lv_obj_get_y(header) == 0 && lv_obj_get_y(footer) == 147, "header and Back stay fixed");
        expect(footer_text() == "1  Mark as read    Esc  back", "action and Back share fixed footer");
        press('1');
        expect(footer_text() == "Marked as read    Esc  back", "success shown in place");
        expect(child(root, 1) == body && child(root, 2) == footer && lv_obj_get_scroll_y(body) == scroll,
               "action does not replace the body, footer, or move the text");
        press('1');
        expect(footer_text() == "Marked as read    Esc  back" && lv_obj_get_scroll_y(body) == scroll,
               "repeat is harmless");

        std::stringstream detail_checkpoint;
        ui.save_preview(detail_checkpoint);
        press(LV_KEY_ESC);
        expect(title() == "About" && first_label() == "Scrolling", "Back restores About viewport");
        expect(ui.restore_preview(detail_checkpoint), "restore detail checkpoint");
        expect(title() == "Scrolling" && lv_obj_get_scroll_y(child(root, 1)) == scroll,
               "reading position recovered after reopen");
        expect(footer_text() == "Marked as read    Esc  back", "action state survives a preview reopen");
        press(LV_KEY_UP);
        expect(lv_obj_get_scroll_y(child(root, 1)) < scroll, "Up scrolls back");
        press(LV_KEY_ESC);
        expect(title() == "About" && first_label() == "Scrolling", "restored detail keeps About viewport");
        press(LV_KEY_ENTER);
        expect(title() == "Scrolling", "Back preserves selected About row");
    }
    lv_group_delete(group);
    lv_display_delete(display);
    lv_deinit();
}
