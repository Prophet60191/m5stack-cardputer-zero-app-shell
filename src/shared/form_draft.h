// SPDX-License-Identifier: MIT
#pragma once
#include <utility>

namespace cp0_ui {
// Separate saved values from the open form. The app validates draft() and
// calls mark_saved only after its own persistence succeeds.
template<class Values>
class FormDraft {
public:
    explicit FormDraft(Values initial) : saved_(std::move(initial)), draft_(saved_) {}
    const Values& saved() const { return saved_; }
    const Values& draft() const { return draft_; }
    Values& draft() { return draft_; }
    bool dirty() const { return draft_ != saved_; }
    void mark_saved() { saved_ = draft_; }
    void discard() { draft_ = saved_; }
private:
    Values saved_, draft_;
};
} // namespace cp0_ui
