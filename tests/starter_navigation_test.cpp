#include "starter_navigation.h"
#include <cstdlib>
using starter::Navigation;
using starter::Page;
void expect(bool accepted) { if (!accepted) std::abort(); }
int main() {
    Navigation nav;
    expect(nav.page() == Page::Home && nav.selected() == 0);
    nav.move(-1); expect(nav.selected() == 2);
    nav.open(); expect(nav.page() == Page::About);
    nav.show_about_detail(); expect(nav.page() == Page::AboutDetail);
    nav.back(); expect(nav.page() == Page::About);
    nav.move(1); expect(nav.selected() == 2);
    nav.help(); expect(nav.page() == Page::Help);
    nav.help(); expect(nav.page() == Page::About);
    nav.back(); expect(nav.page() == Page::Home && nav.selected() == 2);
    nav.move(1); expect(nav.selected() == 0);
    nav.open(); expect(nav.page() == Page::Start);
    nav.edit_label(); expect(nav.page() == Page::EditLabel);
    nav.help(); nav.back(); expect(nav.page() == Page::EditLabel);
    nav.back(); expect(nav.page() == Page::Start);
    nav.back(); nav.move(1); nav.open(); expect(nav.page() == Page::Settings);
    nav.help(); nav.back(); expect(nav.page() == Page::Settings);
    nav.back(); expect(nav.selected() == 1);
}
