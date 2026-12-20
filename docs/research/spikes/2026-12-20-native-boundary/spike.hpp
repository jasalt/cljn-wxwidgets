#pragma once
// Throwaway spike: the smallest native boundary for wxWidgets + ClojureNative.
// Native code keeps only window ids; ClojureNative keeps handler functions.
#include <wx/wx.h>
#include <wx/weakref.h>
#include <jank/runtime/context.hpp>
#include <jank/runtime/core.hpp>
#include <unordered_map>

namespace spk
{
  using jank::runtime::object_ref;

  inline std::unordered_map<long, wxWeakRef<wxWindow>> handles;
  inline long next_id{ 0 };

  inline long put(wxWindow *w)
  {
    handles[++next_id] = w;
    return next_id;
  }

  inline wxWindow *at(long id)
  {
    auto const it{ handles.find(id) };
    return it == handles.end() ? nullptr : it->second.get();
  }

  inline bool alive(long id) { return at(id) != nullptr; }

  // Without an explicit wxApp instance, GTK display initialization asserts.
  inline bool init()
  {
    static int argc{ 1 };
    static char a0[]{ "spike" };
    static char *argv[]{ a0, nullptr };
    wxApp::SetInstance(new wxApp());
    return wxEntryStart(argc, argv) && wxTheApp->CallOnInit();
  }

  inline void dispatch(long id, char const *type)
  {
    auto const v{ jank::runtime::__rt_ctx->find_var("spike", "dispatch!") };
    v->deref().call(jank::runtime::make_box(id), jank::runtime::make_box(type));
  }

  inline long frame(char const *title)
  {
    return put(new wxFrame(nullptr, wxID_ANY, wxString::FromUTF8(title)));
  }

  inline long button(long parent, char const *label)
  {
    auto *const b{ new wxButton(at(parent), wxID_ANY, wxString::FromUTF8(label)) };
    long const id{ put(b) };
    // Bound once; the lambda captures only the id, never a ClojureNative value.
    b->Bind(wxEVT_BUTTON, [id](wxCommandEvent &) { dispatch(id, "click"); });
    return id;
  }

  inline long text(long parent) { return put(new wxTextCtrl(at(parent), wxID_ANY, "")); }

  // ClojureNative cannot downcast wxWindow* (cpp/cast rejects it), so each type
  // needs a helper like this one.
  inline wxTextCtrl *as_TextCtrl(long id) { return dynamic_cast<wxTextCtrl *>(at(id)); }

  inline void click(long id)
  {
    wxCommandEvent e{ wxEVT_BUTTON, at(id)->GetId() };
    e.SetEventObject(at(id));
    at(id)->ProcessWindowEvent(e);
  }

  inline void later() { wxTheApp->CallAfter([] { dispatch(0, "later"); }); }
  inline void destroy(long id)
  {
    if(auto *const w{ at(id) })
    {
      w->Destroy();
    }
  }
  inline void loop() { wxTheApp->OnRun(); }
  inline void quit() { wxTheApp->ExitMainLoop(); }
}
