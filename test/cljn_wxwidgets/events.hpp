#pragma once
#include "cljn_wxwidgets/native.hpp"

#include <stdexcept>

namespace wxtest {
  // A non-ClojureNative exception, as a C++ library call would raise.
  inline bool native_failure() { throw std::runtime_error("native boom"); }

  inline void click(long id) {
    auto *w = cljnwx::at(id);
    wxCommandEvent e(wxEVT_BUTTON, w->GetId());
    e.SetEventObject(w);
    w->ProcessWindowEvent(e);
  }
}
