// SPDX-License-Identifier: MIT
#pragma once
#include <cstddef>

namespace starter {
enum class Page { Home, Start, Settings, About, Help, EditLabel, AboutDetail, ConfirmDiscard };
class Navigation {
public:
    static constexpr std::size_t menu_count = 3;
    std::size_t selected() const { return selected_; }
    Page page() const { return page_; }
    Page from_help() const { return from_help_; }
    bool restore(int page, int from_help, std::size_t selected) {
        if (page < 0 || page > static_cast<int>(Page::ConfirmDiscard) ||
            from_help < 0 || from_help > static_cast<int>(Page::ConfirmDiscard) ||
            static_cast<Page>(from_help) == Page::Help || selected >= menu_count) return false;
        page_ = static_cast<Page>(page);
        from_help_ = static_cast<Page>(from_help);
        selected_ = selected;
        return true;
    }
    void move(int direction) {
        if (page_ != Page::Home || direction == 0) return;
        selected_ = (selected_ + (direction < 0 ? menu_count - 1 : 1)) % menu_count;
    }
    void open() {
        if (page_ != Page::Home) return;
        constexpr Page destinations[]{Page::Start, Page::Settings, Page::About};
        page_ = destinations[selected_];
    }
    void show_about_detail() { if (page_ == Page::About) page_ = Page::AboutDetail; }
    void edit_label() { if (page_ == Page::Start) page_ = Page::EditLabel; }
    void confirm_discard() { if (page_ == Page::Start) page_ = Page::ConfirmDiscard; }
    void help() {
        if (page_ == Page::Help) { back(); return; }
        from_help_ = page_;
        page_ = Page::Help;
    }
    void back() {
        if (page_ == Page::Help) page_ = from_help_;
        else if (page_ == Page::EditLabel || page_ == Page::ConfirmDiscard) page_ = Page::Start;
        else if (page_ == Page::AboutDetail) page_ = Page::About;
        else page_ = Page::Home;
    }
private:
    Page page_ = Page::Home, from_help_ = Page::Home;
    std::size_t selected_ = 0;
};
} // namespace starter
