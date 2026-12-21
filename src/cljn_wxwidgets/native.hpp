#pragma once

#include <wx/wx.h>
#include <wx/weakref.h>
#include <wx/dcbuffer.h>
#include <wx/grid.h>
#include <cmath>
#include <vector>
#include <jank/runtime/context.hpp>
#include <jank/runtime/core.hpp>
#include <jank/runtime/obj/promise.hpp>
#include <algorithm>
#include <chrono>
#include <memory>
#include <unordered_map>

namespace cljnwx {
  using jank::runtime::object_ref;
  using jank::runtime::make_box;

  // CLJN_WX_ASSERTS=stderr: report failed wx checks on stderr instead of
  // wx's modal debug alert, which would block an unattended run (wxOSX shows
  // it on the real desktop).
  inline void assert_to_stderr(wxString const &file, int line, wxString const &func,
                               wxString const &cond, wxString const &msg) {
    std::fprintf(stderr, "wx assert: %s(%d) in %s(): %s%s%s\n", file.utf8_str().data(), line,
                 func.utf8_str().data(), cond.utf8_str().data(), msg.empty() ? "" : ": ",
                 msg.utf8_str().data());
  }

  inline bool init(bool dev) {
    static int argc = 1;
    static char name[] = "cljn-wxwidgets";
    static char *argv[] = {name, nullptr};
    if (wxTheApp || !wxIsMainThread()) return false;
    if (char const *a = std::getenv("CLJN_WX_ASSERTS"); a && std::string(a) == "stderr")
      wxSetAssertHandler(assert_to_stderr);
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
  // Windows and timers share one id space, so handlers never collide.
  inline long next_id() {
    static long last = 0;
    return ++last;
  }
  inline long put(wxWindow *window) {
    long id = next_id();
    windows()[id] = window;
    return id;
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
  // Modeless. Closing destroys it, as for a frame; wx's default would only
  // hide it. Handlers bound later (:close) run first and can veto.
  inline long dialog(long parent) {
    auto *d = new wxDialog(at(parent), wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
                           wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
    d->Bind(wxEVT_CLOSE_WINDOW, [d](wxCloseEvent &) { d->Destroy(); });
    return put(d);
  }
  // A popup menu at (x, y) in window id. wx runs its own loop until the
  // menu closes; returns the chosen index or -1.
  inline std::vector<std::string> &menu_items() {
    static std::vector<std::string> items;
    return items;
  }
  inline void menu_item(std::string const &s) { menu_items().push_back(s); }
  inline int popup_menu(long id, int x, int y) {
    wxMenu menu;
    for (size_t i = 0; i < menu_items().size(); ++i) menu.Append(static_cast<int>(i) + 1, text(menu_items()[i]));
    menu_items().clear();
    int chosen = at(id)->GetPopupMenuSelectionFromUser(menu, x, y);
    return chosen == wxID_NONE ? -1 : chosen - 1;
  }
  // A drawing surface: takes focus on click and receives every key.
  inline long canvas(long parent) {
    auto *p = new wxPanel(at(parent), wxID_ANY, wxDefaultPosition, wxDefaultSize,
                          wxWANTS_CHARS | wxFULL_REPAINT_ON_RESIZE);
    long id = put(p);
    p->Bind(wxEVT_LEFT_DOWN, [p](wxMouseEvent &e) { p->SetFocus(); e.Skip(); });
    p->Bind(wxEVT_RIGHT_DOWN, [p](wxMouseEvent &e) { p->SetFocus(); e.Skip(); });
    return id;
  }
  // Grids: a plain wxGrid storing strings. Writes are counted so tests can
  // check that only changed cells are rewritten.
  inline long grid(long parent) {
    auto *g = new wxGrid(at(parent), wxID_ANY);
    g->CreateGrid(0, 0);
    return put(g);
  }
  inline wxGrid *grid_at(long id) { return static_cast<wxGrid *>(at(id)); }
  inline long &grid_writes() {
    static long n = 0;
    return n;
  }
  inline void grid_size(long id, int rows, int cols) {
    auto *g = grid_at(id);
    if (g->GetNumberRows() < rows) g->AppendRows(rows - g->GetNumberRows());
    else if (g->GetNumberRows() > rows) g->DeleteRows(rows, g->GetNumberRows() - rows);
    if (g->GetNumberCols() < cols) g->AppendCols(cols - g->GetNumberCols());
    else if (g->GetNumberCols() > cols) g->DeleteCols(cols, g->GetNumberCols() - cols);
  }
  inline int grid_rows(long id) { return grid_at(id)->GetNumberRows(); }
  inline int grid_cols(long id) { return grid_at(id)->GetNumberCols(); }
  inline void grid_cell(long id, int col, int row, std::string const &s) {
    ++grid_writes();
    grid_at(id)->SetCellValue(row, col, text(s));
  }
  // Editor text and its undoing: not a change to what the grid shows.
  inline void grid_editor_cell(long id, int col, int row, std::string const &s) {
    grid_at(id)->SetCellValue(row, col, text(s));
  }
  inline std::string grid_text(long id, int col, int row) {
    return utf8(grid_at(id)->GetCellValue(row, col));
  }
  // An empty label restores wx's default (A, B, ... and 1, 2, ...): the
  // string table would otherwise keep and show "".
  inline void grid_col_label(long id, int col, std::string const &s) {
    auto *g = grid_at(id);
    g->SetColLabelValue(col, s.empty() ? g->GetTable()->wxGridTableBase::GetColLabelValue(col) : text(s));
  }
  inline void grid_row_label(long id, int row, std::string const &s) {
    auto *g = grid_at(id);
    g->SetRowLabelValue(row, s.empty() ? g->GetTable()->wxGridTableBase::GetRowLabelValue(row) : text(s));
  }
  inline std::string grid_col_label_of(long id, int col) { return utf8(grid_at(id)->GetColLabelValue(col)); }
  inline std::string grid_row_label_of(long id, int row) { return utf8(grid_at(id)->GetRowLabelValue(row)); }
  inline void min_size(long id, int w, int h) { at(id)->SetMinSize(wxSize(w, h)); }
  inline std::string min_size_of(long id) {
    auto s = at(id)->GetMinSize();
    return std::to_string(s.x) + " " + std::to_string(s.y);
  }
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
  inline wxTopLevelWindow *top_level_at(long id) { return static_cast<wxTopLevelWindow *>(at(id)); }
  inline wxTextCtrl *text_ctrl_at(long id) { return static_cast<wxTextCtrl *>(at(id)); }
  inline wxGauge *gauge_at(long id) { return static_cast<wxGauge *>(at(id)); }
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
  // A window that is gone or on its way out: wx deletes closed frames later,
  // on idle, so a closed frame stays reachable for a while.
  // Checks ancestors too: children of a closed frame are deleted with it.
  inline bool leaving(wxWindow *w) {
    if (!w) return true;
    for (; w; w = w->GetParent())
      if (w->IsBeingDeleted() || (wxTheApp && wxTheApp->IsScheduledForDestruction(w))) return true;
    return false;
  }

  // Timers are owned by a window: they never tick for a leaving owner and
  // are deleted with it. Main thread only, like the window registry.
  struct ticker : wxTimer {
    long id, owner;
    ticker(long id, long owner) : id(id), owner(owner) {}
    void Notify() override {
      if (leaving(at(owner))) { Stop(); return; }
      dispatch(id, "tick");
    }
  };
  inline auto &timers() {
    static std::unordered_map<long, std::unique_ptr<ticker>> table;
    return table;
  }
  inline long start_timer(long owner, int ms, bool once) {
    long id = next_id();
    auto t = std::make_unique<ticker>(id, owner);
    t->Start(ms, once);
    timers()[id] = std::move(t);
    return id;
  }
  // Stop now; delete later, since a tick handler may stop its own timer
  // while wx is still inside that timer's Notify.
  // A stopped timer leaves the table at once, so a second stop returns false.
  inline bool stop_timer(long id) {
    auto it = timers().find(id);
    if (it == timers().end()) return false;
    std::shared_ptr<ticker> t(std::move(it->second));
    timers().erase(it);
    t->Stop();
    wxTheApp->CallAfter([t] {});
    return true;
  }
  inline bool timer_running(long id) {
    auto it = timers().find(id);
    return it != timers().end() && it->second->IsRunning();
  }
  inline long timer_count() { return static_cast<long>(timers().size()); }
  inline void stop_owned_timers(long owner) {
    std::vector<long> owned;
    for (auto &[id, t] : timers())
      if (t->owner == owner) owned.push_back(id);
    for (long id : owned) stop_timer(id);
  }

  inline void watch_destroy(long id) {
    at(id)->Bind(wxEVT_DESTROY, [id](wxWindowDestroyEvent &e) {
      e.Skip();
      if (e.GetEventObject() != at(id)) return;
      stop_owned_timers(id);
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
  // Painting. The DC exists only while a paint delivery runs; dc() is null
  // at any other time, so drawing outside the handler is detectable.
  inline wxDC *&dc() {
    static wxDC *current = nullptr;
    return current;
  }
  inline bool painting() { return dc() != nullptr; }
  // Polyline points arrive one at a time between begin and end.
  inline std::vector<wxPoint> &points() {
    static std::vector<wxPoint> pts;
    return pts;
  }
  inline void paint_into(long id, wxDC &target) {
    struct scope {
      scope(wxDC &t) { dc() = &t; points().clear(); }
      ~scope() { dc() = nullptr; }
    } s(target);
    dispatch(id, "paint");
  }
  inline void bind_paint(long id) {
    auto *w = at(id);
    w->SetBackgroundStyle(wxBG_STYLE_PAINT);
    w->Bind(wxEVT_PAINT, [id](wxPaintEvent &) {
      wxAutoBufferedPaintDC target(at(id));
      paint_into(id, target);
    });
  }
  inline void draw_background(std::string const &color) {
    dc()->SetBackground(wxBrush(wxColour(text(color))));
    dc()->Clear();
  }
  inline void line_point(double x, double y) {
    points().emplace_back(static_cast<int>(std::lround(x)), static_cast<int>(std::lround(y)));
  }
  inline void draw_polyline(std::string const &color, double width) {
    auto &pts = points();
    if (pts.size() > 1) {
      dc()->SetPen(wxPen(wxColour(text(color)), std::max(1, static_cast<int>(std::lround(width)))));
      dc()->DrawLines(static_cast<int>(pts.size()), pts.data());
    }
    pts.clear();
  }
  inline void repaint(long id) { at(id)->Refresh(false); }

  // Mouse and key events: copy the fields, then let wx run its default.
  // "button x y": the button that changed, else the one held, else none.
  inline wxString mouse_value(wxMouseEvent const &e) {
    char const *b = (e.LeftDown() || e.LeftUp()) ? "left"
                  : (e.RightDown() || e.RightUp()) ? "right"
                  : e.LeftIsDown() ? "left" : e.RightIsDown() ? "right" : "none";
    return wxString::Format("%s %d %d", b, e.GetX(), e.GetY());
  }
  inline void bind_mouse(long id, wxEventTypeTag<wxMouseEvent> const &type, char const *name) {
    at(id)->Bind(type, [id, name](wxMouseEvent &e) {
      dispatch(id, name, mouse_value(e));
      e.Skip();
    });
  }
  inline void bind_mouse_down(long id) {
    bind_mouse(id, wxEVT_LEFT_DOWN, "mouse-down");
    bind_mouse(id, wxEVT_RIGHT_DOWN, "mouse-down");
  }
  inline void bind_mouse_up(long id) {
    bind_mouse(id, wxEVT_LEFT_UP, "mouse-up");
    bind_mouse(id, wxEVT_RIGHT_UP, "mouse-up");
  }
  inline void bind_motion(long id) { bind_mouse(id, wxEVT_MOTION, "motion"); }
  inline void bind_leave(long id) { bind_mouse(id, wxEVT_LEAVE_WINDOW, "leave"); }
  inline void bind_key_down(long id) {
    at(id)->Bind(wxEVT_KEY_DOWN, [id](wxKeyEvent &e) {
      dispatch(id, "key-down", wxString::Format("%d", e.GetKeyCode()));
      e.Skip();
    });
  }

  inline wxString cell_value(wxGridEvent const &e) { return wxString::Format("%d %d", e.GetCol(), e.GetRow()); }
  // edit-start runs before the editor reads the cell, so a handler can put
  // the text to edit (a formula) there. cell-edit carries the committed text.
  inline void bind_edit_start(long id) {
    grid_at(id)->Bind(wxEVT_GRID_EDITOR_SHOWN, [id](wxGridEvent &e) {
      dispatch(id, "edit-start", cell_value(e));
      e.Skip();
    });
  }
  inline void bind_edit_end(long id) {
    grid_at(id)->Bind(wxEVT_GRID_EDITOR_HIDDEN, [id](wxGridEvent &e) {
      dispatch(id, "edit-end", cell_value(e));
      e.Skip();
    });
  }
  inline void bind_cell_edit(long id) {
    grid_at(id)->Bind(wxEVT_GRID_CELL_CHANGED, [id](wxGridEvent &e) {
      auto *g = grid_at(id);
      dispatch(id, "cell-edit", cell_value(e) + " " + g->GetCellValue(e.GetRow(), e.GetCol()));
      e.Skip();
    });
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
