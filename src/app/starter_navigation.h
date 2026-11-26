// SPDX-License-Identifier: MIT
#pragma once
#include <cstddef>

namespace starter {
enum class Page { Home, Start, Settings, About, Help };
class Navigation {
public:
    static constexpr std::size_t menu_count = 3;
    std::size_t selected() const { return selected_; }
    Page page() const { return page_; }
    void move(int direction) {
        if (page_ != Page::Home || direction == 0) return;
        selected_ = (selected_ + (direction < 0 ? menu_count - 1 : 1)) % menu_count;
    }
    void open() {
        if (page_ != Page::Home) return;
        constexpr Page destinations[]{Page::Start, Page::Settings, Page::About};
        page_ = destinations[selected_];
    }
    void help() {
        if (page_ == Page::Help) { back(); return; }
        from_help_ = page_;
        page_ = Page::Help;
    }
    void back() { page_ = page_ == Page::Help ? from_help_ : Page::Home; }
private:
    Page page_ = Page::Home, from_help_ = Page::Home;
    std::size_t selected_ = 0;
};
} // namespace starter
