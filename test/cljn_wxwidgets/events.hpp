#pragma once
#include "cljn_wxwidgets/native.hpp"

namespace wxtest {
  inline void click(long id) {
    auto *w = cljnwx::at(id);
    wxCommandEvent e(wxEVT_BUTTON, w->GetId());
    e.SetEventObject(w);
    w->ProcessWindowEvent(e);
  }
}
