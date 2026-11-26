// SPDX-License-Identifier: MIT
#include "form_draft.h"
#include "starter_navigation.h"
#include <array>
#include <cstdlib>
#include <string>
void expect(bool ok) { if (!ok) std::abort(); }
int main() {
    using Values=std::array<std::string,2>;
    cp0_ui::FormDraft<Values> form(Values{"Example","1"});
    expect(!form.dirty());
    // A cancelled editor never copies its local buffer into the form.
    auto buffer=form.draft()[0]; buffer += '1';
    expect(!form.dirty());
    form.draft()[0]=buffer;
    expect(form.dirty() && form.saved()[0]=="Example");
    form.draft()[0]="Example";
    expect(!form.dirty());
    form.draft()[1]="11";
    form.mark_saved();
    expect(!form.dirty() && form.saved()[1]=="11");
    form.draft()[1]="2"; form.discard();
    expect(!form.dirty() && form.draft()[1]=="11");

    starter::Navigation nav;
    nav.open(); nav.confirm_discard();
    expect(nav.page()==starter::Page::ConfirmDiscard);
    nav.help(); nav.back(); expect(nav.page()==starter::Page::ConfirmDiscard);
    nav.back(); expect(nav.page()==starter::Page::Start);
}
