// SPDX-License-Identifier: MIT
#pragma once
// The in-process desktop preview can replace this visual layer. Keep model
// state, timers, and global listeners in the host (starter_ui.h).
#include "starter_ui.h"

namespace starter {
namespace {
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
    "Only the reading area moves on this page. The title and Back hint stay visible.\n\n"
    "Use Up and Down to read more. The marker on the right shows where you are. Short detail pages do not show a marker.\n\n"
    "In a list, the selected row stays visible as you move. Esc returns to the selected row and the same part of that list.\n\n"
    "When you finish reading, press 1 to mark this page as read, or Esc to go back.",
    "Give your app its own ID so you can install it alongside this shell.",
    "Read the App Guide for setup, design choices and troubleshooting."
};
static_assert(sizeof(about_labels)==sizeof(about_details));
constexpr auto about_count = sizeof(about_items) / sizeof(*about_items);
static_assert(about_count > scrolling_detail);
// Local, synthetic form values. They demonstrate the interaction contract,
// not what fields or durable storage a real app must use.
inline constexpr const char* form_fields[]{"Label","Quantity","Category","Reference","Note"};
inline constexpr const char* editor_titles[]{"Edit label","Edit quantity","Edit category","Edit reference","Edit note"};
static_assert(sizeof(form_fields) / sizeof(*form_fields) == std::tuple_size_v<ExampleValues>);
static_assert(sizeof(editor_titles) == sizeof(form_fields));
} // namespace

void Ui::update_home_layout(int direction) {
    constexpr auto count = Navigation::menu_count;
    const auto i = nav_.selected();
    home_.set_item(i, items[(i+count-1)%count].icon, items[i].icon,
                   items[(i+1)%count].icon, items[i].title, items[i].subtitle);
    home_.animate(direction);
}
void Ui::label(lv_obj_t* parent, const char* text, int y, const lv_font_t* font, uint32_t ink) {
    auto* l = lv_label_create(parent);
    lv_obj_set_pos(l, 8, y);
    lv_obj_set_width(l, 304);
    lv_obj_set_style_text_color(l, lv_color_hex(ink), 0);
    lv_obj_set_style_text_font(l, font, 0);
    lv_label_set_text(l, text);
}
void Ui::render_layout() {
    home_ = {};
    about_list_ = {};
    detail_ = {};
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
            LV_SYMBOL_HOME, STARTER_DISPLAY_NAME, "Fn+H  help");
        home_.set_battery(battery_);
        update_home_layout(0);
        return;
    }
    const char *title="", *body="", *footer="Esc  back";
    about_index_ = std::min(about_index_, about_count - 1);
    switch (nav_.page()) {
    case Page::Start: {
        const char* status = form_.dirty() ? "Example form (unsaved)" :
                             saved_feedback_ ? "Example form (saved for this run)" : "Example form";
        const auto frame = cp0_ui::PageFrame::create(root_, theme, status,
            "Enter  edit    1  save form    Esc  back");
        std::array<cp0_ui::ListItem,5> fields;
        for (std::size_t i=0; i<fields.size(); ++i)
            fields[i] = {form_fields[i], form_.draft()[i].empty() ? "Not set" : form_.draft()[i]};
        // ListItem fields: label, value, whether it opens a detail, optional help.
        fields[2].helper = "Use a short label to group this item.";
        if (show_quantity_error_) fields[quantity_field].error = "Enter a quantity";
        form_list_=cp0_ui::ScrollList::create(frame.body,theme,cp0_ui::RowStyle::Setting,fields.data(),fields.size());
        form_list_.select(form_index_);
        return;
    }
    case Page::ConfirmDiscard: {
        const auto frame=cp0_ui::PageFrame::create(root_,theme,"Leave without saving?",
            "Enter  confirm    Esc  keep editing");
        const cp0_ui::ListItem options[]{
            {"Keep editing", "Return to the form"},
            {"Discard changes", "Restore the last saved values"}
        };
        discard_list_=cp0_ui::ScrollList::create(frame.body,theme,cp0_ui::RowStyle::Explanation,options,2);
        discard_list_.select(discard_index_);
        return;
    }
    case Page::Settings: {
        const auto frame = cp0_ui::PageFrame::create(root_, theme, "Settings", "Enter  change    Esc  back");
        const cp0_ui::ListItem options[]{
            {"Appearance",vm_.is_dark_mode() ? "Dark" : "Light"},
            {"App version",STARTER_VERSION}
        };
        settings_list_ = cp0_ui::ScrollList::create(frame.body, theme, cp0_ui::RowStyle::Setting, options, 2);
        settings_list_.select(settings_index_);
        return;
    }
    case Page::About: {
        const auto frame = cp0_ui::PageFrame::create(root_, theme, "About", "Enter  open    Esc  back");
        about_list_ = cp0_ui::ScrollList::create(frame.body, theme, cp0_ui::RowStyle::Explanation, about_items, sizeof(about_items)/sizeof(*about_items));
        about_list_.restore_window(about_index_, about_first_);
        return;
    }
    case Page::AboutDetail:
        detail_ = cp0_ui::DetailPage::create(root_, theme, about_labels[about_index_], about_details[about_index_],
            about_index_ == scrolling_detail ? scrolling_footer(scrolling_read_) : "Esc  back");
        return;
    case Page::Help:
        title="Keyboard help"; body="Home: Z / C or Left / Right, then Enter\nLists: F / X or Up / Down\nFn+H: help   Esc: back\nHold Esc on home to quit."; break;
    case Page::EditLabel: {
        const auto frame = cp0_ui::PageFrame::create(root_, theme, editor_titles[form_index_], "Enter  keep field    Esc  cancel edit    Fn+H  help");
        editor_ = lv_textarea_create(frame.body);
        lv_obj_set_pos(editor_, 8, 20);
        lv_obj_set_size(editor_, 304, 40);
        lv_textarea_set_one_line(editor_, true);
        lv_textarea_set_max_length(editor_, form_index_ == quantity_field ? 3 : 32);
        if (form_index_ == quantity_field) lv_textarea_set_accepted_chars(editor_, "0123456789");
        lv_textarea_set_placeholder_text(editor_, form_index_ == quantity_field ? "Type digits" : "Type a short value");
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
} // namespace starter
