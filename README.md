# lattice-ui

`lattice-ui` is the shared widget and UI foundation for LatticeDesktop
applications. It is implemented in C++ behind a versioned C ABI. Vulkan and
Wayland remain in their own libraries and are not exposed by the UI headers.
The `lattice-toolkit` layer provides application bootstrap, windowing, dialogs,
event-loop integration, and coordination across these libraries.

The current foundation provides:

- built-in light, dark, and high-contrast semantic theme snapshots;
- versioned theme contracts, theme validation, and semantic color lookup;
- a customizable logical-unit spacing scale, with V1 themes mapped from their
  existing base spacing value;
- horizontal and vertical linear layout in logical units;
- single-child padding and alignment containers;
- equal-column grids with content-sized rows, insertion-order overlays, and
  wrapping row layouts;
- horizontal or vertical split panes with minimum sizes, a draggable divider,
  arrow-key resizing, and programmatic ratio access;
- emission of themed surfaces and text into `lattice-render` command lists;
- scroll areas that clip one child, support wheel and Page Up/Down scrolling,
  expose programmatic offsets, and keep keyboard focus visible;
- raster image widgets with contain, cover, and stretch fitting over borrowed
  renderer-owned image resources;
- retained box, label, button, single-line text field, checkbox, switch, radio
  group, list box, dropdown, slider, numeric stepper, search/password fields,
  multiline text area, and form-field widgets with flex layout, theme snapshots,
  pointer hit testing, tab focus, keyboard activation/editing, and accessibility
  role/name/state queries;
- raised, flat, and outlined button styles; split buttons with separate primary
  and secondary actions; and horizontal, single-selection button groups;
- in-window modal overlays with a dimmed backdrop, modal input routing,
  Escape handling, and focus restoration when dismissed;
- context v2 font options that pass OpenType variation axes through to
  `lattice-render` and the rendering backend.

Text fields support UTF-8 insertion, cursor movement, drag selection,
double-click word selection, deletion, and bounded byte length. Checkboxes
and switches toggle with Space/Enter or a pointer click. Buttons default to the
raised accent style with a single drop shadow, and can use flat or outlined
presentation. Outlined buttons use a higher-contrast two-logical-unit border
and surface fill. Rounded widget surfaces inherit the theme's control radius;
applications can set or reset a per-widget radius in logical units. Built-in
themes use an eight-unit control corner radius.
Split buttons
invoke the primary action from the main segment and the secondary action from
the trailing menu segment; Down invokes that secondary action from the
keyboard. Button groups expose one selected value, use a single Tab stop, and
change selection with arrow keys. Sliders support
pointer positioning and arrow-key increments; numeric steppers support pointer
buttons and arrow-key increments. List boxes use arrow keys to move and select
one option. Password fields render a mask instead of their text. Form fields
can display an error message and expose their invalid state through the
accessibility query. Text areas support multiline
editing, vertical cursor movement, wheel and Page Up/Down scrolling through
their visible lines, a draggable scrollbar thumb when content overflows,
word-wise drag after double-click, and line-wise drag after triple-click;
radio groups use arrow keys to move and select. `lattice-toolkit` translates
XKB keysyms into UTF-8 for ordinary text entry. Dead-key composition, IME, and
clipboard operations remain future input capabilities.

Dropdowns reuse list-box options and values. They open below the control,
support pointer selection, arrow-key navigation, Enter/Space activation, Escape,
and outside-click dismissal. A context keeps at most one dropdown open, and the
expanded state is available through the accessibility query.

Layout composition includes boxes, padding, alignment, equal-column grids,
overlays, wrapping rows, split panes, and scroll areas. Grid children fill
equal-width columns and are placed in insertion order; wrap children flow
left-to-right and form additional rows within the available width. Overlay
children share the container bounds and later children paint above earlier
ones. Padding and alignment each contain one child. Split panes contain two
children and keep their requested ratio subject to the configured minimum
sizes when space permits. View switchers host alternate view trees, and tabs
provide a first tabbed view container for settings pages and wizards. A tabs
widget owns labeled page containers; Left/Right changes the active page and
Tab moves between the tab strip and controls in that page.

### Spacing and theme contract

Theme V2 adds named spacing tokens while preserving the V1 theme and ABI.
Defaults use a four-unit base step: `SPACE_1` is 4 logical units, `SPACE_2` is
8, `SPACE_3` is 12, `SPACE_4` is 16, `SPACE_6` is 24, `SPACE_8` is 32, and
`SPACE_12` is 48. `SPACE_0` is zero. Applications can adjust these values in
their theme, then query them with `lattice_ui_theme_spacing_v2` or
`lattice_ui_context_spacing_v2` for layout gaps and padding. Token values must
remain nondecreasing. The `SPACE_2` value is also used as the compatibility
spacing value for existing widgets.

V1 contexts continue to derive the scale from `theme.spacing`. V3 context
options accept a V2 theme directly, and `lattice_ui_context_set_theme_v2`
updates an existing context while retaining its widget tree. Padding remains
an explicit four-edge value; parent layout gaps are the standard way to add
space between siblings, so a separate margin widget is not part of this
contract.

`<lattice/ui/style.h>` adds copied, ordered style rules. Rules can match a
widget role, one optional class name, and required or forbidden state bits.
Later matching rules override earlier values. The first contract supports
semantic theme color roles, surface and border colors, border width, corner
radius, four-edge padding on padding/callout containers, and layout gaps.
Hover is derived from the last logical pointer position. Widgets can be
disabled with `lattice_ui_widget_set_enabled_v1`; disabled widgets leave
pointer and keyboard navigation and expose the disabled accessibility state.
This is an in-memory styling API, not a CSS parser. A future CSS adapter can
translate declarations to these stable widget and theme properties.

Widget input is expressed as backend-neutral events; applications translate
Wayland events and provide logical coordinates. Applications forward pointer
axis deltas with `lattice_ui_context_handle_scroll_v1`; scroll areas and text
areas consume them at the pointer position. Text currently follows
`lattice-render`'s single-font, single-script run contract. Applications remain
responsible for paragraph bidi, font fallback, line breaking, and shaping
across runs. The application showcase lives in `lattice-toolkit`, which owns
bootstrap, window integration, input routing, and rendering coordination. See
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
`<lattice/ui/ui.h>`, `<lattice/ui/widgets.h>`, or `<lattice/ui/style.h>` from C,
or `<lattice/ui/ui.hpp>` from C++.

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

## Application showcase

The Wayland/Vulkan showcase is part of `lattice-toolkit` because it demonstrates
application lifecycle, windowing, event routing, rendering, and UI composition.
See the toolkit README for build instructions. `lattice-ui` remains
independently buildable with `lattice-render` as its only library dependency.

## License

Copyright © 2026 Alexei Nasra. This project is licensed under the GNU Lesser General Public License, version 3 or any later version. See [LICENSE](LICENSE) and [COPYING](COPYING).
