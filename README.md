# cljn-wxwidgets

wxWidgets library for [ClojureNative](https://jank-lang.org) (formerly jank). The handles and mounted APIs implement all seven 7GUIs tasks: Counter, Temperature Converter, Flight Booker, Timer, CRUD, Circle Drawer and Cells. See the [development plan](docs/plan.md), [7GUIs comparison protocol](docs/research/comparison.md) and [shared domain rules](examples/7guis/README.md).

With the [sibling ClojureNative checkout](docs/plan.md#tooling) in place, check wx header loading and UTF-8 conversion on Linux:

```sh
nix develop
./dev           # Hello window with nREPL (.nrepl-port)
./run           # Hello window as a standalone AOT binary
./dev smoke     # JIT
./run smoke     # AOT, builds target/smoke
./run-tests     # AOT under Xvfb
./dev counter   # or temperature, flight
./run mounted-counter  # or mounted-temperature, mounted-flight
```

In `./dev`, close the last window and evaluate `(cljn-wxwidgets.hello/open!)` over nREPL to open another. `(cljn-wxwidgets.core/quit!)` exits the process. In `./run`, closing the last window exits.

It is a sibling of [`cljn-qt`](../cljn-qt), not a port. It keeps the REPL workflow, integer handles, plain-data values and the two programming styles, but uses wxWidgets concepts (sizers, event binding, deferred destruction) rather than recreating Qt's reflection. It has no Qt dependency and no shared backend abstraction.

## Project affiliation

cljn-wxwidgets is an independent community project. It is not affiliated with ClojureNative or Clojure.

## Set an example window icon on Linux/Wayland

On native Wayland, the desktop shell uses the window's app ID to find a matching `.desktop` file and reads its `Icon` entry. `wxFrame::SetIcon()` alone does not set the shell icon on Wayland. The examples share the `cljn-wxwidgets` app ID by default, so one desktop entry can give all of them the same icon.

From the repository root, build Counter with `nix develop -c ./run counter --build-only`. Then install a 512 × 512 PNG of your own and a per-user desktop entry (replace `/path/to/your-icon.png`):

```sh
data_home="${XDG_DATA_HOME:-$HOME/.local/share}"
install -Dm644 /path/to/your-icon.png \
  "$data_home/icons/hicolor/512x512/apps/cljn-wxwidgets.png"

mkdir -p "$data_home/applications"
printf '%s\n' \
  '[Desktop Entry]' \
  'Type=Application' \
  'Name=cljn-wxwidgets' \
  "Exec=\"$PWD/target/counter\"" \
  'Icon=cljn-wxwidgets' \
  'Terminal=false' \
  > "$data_home/applications/cljn-wxwidgets.desktop"
```

The `Exec` line tells the desktop launcher to open Counter; the app ID, not the executable name, is what associates the icon with the other examples. Close and reopen the examples after installing the icon. If the shell still shows a generic icon, check the app ID while launching Counter from the repository root:

```sh
WAYLAND_DEBUG=1 GDK_BACKEND=wayland ./target/counter 2>&1 | grep set_app_id
```

The desktop filename must match the reported app ID exactly, with `.desktop` appended.

To make a composite icon locally, put your PNG at `tmp/cljn-logo-transparent.png` and run `./scripts/compose-logo.sh` with ImageMagick 7 installed (or run `nix shell nixpkgs#imagemagick -c ./scripts/compose-logo.sh`). The script fits both logos within 80% of a transparent 512 × 512 canvas, anchoring the local PNG at the top left and layering the [wxWidgets logo](assets/README.md) at the bottom right. Use the generated `tmp/cljn-wxwidgets.png` as the icon in the install command above. The [ClojureNative logo source](https://jank-lang.org/img/logo-transparent.png) is linked for reference; neither that PNG nor the composite is bundled.

## Three kinds of name

Everything starts from `cljn-wxwidgets.core`, aliased as `wx`. The case of a name tells what it is:

| Name | Example | Calling it | In a view vector |
|---|---|---|---|
| Widget constructor | `wx/Frame`, `wx/Button`, `wx/TextCtrl` | Creates a native widget now and returns its handle | `[wx/Button opts]` describes a widget for the renderer |
| Layout constructor | `wx/HBox`, `wx/VBox` | Returns layout **data**; creates nothing | `[wx/HBox opts & children]`, the same data |
| Operation | `wx/set!`, `wx/on!`, `wx/show!` | Acts on existing handles | Not used |

`wx/TextCtrl` corresponds to C++ `wxTextCtrl`. Each constructor is a public var with a docstring, so editors complete `wx/T…` to the available widgets.

Layouts are wxSizers, not windows. A sizer only arranges windows; it never owns them. Child widgets therefore always belong to the nearest enclosing window (`wx/Panel`, `wx/Frame`). Options that place a child in a layout (`:grow`, `:align`) are layout options, not widget properties.

## Two ways to build a window

| | Handles (general API) | Mounted (declarative API) |
|---|---|---|
| Create | `(wx/Button opts parent)` | `[wx/Button opts]` in a view function |
| Arrange | `(wx/layout! panel (wx/HBox opts child …))` | Nest children inside `[wx/HBox …]` |
| Listen | `(wx/on! handle :click f)`, `wx/off!` | `:on {:click f}` |
| Update | The handler writes every affected widget | The handler changes an atom; the view derives the widgets |
| Dispose | `(wx/destroy! window)` | `(ui/unmount! app)` |

The mounted API is a layer on the handles API: everything the renderer does is available as ordinary calls. Both examples assume a running app (see [lifecycle](#lifecycle)) and these requires:

```clojure
(require '[cljn-wxwidgets.core :as wx]
         '[cljn-wxwidgets.ui :as ui])
```

### Handles: handlers write the widgets

```clojure
(defonce n (atom 0))
(def win (wx/Frame {:title "Counter"}))
(def panel (wx/Panel {} win))
(def field (wx/TextCtrl {:value (str @n) :read-only true} panel))
(def button (wx/Button {:label "Count"} panel))

(wx/layout! panel (wx/HBox {:gap 8 :padding 12} field button))
(wx/on! button :click
  (fn [_] (wx/set! field :value (str (swap! n inc)))))
(wx/show! win)
```

### Mounted: a view derives the widgets from state

```clojure
(defonce n (atom 0))
(defn view []
  [wx/Frame {:title "Counter"}
   [wx/Panel {}
    [wx/HBox {:gap 8 :padding 12}
     [wx/TextCtrl {:value (str @n) :read-only true}]
     [wx/Button {:label "Count" :on {:click (fn [_] (swap! n inc))}}]]]])

(def app (ui/mount! nil #'view {:watch [n]}))
(wx/show! (ui/root app))
```

The first argument of `ui/mount!` is the parent; `nil` mounts a top-level window. Here `(reset! n 10)` at the REPL also updates the field. In the handles version the click handler is the only code that writes it. Re-rendering reuses native widgets whose type and position (or `:key`) are unchanged, and writes only properties whose values changed. A view may return `nil`: its widgets are destroyed and the mount stays, so a conditional dialog is its own mount (`(ui/mount! owner #(when open? [wx/Dialog ...]) {:watch [state] :show true})`). With `:show true` each window the mount creates is shown, including one created again later. Use `:fit true` to size each new root to its layout and set its resize minimum before showing it. In the handles style, install a layout on the window itself and call `(wx/fit! window)` before `(wx/show! window)`.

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

## Scope

First target: the widgets, layouts, timers, dialogs, painting and grid needed for 7GUIs, on Linux/GTK. macOS follows once Linux works. Deferred: generated bindings for all of wxWidgets, custom C++ subclasses, AUI docking, XRC, OpenGL, web views and printing.

## Documents

- [Development plan](docs/plan.md): architecture decisions and phases
- [7GUIs comparison](docs/research/comparison.md): criteria and scenarios for comparing with `cljn-qt`
- [Comparison results, 2026-12-20](docs/research/comparison-results-2026-12-20.md): matched cases, evidence and timings against `cljn-qt`
- [Native-boundary spike](docs/research/spikes/2026-12-20-native-boundary/README.md): what plain `cpp/` interop can and cannot do with wx
- [7GUIs examples](examples/7guis/README.md): domain rules shared (by manual copy) with `cljn-qt`
