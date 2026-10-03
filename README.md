# lattice-ui

`lattice-ui` is the shared widget and UI foundation for LatticeDesktop
applications. It is implemented in C++ behind a versioned C ABI. Vulkan and
Wayland remain in their own libraries and are not exposed by the UI headers.
The `lattice-toolkit` layer provides application bootstrap, windowing, dialogs,
event-loop integration, and coordination across these libraries.

The current foundation provides:

- built-in light, dark, and high-contrast semantic theme snapshots;
- theme validation and semantic color lookup;
- horizontal and vertical linear layout in logical units;
- emission of themed surfaces and text into `lattice-render` command lists;
- retained box, label, button, single-line text field, checkbox, switch, radio
  group, list box, slider, numeric stepper, search/password fields, multiline
  text area, and form-field widgets with flex layout, theme snapshots,
  pointer hit testing, tab focus, keyboard activation/editing, and accessibility
  role/name/state queries;
- in-window modal overlays with a dimmed backdrop, modal input routing,
  Escape handling, and focus restoration when dismissed;
- context v2 font options that pass OpenType variation axes through to
  `lattice-render` and the rendering backend.

Text fields support UTF-8 insertion, cursor movement, drag selection,
double-click word selection, deletion, and bounded byte length. Checkboxes
and switches toggle with Space/Enter or a pointer click. Sliders support
pointer positioning and arrow-key increments; numeric steppers support pointer
buttons and arrow-key increments. List boxes use arrow keys to move and select
one option. Password fields render a mask instead of their text. Form fields
can display an error message and expose their invalid state through the
accessibility query. Text areas support multiline
editing, vertical cursor movement, word-wise drag after double-click, and
line-wise drag after triple-click;
radio groups use arrow keys to move and select. `lattice-toolkit` translates
XKB keysyms into UTF-8 for ordinary text entry. Dead-key composition, IME, and
clipboard operations remain future input capabilities.

Widget input is expressed as backend-neutral events; applications translate
Wayland events and provide logical coordinates. Text currently follows
`lattice-render`'s single-font, single-script run contract. Applications remain
responsible for paragraph bidi, font fallback, line breaking, and shaping
across runs. The current Wayland/Vulkan showcase demonstrates the UI foundation
as a consumer of `lattice-toolkit`. It exercises application bootstrap and
window integration, so its long-term home is the toolkit repository;
`lattice-ui` should keep only a UI-only widget gallery or rendering harness.
See
[the roadmap](../lattice-docs/lattice-toolkit-roadmap.md).

The planned input model treats keyboard navigation as a primary interaction
path, with visible focus and keyboard access to every action. Pointer clicks
and text selection are supported alongside keyboard selection; compositor-
provided touchpad gestures supplement both and always have a non-gesture
alternative.

## Build

Install `lattice-render` and make its pkg-config file available, then build
with Meson:

```sh
meson setup builddir --prefix=/usr
meson compile -C builddir
meson install -C builddir
```

Consumers can depend on the `lattice-ui` Meson/pkg-config module and include
`<lattice/ui/ui.h>` or `<lattice/ui/widgets.h>` from C, or
`<lattice/ui/ui.hpp>` from C++.

### Build against the lattice-render checkout

For development in the LatticeDesktop project family, Meson can resolve
`lattice-render` directly from its uninstalled build metadata. Build render,
then configure UI with Meson's `pkg_config_path` option pointing to render's
`meson-uninstalled` directory:

```sh
meson compile -C ../lattice-render/build
meson setup builddir --prefix=/usr \
  -Dpkg_config_path="$(realpath ../lattice-render/build/meson-uninstalled)"
meson compile -C builddir
```

For an existing UI build directory, update the option with
`meson configure builddir -Dpkg_config_path="$(realpath ../lattice-render/build/meson-uninstalled)"`.
After changing render sources, rebuild render and UI; no install step is needed.

## Wayland showcase

The optional `lattice-ui-showcase` executable demonstrates the current UI
library in a real Wayland toplevel rendered through `lattice-gfx-vulkan`. It
uses `lattice-toolkit` for application bootstrap, windows, input,
and rendering; it owns only its UI composition. The About dialog demonstrates
the UI library's in-window modal behavior, and the theme switch exercises live
theme changes. The modal API is kept separate from native window relationships
so the toolkit can later offer a transient-window presentation where a
compositor supports it.

Build the shared libraries first, then build the showcase against their
uninstalled Meson metadata:

```sh
meson compile -C ../lattice-render/build
meson compile -C ../lattice-wayland/builddir
meson compile -C ../lattice-gfx-vulkan/build
meson setup builddir --prefix=/usr \
  -Dpkg_config_path="$(realpath ../lattice-render/build/meson-uninstalled)"
meson compile -C builddir
meson setup ../lattice-toolkit/builddir --prefix=/usr \
  -Dpkg_config_path="$(realpath builddir/meson-uninstalled),$(realpath ../lattice-wayland/builddir/meson-uninstalled),$(realpath ../lattice-gfx-vulkan/build/meson-uninstalled),$(realpath ../lattice-render/build/meson-uninstalled)"
meson compile -C ../lattice-toolkit/builddir
meson setup build-showcase --prefix=/usr -Dbuild_showcase=true \
  -Dpkg_config_path="$(realpath ../lattice-toolkit/builddir/meson-uninstalled),$(realpath builddir/meson-uninstalled),$(realpath ../lattice-wayland/builddir/meson-uninstalled),$(realpath ../lattice-gfx-vulkan/build/meson-uninstalled),$(realpath ../lattice-render/build/meson-uninstalled)"
meson compile -C build-showcase
./build-showcase/lattice-ui-showcase
```

The showcase is not installed by the Meson target. An alternate font file may
be passed as its first argument; the default is DejaVu Sans from `/usr/share`.
