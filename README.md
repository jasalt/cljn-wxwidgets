# cljn-wxwidgets

Build native desktop windows with [ClojureNative](https://jank-lang.org) (formerly jank) and [wxWidgets](https://www.wxwidgets.org/). Change a running app from a Clojure REPL or compile it to a native executable. The 7GUIs examples run on Linux (GTK), macOS (Cocoa), and Windows (MSW). See the [macOS results](docs/research/macos-2026-12-21.md) and [Windows setup](docs/windows.md). No JVM or Qt is required.

**[Browse all seven 7GUIs examples with screenshots](examples/7guis/README.md)** · [Quickstart](#quickstart) · [Compare the two APIs](#two-ways-to-build-a-window) · [Widgets and events](#events)

<table><tr><th>Linux (GTK)</th><th>macOS (Cocoa)</th><th>Windows (MSW)</th></tr><tr>
<td><a href="examples/7guis/README.md#counter"><img src="examples/7guis/screenshots/linux/counter.png" width="383" alt="Counter with a read-only count and a Count button on Linux"></a></td>
<td><a href="examples/7guis/README.md#counter"><img src="examples/7guis/screenshots/mac/counter.png" width="383" alt="Counter with a read-only count and a Count button on macOS"></a></td>
<td><a href="examples/7guis/README.md#counter"><img src="examples/7guis/screenshots/windows/counter.png" width="383" alt="Counter with a read-only count and a Count button on Windows"></a></td>
</tr></table>

Counter shows two ways to build the same window. In the [handles version](examples/7guis/handles/counter.jank), the click handler writes the text field. In the [mounted version](examples/7guis/mounted/counter.jank), it updates an atom and the view describes what to display:

```clojure
[wx/HBox {:gap 8}
 [wx/TextCtrl {:value (str @n) :read-only true :grow 1 :align :center}]
 [wx/Button {:label "Count" :align :center
             :on {:click (fn [_] (swap! n inc))}}]]
```

- **Coming from Clojure?** `n` is an ordinary atom. The vector is data until you mount it. You choose which atoms trigger a render with `:watch [n]`.
- **Coming from wxWidgets or C++?** `wx/Button` creates a `wxButton` when called as a function. `wx/on!` binds a handler, and `wx/HBox` describes a horizontal `wxBoxSizer`. You work with integer handles instead of pointers. Native parents still own their children.

## Quickstart

On Linux or macOS, you'll need a graphical desktop, Git with Git LFS, and Nix with `nix-command` and `flakes` enabled. The development shell supplies the compiler and wxWidgets. The first build can take half an hour or more because it builds and tests ClojureNative.

### 1. Get the two checkouts

Start in a directory that can hold both repositories. The [flake](flake.nix) expects the compiler checkout **next to** `cljn-wxwidgets`, named `clojurenative-wxwidgets`. Use the support branch, which carries the [C++ cast fix](docs/upstream-issues/2026-12-20-cpp-downcast/README.md) and the macOS fixes, and initialize nested submodules.

```sh
git lfs install
git clone --recurse-submodules --branch llm-wxwidgets-macos \
  https://github.com/jasalt/clojurenative.git clojurenative-wxwidgets
git clone https://github.com/jasalt/cljn-wxwidgets.git
cd cljn-wxwidgets
nix develop
```

If you already have this repository, skip its clone and run `nix develop` from its root. Run the remaining commands inside that shell.

### 2. Open Counter

```sh
./run counter
```

Click **Count** a few times. Close the window to exit. `./run` compiles ahead of time (AOT); you can launch the resulting `./target/counter` again without rebuilding. Try `./run mounted-counter` for the same window built from a view.

### 3. Change the running app

```sh
./dev counter
```

This starts Counter with an nREPL server. Connect your editor to the port in `.nrepl-port`. Click **Count** twice, then evaluate this form without closing the window:

```clojure
(let [{:keys [button field]} @handles.counter/controls]
  (cljn-wxwidgets.core/set! button :label "+10")
  (cljn-wxwidgets.core/on! button :click
    (fn [_]
      (cljn-wxwidgets.core/set! field :value (str (swap! handles.counter/n + 10))))))
```

The next click takes the count from 2 to 12. `wx/on!` replaces the handler rather than adding a second one. In development the REPL stays alive after the last window closes. Evaluate `(handles.counter/open!)` to reopen it or `(cljn-wxwidgets.core/quit!)` to exit.

### Pick another example

Both `./run` and `./dev` accept the example names below in lowercase. Prefix any name with `mounted-` to try its declarative version, for example `./dev mounted-temperature`.

| Example | What to try | Source |
|---|---|---|
| [Counter](examples/7guis/README.md#counter) | Replace a click handler live | [Handles](examples/7guis/handles/counter.jank) · [Mounted](examples/7guis/mounted/counter.jank) |
| [Temperature](examples/7guis/README.md#temperature-converter) | Edit either field and watch the other update | [Handles](examples/7guis/handles/temperature.jank) · [Mounted](examples/7guis/mounted/temperature.jank) |
| [Flight](examples/7guis/README.md#flight-booker) | Select a return flight and enter an invalid date | [Handles](examples/7guis/handles/flight.jank) · [Mounted](examples/7guis/mounted/flight.jank) |
| [Timer](examples/7guis/README.md#timer) | Drag the duration slider while the timer runs | [Handles](examples/7guis/handles/timer.jank) · [Mounted](examples/7guis/mounted/timer.jank) |
| [CRUD](examples/7guis/README.md#crud) | Filter the list and rename a person | [Handles](examples/7guis/handles/crud.jank) · [Mounted](examples/7guis/mounted/crud.jank) |
| [Circles](examples/7guis/README.md#circle-drawer) | Draw a circle, right-click to resize it, then undo | [Handles](examples/7guis/handles/circles.jank) · [Mounted](examples/7guis/mounted/circles.jank) |
| [Cells](examples/7guis/README.md#cells) | Edit a formula and see dependent cells recalculate | [Handles](examples/7guis/handles/cells.jank) · [Mounted](examples/7guis/mounted/cells.jank) |

## Two ways to build a window

| | Handles (general API) | Mounted (declarative API) |
|---|---|---|
| Create | `(wx/Button opts parent)` | `[wx/Button opts]` in a view function |
| Arrange | `(wx/layout! panel (wx/HBox opts child …))` | Nest children inside `[wx/HBox …]` |
| Listen | `(wx/on! handle :click f)`, `wx/off!` | `:on {:click f}` |
| Update | The handler writes every affected widget | The handler changes an atom; the view derives the widgets |
| Dispose | `(wx/destroy! window)` | `(ui/unmount! app)` |

The mounted API builds on the handles API. To try either version below, start `./dev`, connect to nREPL and evaluate the following in a scratch namespace. The wx event loop is already running.

```clojure
(require '[cljn-wxwidgets.core :as wx]
         '[cljn-wxwidgets.ui :as ui])
```

### Handles: handlers write the widgets

```clojure
(defonce n (atom 0))
(def win (wx/Frame {:title "Counter"}))
(def panel (wx/Panel {} win))
(def field (wx/TextCtrl {:value (str @n) :read-only true :grow 1 :align :center} panel))
(def button (wx/Button {:label "Count" :align :center} panel))

(wx/layout! panel (wx/VBox {:padding 12} (wx/HBox {:gap 8} field button)))
(wx/layout! win (wx/VBox {:fill true} panel))
(wx/on! button :click
  (fn [_] (wx/set! field :value (str (swap! n inc)))))
(wx/fit! win)
(wx/show! win)
```

### Mounted: a view derives the widgets from state

```clojure
(defonce n (atom 0))
(defn view []
  [wx/Frame {:title "Counter"}
   [wx/Panel {}
    [wx/VBox {:padding 12}
     [wx/HBox {:gap 8}
      [wx/TextCtrl {:value (str @n) :read-only true :grow 1 :align :center}]
      [wx/Button {:label "Count" :align :center
                  :on {:click (fn [_] (swap! n inc))}}]]]]])

(def app (ui/mount! nil #'view {:watch [n] :fit true}))
(wx/show! (ui/root app))
```

Try `(reset! n 10)` at the REPL. The mounted field updates automatically. In the handles version only the click handler writes the field.

## API reference

### Constructors and operations

Everything starts from `cljn-wxwidgets.core`, aliased as `wx`. The case of a name tells what it is:

| Name | Example | Calling it | In a view vector |
|---|---|---|---|
| Widget constructor | `wx/Frame`, `wx/Button`, `wx/TextCtrl` | Creates a native widget now and returns its handle | `[wx/Button opts]` describes a widget for the renderer |
| Layout constructor | `wx/HBox`, `wx/VBox` | Returns layout **data**; creates nothing | `[wx/HBox opts & children]`, the same data |
| Operation | `wx/set!`, `wx/on!`, `wx/show!` | Acts on existing handles | Not used |

`wx/TextCtrl` corresponds to C++ `wxTextCtrl`. Each constructor is a public var with a docstring, so editors complete `wx/T…` to the available widgets.

Layouts are wxSizers, not windows. A sizer only arranges windows; it never owns them. Child widgets therefore always belong to the nearest enclosing window (`wx/Panel`, `wx/Frame`). Options that place a child in a layout (`:grow`, `:align`) are layout options, not widget properties.

### Mounting and sizing

The first argument of `ui/mount!` is the parent; `nil` mounts a top-level window. Re-rendering reuses native widgets whose type and position (or `:key`) are unchanged and writes only properties whose values changed.

A view may return `nil`: its widgets are destroyed and the mount stays. For example, a conditional dialog can have its own mount with `:show true` to show each newly created window. See [Circle Drawer](examples/7guis/mounted/circles.jank).

Use `:fit true` to size each new root to its layout and set its resize minimum before showing it. In the handles style, install a layout on the window itself and call `(wx/fit! window)` before `(wx/show! window)`.

## Events

Both styles call the same one-argument function with a plain event map, such as `{:type :edit :source 42 :value "Ada"}`. `:source` is a handle. The map is copied from the native event, so keeping it is safe.

```clojure
(defonce text (atom ""))
(defn edited! [{:keys [value]}] (reset! text value))

(wx/on! editor :edit edited!)                         ; handles
[wx/TextCtrl {:value @text :on {:edit edited!}}]      ; mounted
```

Widgets, their properties (`wx/get`, `wx/set!`, view options) and events:

| Widget | Properties | Events |
|---|---|---|
| `Frame` | `:title` | `:close` (vetoable) |
| `Grid` (plain `wxGrid`) | `:size [cols rows]`, `:cells {[col row] text}`, `:col-labels`, `:row-labels` | `:edit-start`, `:edit-end`, `:cell-edit` with `:cell` and the committed `:value` |
| `Dialog` (modeless, owned by a parent) | `:title` | `:close` (vetoable); closing destroys it |
| `Panel` | | |
| `StaticText`, `Button` | `:label` | `:click` (Button) |
| `TextCtrl` | `:value`, `:read-only`, `:invalid` | `:edit` with the text |
| `Choice`, `ListBox` | `:items`, `:selection` (index, -1 for none) | `:select` with the index |
| `Gauge` | `:range`, `:value` (0 to range) | |
| `Slider` | `:min`, `:max`, `:value` | `:change` with the value |
| `Canvas` (or any `Panel`) | | `:paint`; `:mouse-down`, `:mouse-up`, `:motion`, `:leave` with `:button` (`:left`, `:right`, `:none`), `:x`, `:y`; `:key-down` with `:key` |

Every widget has `:enabled` and `:min-size [w h]` (-1 leaves a dimension to wx), and every widget fires `:destroy`. Like other events, `:destroy` has one replaceable handler; code layered on the library (such as `ui/mount!`) registers its cleanup with `(wx/on-destroy! id key f)` instead, so an application handler never replaces it. Errors from either reach `on-error`. Writes never fire the widget's own events. A value outside its range is rejected. Range properties (`:items`, `:range`, `:min`, `:max`) are written before `:value` and `:selection`, so one update can change both. Replacing `:items` clears the selection.

A `:paint` handler draws with `(wx/paint! commands)`: `[:background "#rrggbb"]` and `[:polyline "#rrggbb" width [[x y] ...]]`. The whole list is checked before anything is drawn. The drawing surface exists only while the handler runs, so `paint!` anywhere else throws. `(wx/repaint! id)` schedules a paint. Mouse and key handlers run before wx's default handling, which still happens; a `Canvas` takes keyboard focus when clicked.

Dialogs are modeless: the event loop keeps running while one is open, so handlers, timers and REPL calls still reach the wx thread. A modal dialog would run a nested loop and block the handler that opened it. To get modal behavior, disable the owner while the dialog is open. `(wx/popup-menu! id x y labels)` shows a context menu and returns the chosen index, or nil. It blocks until the menu closes, so call it from a mouse handler.

A `Grid` writes only the cells whose text changed. An `:edit-start` handler can call `(wx/edit-text! s)` to edit something other than what the cell shows, such as a formula instead of its value. After an edit is committed or cancelled, the cell shows its `:cells` text again until the program changes `:cells`. Building needs wx's `adv` library, which `scripts/wx-flags.sh` links.

Use one style per widget, not both. `wx/on!` replaces the previous handler for that event. In a view, a changed `:on` function replaces the old one and a removed entry unsubscribes.

Helpers that ignore the event or take only its value are ordinary functions, usable in both styles:

```clojure
(defn action [f] (fn [_] (f)))
(defn on-value [f] (fn [event] (f (:value event))))

[wx/Button {:label "Count" :on {:click (action #(swap! n inc))}}]
(wx/on! editor :edit (on-value #(reset! text %)))
```

They start in the examples and become library functions only if they keep paying off.

A handler's return value is ignored. Mouse, key and other low-level events keep their native behavior (focus, caret movement, scrolling) after the handler runs. A handler stops the default only by calling an explicit operation while it runs, for example `(wx/veto! event)` to keep a window open on `:close`.

## State ownership

Each property has one owner:

- **Application:** derived from state, such as labels, enabled flags and progress.
- **Toolkit:** caret, focus, scroll and selection while the user interacts.
- **Shared:** editable values such as text. The user edits them and the application may replace them.

For shared text, the renderer compares the new value with the control's current text and writes only when they differ. It writes without generating an edit event (`ChangeValue`), so an application update never comes back as a user edit, and typing is not disrupted when the state already matches.

In mounted views, `:value` and `:selection` are controlled: every render makes the control match the view. Store each edit in state from `:edit` (or `:select`), so the view already holds what the user typed:

```clojure
[wx/TextCtrl {:value (:name @state)
              :on {:edit #(swap! state assoc :name (:value %))}}]
```

If the view passes a `:value` that ignores edits, the next render, even one caused by an unrelated atom, replaces the typed text. To leave the text to the user, omit `:value`. A property the view stops passing returns to its default (`:enabled true`, `:invalid false`, empty text).

Mounted views re-render on explicit atom watches; there is no automatic dependency tracking. A reactive layer with derived values and bindings is a later research experiment, optional for both styles.

## Lifecycle

wxWidgets allows one application per process, started once, with its event loop on the main thread. `wx/run!` starts the app, calls a setup function, starts nREPL in development, and runs the loop until quit. REPL evaluations happen on other threads; `cljn-wxwidgets` runs their wx calls on the main thread and returns the results. Closing all windows does not have to end the process during development; quitting the loop ends it.

Handles are integers. A handle becomes dead when its window is destroyed: children immediately, top-level windows once the event loop idles, as wxWidgets defers that deletion. Operations on a dead handle throw.

Timers belong to a window. `(wx/timer! owner ms f)` calls `f` with `{:type :tick :source timer-id}` every `ms` milliseconds on the wx thread (`{:once true}` for a single tick) and returns the timer id. `wx/stop-timer!` stops it, including from its own handler. A timer stops when its owner, or an ancestor of the owner, closes or is destroyed. It does not tick even while a closed frame waits for deletion. A tick is a wakeup, not a measured interval, so measure elapsed time with a clock.

## Set an example window icon on Linux/Wayland

On native Wayland, the desktop shell uses the window's app ID to find a matching `.desktop` file and reads its `Icon` entry. `wxFrame::SetIcon()` alone does not set the shell icon on Wayland. The examples share the `cljn-wxwidgets` app ID by default, so one desktop entry can give all of them the same icon.

From the repository root, build Counter with `nix develop -c ./run counter --build-only`. Then install the bundled [wxWidgets logo](assets/README.md) and a per-user desktop entry on the machine running the desktop session:

```sh
data_home="${XDG_DATA_HOME:-$HOME/.local/share}"
install -Dm644 assets/WxWidgets.svg \
  "$data_home/icons/hicolor/scalable/apps/cljn-wxwidgets-wx.svg"

mkdir -p "$data_home/applications"
printf '%s\n' \
  '[Desktop Entry]' \
  'Type=Application' \
  'Name=cljn-wxwidgets' \
  "Exec=\"$PWD/target/counter\"" \
  'Icon=cljn-wxwidgets-wx' \
  'Terminal=false' \
  > "$data_home/applications/cljn-wxwidgets.desktop"
```

The `Exec` line tells the desktop launcher to open Counter; the app ID, not the executable name, is what associates the icon with the other examples. Close and reopen the examples after installing the icon. If the shell still shows a generic icon, check the app ID while launching Counter from the repository root:

```sh
WAYLAND_DEBUG=1 GDK_BACKEND=wayland ./target/counter 2>&1 | grep set_app_id
```

The desktop filename must match the reported app ID exactly, with `.desktop` appended. To use your own 512 × 512 PNG instead, install it as `$data_home/icons/hicolor/512x512/apps/cljn-wxwidgets.png` and set `Icon=cljn-wxwidgets` in the same desktop entry.

## Scope

First target: the widgets, layouts, timers, dialogs, painting and grid needed for 7GUIs, on Linux/GTK, macOS/Cocoa, and Windows/MSW. Deferred: generated bindings for all of wxWidgets, custom C++ subclasses, AUI docking, XRC, OpenGL, web views and printing.

## Development and testing

From the repository root in `nix develop`:

```sh
./dev smoke     # JIT: check wx header loading and UTF-8 conversion
./run smoke     # AOT: build and run target/smoke
./run-tests     # full suite: under Xvfb on Linux, on the desktop on macOS
```

On macOS, test windows flash on screen, and the focus and real-keyboard checks (`scenarios`, `typing`) need the app to become active. Both passed manual testing but failed in a background shell without an active window ([details](docs/research/macos-2026-12-21.md#why-focus-fails)). Tests set `CLJN_WX_ASSERTS=stderr`, which prints failed wx checks to stderr instead of a modal alert.

See [tooling](docs/plan.md#tooling) for compiler changes and build troubleshooting. The [C++ bridge](src/cljn_wxwidgets/native.hpp) connects wxWidgets to [the handles API](src/cljn_wxwidgets/core.jank). The [mounted renderer](src/cljn_wxwidgets/ui.jank) uses those same calls.

## Project affiliation

cljn-wxwidgets is an independent community project. It is not affiliated with ClojureNative or Clojure.

It is a sibling of [cljn-qt](https://github.com/jasalt/cljn-qt), not a port. The projects share 7GUIs domain logic but have separate toolkit implementations.

## Documents

- [Development plan](docs/plan.md): architecture decisions and phases
- [7GUIs comparison](docs/research/comparison.md): criteria and scenarios for comparing with `cljn-qt`
- [Comparison results, 2026-12-20](docs/research/comparison-results-2026-12-20.md): matched cases, evidence and timings against `cljn-qt`
- [macOS results, 2026-12-21](docs/research/macos-2026-12-21.md): suite status on wxOSX and differences from wxGTK
- [Native-boundary spike](docs/research/spikes/2026-12-20-native-boundary/README.md): what plain `cpp/` interop can and cannot do with wx
- [7GUIs examples](examples/7guis/README.md): domain rules shared (by manual copy) with `cljn-qt`
