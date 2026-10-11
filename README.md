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
spacing value for existing widgets. Built-in component dimensions are
Material-inspired logical-unit defaults: buttons are at least 40 units high,
single-line fields and dropdowns 56, and list options, checkbox/radio rows,
switch rows, sliders, and tab headers provide at least a 48-unit interaction
target. Control padding uses the named spacing tokens and follows the active
theme scale.

V1 contexts continue to derive the scale from `theme.spacing`. V3 context
options accept a V2 theme directly, and `lattice_ui_context_set_theme_v2`
updates an existing context while retaining its widget tree. Padding is an
explicit four-edge value. Stylesheet V3 adds per-widget outer margins; parent
layout gaps remain the simplest way to set consistent space between siblings.

Theme V3 adds the Material 3 semantic roles, including primary/on-primary,
their containers, secondary and tertiary pairs, error, surface families,
outlines, inverse colors, fixed colors, shadow, scrim, and surface tint. Its
first nine color slots project onto the V1 API so existing controls continue
to work. `lattice_ui_context_create_v4` and
`lattice_ui_context_set_theme_v3` accept the full role set. The CSS variables
`--lattice-color-primary` and `--lattice-color-on-primary` are canonical;
`--lattice-color-accent` and `--lattice-color-on-accent` remain aliases for
older stylesheets.

### Declarative style rules

`<lattice/ui/style.h>` provides an in-memory, versioned stylesheet contract.
Applications assign whitespace-separated classes to widgets and replace a
context's ordered rule list. Rules can match a widget role, all listed classes,
and selected accessibility states. More specific matches win; later rules win
when specificity is equal. Rule data and strings are copied, so callers may
release them after the API call.

The V1 style contract supports semantic text-color roles and per-widget
corner radius. V2 adds semantic surface and border colors, border width,
four-edge padding, and a shared layout gap. V3 adds per-widget outer margins.
Color roles resolve through the
context's current theme, so changing appearance colors updates styled widgets
without rebuilding the rule list. CSS custom-property lookups expose the
current values as
`--lattice-color-*` and `--lattice-space-*`; for example,
`--lattice-color-primary` maps to the Material primary role and
`--lattice-space-4` resolves through the context spacing scale.

```c
lattice_ui_style_declarations_v1 declarations = {0};
declarations.struct_size = sizeof(declarations);
declarations.property_mask = LATTICE_UI_STYLE_CORNER_RADIUS;
declarations.corner_radius = 12.0f;

lattice_ui_style_rule_v1 rule = {0};
rule.struct_size = sizeof(rule);
rule.widget_role = LATTICE_UI_WIDGET_BUTTON;
rule.classes_utf8 = "rounded";
rule.classes_length = 7;
rule.declarations = declarations;
lattice_ui_context_set_style_rules_v1(context, &rule, 1);
lattice_ui_widget_set_style_classes_v1(button, "rounded", 7);
```

V2 rules use `lattice_ui_style_rule_v2` and
`lattice_ui_style_declarations_v2`; they preserve the V1 declarations in the
`base` member and add the layout and surface properties. Padding and gaps are
logical units. Padding applies to padding and callout containers; gap replaces
the container's configured sibling spacing. Surface roles override the
background fill of built-in controls and containers. Borders use the selected
semantic color, width, and widget corner radius. Hover state follows the
hit-tested pointer target and bubbles through its widget ancestors. Disabled
state is available for rule matching, and `lattice_ui_widget_set_enabled_v1`
makes a widget and its subtree skip pointer and keyboard interaction.

`lattice_ui_context_set_stylesheet_v1` accepts a small CSS subset and maps it
onto the same versioned rules. It supports a single role selector, `*`, any
number of `.class` selectors, and state selectors from `:hover`, `:focus`,
`:active`, `:disabled`, `:enabled`, `:checked`, `:selected`, `:invalid`, and
`:expanded`. Class selectors on one rule all have to match. Supported
declarations are `color`, `background-color`, `border-color`, `border-width`,
`border-radius`, `padding`, `margin`, and `gap`. Padding adds space inside a
container; margin reserves space outside a widget in its parent's layout.
Color values use a semantic variable
such as `var(--lattice-color-primary)`; lengths accept nonnegative numbers with
optional `px` or one of the `--lattice-space-*` variables. Padding and margin
follow the one-to-four value CSS shorthand. Spacing tokens follow a 4-unit
base step: 0, 4, 8, 12, 16, 24, 32, and 48 logical units by default.

The loader supports comments and ordinary rule blocks. It does not implement
comma selector lists, combinators, inheritance, arbitrary CSS colors, custom
property definitions, media queries, or SCSS. Invalid or unsupported syntax
leaves the existing stylesheet in place. Theme updates re-resolve color and
spacing variables from the current context. Typography, transitions, and
per-side borders are not part of this subset.

```css
.card {
  background-color: var(--lattice-color-surface-container);
  border-radius: 12px;
  padding: var(--lattice-space-4);
}
button.primary:hover {
  color: var(--lattice-color-on-primary);
  background-color: var(--lattice-color-primary);
}
```

The toolkit showcase demonstrates themed surfaces and hover, focus, pressed,
and disabled states using the stylesheet loader.

Widget input is expressed as backend-neutral events; applications translate
Wayland events and provide logical coordinates. Applications forward pointer
axis deltas with `lattice_ui_context_handle_scroll_v1`; scroll areas and text
areas consume them at the pointer position. Text currently follows
`lattice-render`'s single-font, single-script run contract. Applications remain
responsible for paragraph bidi, font fallback, line breaking, and shaping
across runs. Plain UI text runs containing Arabic-script characters are
explicitly shaped as Arabic, including when a Latin product name appears
earlier in the same string. Mixed-direction paragraph ordering remains the
application's responsibility. The application showcase lives in
`lattice-toolkit`, which owns bootstrap, window integration, input routing,
and rendering coordination. See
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
