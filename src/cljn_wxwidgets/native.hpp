#pragma once

#include <wx/wx.h>
#include <wx/weakref.h>
#include <jank/runtime/context.hpp>
#include <jank/runtime/core.hpp>
#include <jank/runtime/obj/promise.hpp>
#include <algorithm>
#include <chrono>
#include <unordered_map>

namespace cljnwx {
  using jank::runtime::object_ref;
  using jank::runtime::make_box;

  inline bool init(bool dev) {
    static int argc = 1;
    static char name[] = "cljn-wxwidgets";
    static char *argv[] = {name, nullptr};
    if (wxTheApp || !wxIsMainThread()) return false;
    wxApp::SetInstance(new wxApp());
    if (!wxEntryStart(argc, argv) || !wxTheApp->CallOnInit()) return false;
    wxTheApp->SetExitOnFrameDelete(!dev);
    return true;
  }
  inline void loop() { wxTheApp->OnRun(); }
  inline void quit() { wxTheApp->ExitMainLoop(); }
  inline bool main_thread() { return wxIsMainThread(); }
  inline std::string env(char const *name) {
    char const *v = std::getenv(name);
    return v ? v : "";
  }
  inline long shown_windows() {
    long n = 0;
    for (auto *w : wxTopLevelWindows) n += w->IsShown();
    return n;
  }

  // Main thread only. IDs are never reused, even after deferred deletion.
  // JIT modules may reference the registry before global initializers run.
  inline auto &windows() {
    static std::unordered_map<long, wxWeakRef<wxWindow>> table;
    return table;
  }
  inline long put(wxWindow *window) {
    static long last = 0;
    windows()[++last] = window;
    return last;
  }
  inline wxWindow *at(long id) {
    auto it = windows().find(id);
    return it == windows().end() ? nullptr : it->second.get();
  }
  inline bool alive(long id) { return at(id) != nullptr; }
  inline wxString text(std::string const &s) { return wxString::FromUTF8(s); }
  inline std::string utf8(wxString const &s) { return s.ToStdString(wxConvUTF8); }

  // wx deletes its windows. cpp/new allocates GC storage, not C++ heap storage.
  inline long frame(wxString const &title) {
    return put(new wxFrame(nullptr, wxID_ANY, title));
  }
  inline long button(long parent, wxString const &label) {
    return put(new wxButton(at(parent), wxID_ANY, label));
  }
  inline long choice(long parent) { return put(new wxChoice(at(parent), wxID_ANY)); }
  inline long listbox(long parent) { return put(new wxListBox(at(parent), wxID_ANY)); }
  inline long gauge(long parent) {
    return put(new wxGauge(at(parent), wxID_ANY, 100, wxDefaultPosition, wxDefaultSize,
                           wxGA_HORIZONTAL | wxGA_SMOOTH));
  }
  inline long slider(long parent) {
    return put(new wxSlider(at(parent), wxID_ANY, 0, 0, 100));
  }
  inline long panel(long parent) { return put(new wxPanel(at(parent))); }
  inline long label(long parent) { return put(new wxStaticText(at(parent), wxID_ANY, "")); }
  inline long field(long parent) {
    return put(new wxTextCtrl(at(parent), wxID_ANY));
  }

  // Choice and ListBox share wxItemContainer. Item writes emit no events.
  inline wxItemContainer *items(long id) { return dynamic_cast<wxItemContainer *>(at(id)); }
  inline void clear_items(long id) { items(id)->Clear(); }
  inline void append_item(long id, std::string const &s) { items(id)->Append(text(s)); }
  inline int selected_item(long id) { return items(id)->GetSelection(); }
  inline void select_item(long id, int index) {
    if (index >= 0) items(id)->SetSelection(index);
    else if (auto *list = dynamic_cast<wxListBox *>(at(id))) list->SetSelection(wxNOT_FOUND);
    else items(id)->SetSelection(wxNOT_FOUND);
  }

  // Slider range writes keep min <= max at every step, so min then max can
  // move a range anywhere.
  inline wxSlider *slider_at(long id) { return static_cast<wxSlider *>(at(id)); }
  inline void slider_min(long id, int v) {
    auto *s = slider_at(id);
    s->SetRange(v, std::max(v, s->GetMax()));
  }
  inline void slider_max(long id, int v) {
    auto *s = slider_at(id);
    s->SetRange(std::min(v, s->GetMin()), v);
  }

  inline wxSizer *box(bool horizontal) {
    return new wxBoxSizer(horizontal ? wxHORIZONTAL : wxVERTICAL);
  }
  inline void add(wxSizer *box, wxSizer *nested, long id, int grow, int align, int pad) {
    int flags = wxALL | (align == 0 ? wxEXPAND : align == 1 ? wxALIGN_CENTER : 0);
    if (nested) box->Add(nested, grow, flags, pad);
    else box->Add(at(id), grow, flags, pad);
  }

  // Never capture GC-managed objects in a wx callback.
  inline bool dispatch(long id, char const *type, wxString const &value = {}) noexcept {
    try {
      auto v = jank::runtime::__rt_ctx->find_var("cljn-wxwidgets.core", "dispatch!");
      auto result = v->deref().call(make_box(id), make_box(type), make_box(utf8(value).c_str()));
      return result == jank::runtime::jank_true;
    } catch (...) {
      std::fprintf(stderr, "cljn-wxwidgets: callback %s on %ld failed\n", type, id);
      return false;
    }
  }
  inline void watch_destroy(long id) {
    at(id)->Bind(wxEVT_DESTROY, [id](wxWindowDestroyEvent &e) {
      e.Skip();
      if (e.GetEventObject() != at(id)) return;
      dispatch(id, "destroy");
      windows().erase(id);
    });
  }
  inline void bind_close(long id) {
    at(id)->Bind(wxEVT_CLOSE_WINDOW, [id](wxCloseEvent &e) {
      if (dispatch(id, "close") && e.CanVeto()) e.Veto();
      else e.Skip();
    });
  }
  inline void bind_click(long id) {
    at(id)->Bind(wxEVT_BUTTON, [id](wxCommandEvent &) { dispatch(id, "click"); });
  }
  // Choice and ListBox. A ListBox also reports deselection as -1.
  inline void bind_select(long id) {
    auto f = [id](wxCommandEvent &e) {
      auto *items = dynamic_cast<wxItemContainerImmutable *>(at(id));
      dispatch(id, "select", wxString::Format("%d", items ? items->GetSelection() : e.GetSelection()));
    };
    at(id)->Bind(wxEVT_CHOICE, f);
    at(id)->Bind(wxEVT_LISTBOX, f);
  }
  inline void bind_change(long id) {
    at(id)->Bind(wxEVT_SLIDER, [id](wxCommandEvent &e) {
      dispatch(id, "change", wxString::Format("%d", e.GetInt()));
    });
  }
  inline void bind_edit(long id) {
    at(id)->Bind(wxEVT_TEXT, [id](wxCommandEvent &e) { dispatch(id, "edit", e.GetString()); });
  }
  inline void post(long id) {
    wxTheApp->CallAfter([id] { dispatch(id, "job"); });
  }

  // ClojureNative's deref doesn't yet take a deadline.
  inline object_ref wait_for(object_ref value, long ms, object_ref timeout) {
    using namespace jank::runtime;
    auto p = expect_object<obj::promise>(value);
    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    auto state = p->state.wlock();
    bool ready = p->sync.wait_until(state.as_lock(), deadline, [&] {
      return state->status == obj::promise_status::ready;
    });
    return ready ? state->val : timeout;
  }
}
