// SPDX-License-Identifier: MIT
#include "starter_ui.h"

#if USE_DESKTOP
#include <iomanip>
#include <istream>
#include <ostream>

namespace starter {
void Ui::save_preview(std::ostream& out) const {
    const auto* list = active_list();
    auto* body = !list && !editor_ && nav_.page() != Page::Home ? lv_obj_get_child(root_, 1) : nullptr;
    out << "CP0_PREVIEW_1\n" << static_cast<int>(nav_.page()) << ' ' << static_cast<int>(nav_.from_help())
        << ' ' << nav_.selected() << ' ' << about_index_ << ' ' << settings_index_
        << ' ' << form_index_ << ' ' << discard_index_ << ' ' << saved_feedback_
        << ' ' << show_quantity_error_ << ' ' << (list ? list->first_visible() : 0)
        << ' ' << (body ? lv_obj_get_scroll_y(body) : 0) << '\n';
    for (const auto& field : form_.saved()) out << std::quoted(field) << '\n';
    for (const auto& field : form_.draft()) out << std::quoted(field) << '\n';
    out << (editor_ ? lv_textarea_get_cursor_pos(editor_) : draft_cursor_) << ' '
        << std::quoted(editor_ ? lv_textarea_get_text(editor_) : field_buffer_.c_str()) << '\n'
        << about_first_ << ' ' << scrolling_read_ << '\n';
}

bool Ui::restore_preview(std::istream& in) {
    std::string version, buffer;
    int page, source, scroll;
    std::size_t home, about, settings, field, discard, first;
    bool saved, error;
    uint32_t caret;
    ExampleValues stored, draft;
    Navigation navigation;
    if (!(in >> version) || version != "CP0_PREVIEW_1" ||
        !(in >> page >> source >> home >> about >> settings >> field >> discard >> saved >> error >> first >> scroll) ||
        !navigation.restore(page, source, home) || settings >= 2 || field >= draft.size() || discard >= 2)
        return false;
    for (auto& value : stored) if (!(in >> std::quoted(value)) || value.size() > 128) return false;
    for (auto& value : draft) if (!(in >> std::quoted(value)) || value.size() > 128) return false;
    if (!(in >> caret >> std::quoted(buffer)) || buffer.size() > 128) return false;
    // Older checkpoints can omit About viewport and example action state.
    std::size_t about_first = navigation.page() == Page::About ? first : 0;
    in >> std::ws;
    if (!in.eof() && !(in >> about_first)) return false;
    bool read = false;
    if (!in.eof()) {
        in >> std::ws;
        if (!in.eof() && !(in >> read)) return false;
    }
    nav_ = navigation;
    about_index_ = about;
    about_first_ = about_first;
    scrolling_read_ = read;
    settings_index_ = settings;
    form_index_ = field;
    discard_index_ = discard;
    saved_feedback_ = saved;
    show_quantity_error_ = error;
    form_ = cp0_ui::FormDraft<ExampleValues>(std::move(stored));
    form_.draft() = std::move(draft);
    field_buffer_ = std::move(buffer);
    draft_cursor_ = caret;
    render();
    if (auto* list = active_list()) list->restore_window(list->selected(), first);
    else if (!editor_ && scroll > 0 && nav_.page() != Page::Home) {
        lv_obj_update_layout(root_);
        if (auto* body = lv_obj_get_child(root_, 1)) lv_obj_scroll_to_y(body, scroll, LV_ANIM_OFF);
    }
    return true;
}
} // namespace starter
#endif
