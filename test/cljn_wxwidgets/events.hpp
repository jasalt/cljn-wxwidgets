#pragma once
#include "cljn_wxwidgets/native.hpp"
#include <stdexcept>

// Test input that travels through wx event dispatch and the Bind handlers,
// never by calling cljn-wxwidgets.core/dispatch! directly.
namespace wxtest {
  // A non-ClojureNative exception, as a C++ library call would raise.
  inline bool native_failure() { throw std::runtime_error("native boom"); }

  inline void click(long id) {
    auto *w = cljnwx::at(id);
    wxCommandEvent e(wxEVT_BUTTON, w->GetId());
    e.SetEventObject(w);
    w->ProcessWindowEvent(e);
  }

  // Replace the whole text as a user edit: SetValue emits wxEVT_TEXT.
  inline void edit(long id, std::string const &text) {
    static_cast<wxTextCtrl *>(cljnwx::at(id))->SetValue(cljnwx::text(text));
  }

  // Insert at the caret as typing does: WriteText emits wxEVT_TEXT.
  inline void type(long id, std::string const &text) {
    static_cast<wxTextCtrl *>(cljnwx::at(id))->WriteText(cljnwx::text(text));
  }
  inline void caret(long id, long pos) {
    static_cast<wxTextCtrl *>(cljnwx::at(id))->SetInsertionPoint(pos);
  }
  inline long caret_at(long id) {
    return static_cast<wxTextCtrl *>(cljnwx::at(id))->GetInsertionPoint();
  }

  // A user choice: wxChoice::SetSelection does not emit, so send the event
  // wx would send for a popup selection.
  inline void select(long id, int index) {
    auto *c = static_cast<wxChoice *>(cljnwx::at(id));
    c->SetSelection(index);
    wxCommandEvent e(wxEVT_CHOICE, c->GetId());
    e.SetEventObject(c);
    e.SetInt(index);
    e.SetString(c->GetString(index));
    c->ProcessWindowEvent(e);
  }

  // Close as the window manager does; false when a handler vetoed.
  inline bool close(long id) { return cljnwx::at(id)->Close(); }
}
