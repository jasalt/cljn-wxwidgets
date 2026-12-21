#pragma once
#include "cljn_wxwidgets/native.hpp"
#include <stdexcept>
#include <wx/uiaction.h>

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

  inline bool fitted(long id) {
    auto *w = cljnwx::at(id);
    auto *s = w->GetSizer();
    if (!s) return false;
    auto size = w->GetSize();
    auto min = w->GetMinSize();
    auto client = w->GetClientSize();
    auto content = s->GetMinSize();
    return size == min && min.x > 0 && min.y > 0 &&
           client.x >= content.x && client.y >= content.y;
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

  // Run the event loop for ms, so real timers fire and queued work runs.
  inline void pump(long ms) {
    auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    while (std::chrono::steady_clock::now() < end) {
      wxTheApp->Yield(true);
      wxMilliSleep(2);
    }
  }

  // Deliver a tick now, as wx would on expiry, whether or not it is running.
  inline bool notify(long id) {
    auto it = cljnwx::timers().find(id);
    if (it == cljnwx::timers().end()) return false;
    it->second->Notify();
    return true;
  }
  // The live timer owned by window owner, or 0.
  inline long timer_of(long owner) {
    for (auto &[id, t] : cljnwx::timers())
      if (t->owner == owner && t->IsRunning()) return id;
    return 0;
  }

  // Close as the user does, leaving the frame scheduled for deletion.
  inline void close_only(long id) { cljnwx::at(id)->Close(true); }

  // Render window id's :paint handler into an offscreen bitmap, then read
  // pixels from it as "#rrggbb".
  inline wxBitmap &frame_buffer() {
    static wxBitmap bmp;
    return bmp;
  }
  inline void render(long id, int w, int h) {
    frame_buffer() = wxBitmap(w, h, 24);
    wxMemoryDC dc(frame_buffer());
    cljnwx::paint_into(id, dc);
  }
  inline std::string pixel(int x, int y) {
    wxImage img = frame_buffer().ConvertToImage();
    return wxString::Format("#%02x%02x%02x", img.GetRed(x, y), img.GetGreen(x, y), img.GetBlue(x, y))
        .ToStdString();
  }

  // Mouse input as wx delivers it: button is "left" or "right".
  inline void mouse(long id, std::string const &kind, std::string const &button, int x, int y) {
    auto *w = cljnwx::at(id);
    bool left = button == "left";
    wxEventType type = kind == "down" ? (left ? wxEVT_LEFT_DOWN : wxEVT_RIGHT_DOWN)
                     : kind == "up" ? (left ? wxEVT_LEFT_UP : wxEVT_RIGHT_UP)
                     : kind == "leave" ? wxEVT_LEAVE_WINDOW : wxEVT_MOTION;
    wxMouseEvent e(type);
    e.SetEventObject(w);
    e.SetPosition(wxPoint(x, y));
    e.m_leftDown = left && kind == "drag";
    w->ProcessWindowEvent(e);
  }
  inline void key_down(long id, int code) {
    auto *w = cljnwx::at(id);
    wxKeyEvent e(wxEVT_KEY_DOWN);
    e.SetEventObject(w);
    e.m_keyCode = code;
    w->ProcessWindowEvent(e);
  }
  inline int key_escape() { return WXK_ESCAPE; }

  // A user editing cell (col, row) of a grid: open the editor, return the
  // text it shows, then commit typed (or cancel when commit is false).
  inline std::string grid_edit(long id, int col, int row, std::string const &typed, bool commit) {
    auto *g = cljnwx::grid_at(id);
    g->SetGridCursor(row, col);
    g->EnableCellEditControl();
    auto *ed = g->GetCellEditor(row, col);
    auto *t = static_cast<wxTextCtrl *>(ed->GetControl());
    std::string shown = cljnwx::utf8(t->GetValue());
    ed->DecRef();
    if (commit) {
      t->SetValue(cljnwx::text(typed));
      g->DisableCellEditControl();
    } else {
      g->HideCellEditControl();
      g->DisableCellEditControl();
    }
    return shown;
  }
  inline long grid_writes() { return cljnwx::grid_writes(); }
  inline void scroll_grid(long id, int col, int row) { cljnwx::grid_at(id)->MakeCellVisible(row, col); }

  // A user click on row index of a ListBox (-1: none), as wx reports it.
  inline void pick(long id, int index) {
    auto *l = static_cast<wxListBox *>(cljnwx::at(id));
    l->SetSelection(index);
    wxCommandEvent e(wxEVT_LISTBOX, l->GetId());
    e.SetEventObject(l);
    e.SetInt(index);
    l->ProcessWindowEvent(e);
  }

  // A user drag of a Slider to v: wx emits wxEVT_SLIDER with the new value.
  inline void slide(long id, int v) {
    auto *s = cljnwx::slider_at(id);
    s->SetValue(v);
    wxCommandEvent e(wxEVT_SLIDER, s->GetId());
    e.SetEventObject(s);
    e.SetInt(s->GetValue());
    s->ProcessWindowEvent(e);
  }

  // Real keyboard input through the X server (wxUIActionSimulator):
  // focus the field, then type each character and let wx process it.
  inline void focus(long id) {
    auto *w = cljnwx::at(id);
    wxGetTopLevelParent(w)->Raise();
    w->SetFocus();
    for (int i = 0; i < 20; ++i) { wxYield(); wxMilliSleep(10); }
  }
  inline bool focused(long id) { return wxWindow::FindFocus() == cljnwx::at(id); }
  inline void keys(std::string const &text) {
    wxUIActionSimulator sim;
    sim.Text(text.c_str());
    for (int i = 0; i < 20; ++i) { wxYield(); wxMilliSleep(10); }
  }
  inline void key(int code) {
    wxUIActionSimulator sim;
    sim.Char(code);
    for (int i = 0; i < 20; ++i) { wxYield(); wxMilliSleep(10); }
  }
  inline int key_left() { return WXK_LEFT; }
  inline int key_end() { return WXK_END; }

  // Client size of the frame and the size of window id after a resize.
  inline std::string sizes_after_resize(long frame, long id, int w, int h) {
    auto *f = cljnwx::at(frame);
    f->SetClientSize(w, h);
    f->Layout();
    auto fs = f->GetClientSize();
    auto ws = cljnwx::at(id)->GetSize();
    return std::to_string(fs.x) + "x" + std::to_string(fs.y) + " " +
           std::to_string(ws.x) + "x" + std::to_string(ws.y);
  }

  // Close as the window manager does; false when a handler vetoed.
  inline bool close(long id) { return cljnwx::at(id)->Close(); }
}
