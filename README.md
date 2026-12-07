# plainroot-ui

`plainroot-ui` is the shared widget and UI foundation for PlainrootDE
applications. It is implemented in C++ behind a versioned C ABI. Vulkan and
Wayland remain in their own libraries and are not exposed by the UI headers.
The `plainroot-toolkit` layer provides application bootstrap, windowing, dialogs,
event-loop integration, and coordination across these libraries.

The current foundation provides:

- built-in light, dark, and high-contrast semantic theme snapshots;
- versioned theme contracts, theme validation, and semantic color lookup;
- a customizable logical-unit spacing scale, with V1 themes mapped from their
  existing base spacing value;
- horizontal and vertical linear layout in logical units, with horizontal
  widget rows following inline direction in RTL;
- single-child padding and alignment containers;
- equal-column and width-adaptive grids with content-sized rows,
  insertion-order overlays, and wrapping row layouts;
- horizontal or vertical split panes with minimum sizes, a draggable divider,
  arrow-key resizing, and programmatic ratio access;
- emission of themed surfaces and text into `plainroot-render` command lists;
- scroll areas that clip one child, support wheel and Page Up/Down scrolling,
  expose programmatic offsets, and keep keyboard focus visible;
- raster image widgets with contain, cover, and stretch fitting over borrowed
  renderer-owned image resources;
- a semantic Material Symbols Outlined icon catalog with its small font subset
  bundled in the library, separate from application text fonts;
- retained box, label, button, single-line text field, checkbox, switch, radio
  group, list box, dropdown, slider, numeric stepper, search/password fields,
  multiline text area, and form-field widgets with flex layout, theme snapshots,
  pointer hit testing, tab focus, keyboard activation/editing, and accessibility
  role/name/state queries;
- reusable Material 3-inspired lists and list items, with padded one-line rows,
  direction-aware leading/trailing content, and inset dividers;
- titled disclosures with an optional trailing header action, an accessible
  expanded state, and focus returning to the header when the body closes;
- single-line labels that replace overflowing text with a shaped ellipsis and
  clip glyph drawing to their assigned logical bounds;
- raised, flat, and outlined button styles; split buttons with separate primary
  and secondary actions; and horizontal, single-selection button groups;
- in-window modal overlays, bottom sheets, and logical-start/end side sheets with a
  dimmed backdrop, modal input routing, Escape handling, animated sheet
  dismissal, and focus restoration when dismissed;
- theme-scaled title-large labels, container minimum sizes, and semantic surface
  defaults for composed components such as the Toolkit app bar;
- context v2 font options that pass OpenType variation axes through to
  `plainroot-render` and the rendering backend.

Text fields support UTF-8 insertion, cursor movement, drag selection,
double-click word selection, deletion, and bounded byte length. A password
field masks its content and returns an empty clipboard selection. Checkboxes
and switches toggle with Space/Enter or a pointer click. Buttons default to the
raised accent style with a single drop shadow, and can use flat or outlined
presentation. Their labels are centered by default; regular and split buttons
can opt into logical start or end alignment for scannable list entries. Outlined
buttons use a higher-contrast two-logical-unit border and surface fill. Rounded
widget surfaces inherit the theme's control radius;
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
accessibility query. Text areas support multiline editing, soft wrapping,
optional one-based line numbers in a leading gutter, vertical cursor
movement, wheel and Page Up/Down scrolling through
their visible lines, a draggable scrollbar thumb when content overflows,
word-wise drag after double-click, and line-wise drag after triple-click. Tab
inserts a literal tab displayed at the next four-column stop; Shift+Tab moves
focus backward and Ctrl+Tab moves focus forward. A text area wraps at its
available width by default. Use `plainroot_ui_text_area_set_wrap_column_v1`
to limit wrapping and show a column guide. Reflow preserves UTF-8 bytes and
selection offsets. Line numbers follow explicit newlines. Radio groups use arrow keys to
move and select. `plainroot-toolkit` translates
XKB keysyms into UTF-8 for ordinary text entry and routes copy, cut, and paste
through the Wayland clipboard. XKB compose sequences and dead keys work in
editable controls. On compositors supporting text-input-v3, fields and text
areas display transient preedit text and apply committed edits. Password fields
mask preedit and exclude their contents from surrounding-text snapshots. Carets
and selection highlights follow shaped text direction, including RTL text.

In an open action menu or dropdown, type a label prefix to focus and reveal a matching row. Repeating the first character cycles through matching enabled rows. Drag the scrollbar thumb or click its track to browse independently of keyboard focus.

Detached action menus can follow a view's lifetime with
`plainroot_ui_menu_set_owner_v1` (0.34.31). The owner can be the trigger,
the view, or a parent menu. The popup keeps its own anchor and layout.
Destroying the owner removes the menu tree and closes an active popup.

### Asynchronous complete-paragraph analysis

Large virtual text views can opt a text area into background analysis for V3
complete-paragraph summaries. Install
`plainroot_ui_context_set_text_analysis_wakeup_v1` before requesting those
summaries. Its callback runs on the analysis worker thread and should only post
or signal work to the UI owner's event loop. On that owner thread, call
`plainroot_ui_context_dispatch_text_analysis_v1` before requesting a redraw.
Until analysis finishes, the text area lays out its visible line independently;
dispatch replaces that provisional layout with the reusable paragraph-range
layout. Analysis results are keyed to the text area's document identity and
revision, paragraph byte base, and shaping context. Edits, document replacement,
widget removal, and context shutdown cancel or discard stale work.

Each UI context uses one analysis worker. It accepts at most four queued jobs
and one MiB of queued paragraph source, gives an active renderer analysis up to
32 MiB of modeled scratch, and retains up to 33 MiB of analysis cache. The
renderer currently limits a complete paragraph summary to 256 KiB. These are
per-context worker limits, not a bound on total process memory; font data,
allocator overhead, UI/source storage, and in-flight ICU work are outside those
figures. An ICU operation already underway cannot be interrupted. Keep viewport
and process-memory measurements in the consuming application before using this
path to justify a larger document-open limit.

Dropdowns reuse list-box options and values. Their natural width includes the
selected label, padding, indicator, and focus outline. They open below the control when
the list fits and otherwise use the side with more room. Long lists scroll
within the window.
Arrow keys keep the focused option visible, and the wheel scrolls the popup
under the pointer. Enter, Space, or a click selects an option. Escape and
outside clicks dismiss the popup. A context keeps at most one dropdown open
and exposes its expanded state through the accessibility query.

Read-only code blocks use a selectable rich text child with unwrapped lines.
The viewport handles keyboard paging and preserves source order with a
left-to-right base direction by default. A host can localize the accessible
name and still retrieve the borrowed text widget.

Progress indicators publish accessibility value changes and publish a busy
state change when switching between determinate and indeterminate. Linear fill
begins at the reading direction's start edge. Reduced motion stops the
indeterminate animation while keeping the indicator visible.

Tooltips follow their anchor in window coordinates, including inside a scaled
scroll viewport. Escape dismisses a visible tooltip and keeps focus on its
anchor. Dot and labeled badges stay within the viewport when their anchor
corner is visible at its edge.

The bundled icon registry supports stable names through
`plainroot_ui_icon_name_v1` and `plainroot_ui_icon_from_name_v1`. Icon
buttons and floating action buttons fit their native face inside the
parent allocation so the pointer target follows the visible control.

Layout composition includes boxes, padding, alignment, equal-column and
width-adaptive grids, overlays, wrapping rows, split panes, and scroll areas.
An adaptive box can base horizontal placement on measured child widths with
`plainroot_ui_adaptive_box_set_fit_v1`. In that mode fixed children retain
their natural width and flexible children can reflow down to their minimum.
`plainroot_ui_padding_set_insets_v1` updates spacing around a mounted child
while preserving its keyboard focus and anchored popups.
Grid children fill equal-width columns and are placed in insertion order. An
adaptive grid chooses the largest column count that fits its minimum column
width and configured maximum, then reflows wrapped content to those cell widths.
Grid placement follows the active layout direction while child and keyboard
traversal order stays in insertion order. Wrap children follow the inline
direction and form additional rows within the available width. A toolbar
groups related controls on a padded Material surface and uses the same
wrapping behavior. The optional end slot aligns the final child to the logical
end of its row. Add a container there to keep related controls together. Give
the toolbar an accessible name and label its icon buttons with their actions.
Overlay children
share the container bounds and later children paint above earlier ones. Padding
and alignment each contain one child. Split panes contain two children and keep
their requested ratio subject to the configured minimum sizes when space
permits. View switchers host alternate view trees, and tabs provide a first
tabbed view container for settings pages and wizards. A tabs widget owns
labeled page containers; Left/Right changes the active page and Tab moves
between the tab strip and controls in that page.

Custom render callbacks append commands to a temporary UI-owned list. UI
re-emits those commands in painter's order with their clips intersected with
the widget bounds and the active parent viewport. Fractional clip coordinates
remain logical floats for the renderer's scale/scissor conversion; drawing
cannot spill into scrollbar gutters or outside a partially visible scroll
child. Command strings and arrays are copied and text layouts retained through
the public render command API. Return zero to reject the callback's drawing;
use a rectangle for a local background because target-wide clear commands are
not supported in a widget callback. Do not retain the temporary list.

Applications can compose custom controls on ordinary widgets. Install optional
pointer/key, committed-text, and scroll callbacks with
`plainroot_ui_widget_set_input_callbacks_v1`; widgets with input or text
callbacks join keyboard focus traversal. A callback runs on the UI owner thread
and returns an event-handling result. Unhandled key and pointer events continue
through built-in navigation and widget behavior. `HANDLED_NO_DEFAULT` consumes
an event without allowing toolkit defaults such as clipboard routing; this is
useful when a virtual control cannot represent its full selection in the
currently visible widget text. Scroll deltas are offered from the hit widget up
its parent chain before built-in scroll areas. The event and committed-text
pointers are borrowed for the callback only, and the application owns the
callback data lifetime. Pair this with a custom render
callback for virtual controls such as document views. An accessibility role
override changes only the role reported to accessibility clients; it does not
change layout, painting, or built-in interaction.

Alignment containers interpret horizontal START and END logically, following
the effective text direction of the container. Vertical START and END remain
top and bottom. Prefer this shared behavior over manually swapping alignment
values in RTL consumers.

Accessibility queries expose widget roles, names, states, supported values,
bounds, and ordered tree traversal to the owning application. Contexts provide
stable node IDs and a pollable queue for tree, focus, state, value, and
announcement changes. Actions can focus, activate, or adjust a supported range
through the same widget behavior used by normal input. The platform-neutral APIs in
`plainroot/ui/accessibility.h` expose active window and modal surfaces,
password-safe text and selection, and the contents of tables, rich text links
and calendars. The toolkit publishes these semantics on the Linux AT-SPI bus.
Applications can override fallback names from the `plainroot-ui` gettext domain
with a localized product caption. See the
[PlainrootDE accessibility roadmap](../plainroot-docs/plainroot-accessibility-roadmap.md).

Keyboard focus indicators use the theme's semantic focus color and retain at
least a two-logical-unit stroke. Focus order skips disabled, hidden, destroyed,
and zero-size controls. Shift+Tab moves backward. Composite radio, list, and
button groups use one Tab stop, with arrow keys for choices and Home/End for
the first or last enabled choice. Ctrl+Left/Right move by word in text fields
and text areas; Ctrl+Home/End move to document boundaries. Single-line fields
clip their contents and scroll horizontally to follow the caret. In text
areas, Page Up/Down moves both the caret and viewport. Shift extends the
selection. Tab always advances focus and is not inserted into a text area.
In a scroll area with keyboard navigation enabled, arrows scroll and
Home/End move to the ends of the primary scroll range.

### Spacing and theme contract

Theme V2 adds named spacing tokens while preserving the V1 theme and ABI.
Defaults use a four-unit base step: `SPACE_1` is 4 logical units, `SPACE_2` is
8, `SPACE_3` is 12, `SPACE_4` is 16, `SPACE_6` is 24, `SPACE_8` is 32, and
`SPACE_12` is 48. `SPACE_0` is zero. Applications can adjust these values in
their theme, then query them with `plainroot_ui_theme_spacing_v2` or
`plainroot_ui_context_spacing_v2` for layout gaps and padding. Token values must
remain nondecreasing. The `SPACE_2` value is also used as the compatibility
spacing value for existing widgets. Built-in component dimensions are
Material-inspired logical-unit defaults: buttons are at least 40 units high,
single-line fields and dropdowns 56, and list options, checkbox/radio rows,
switch rows, sliders, and tab headers provide at least a 48-unit interaction
target. One-line `ListItem` rows use a 56-unit minimum height, 16-unit
horizontal insets, 8-unit vertical insets, and a 12-unit content gap. `List`
draws an inset outline-variant divider between adjacent rows. Add `ListItem`
children to a `List`, then compose ordinary widgets inside each row; in RTL
layouts their child order mirrors so trailing actions remain at the logical end.
Control padding uses the named spacing tokens and follows the active theme
scale.

The Toolkit small app bar composes a label using
`PLAINROOT_UI_LABEL_TITLE_LARGE`, sets a 64-unit minimum height, and applies the
theme's `SURFACE` role. These are UI-level primitives: labels can use body or
title-large typography, containers can specify a minimum natural size, and a
container's default surface role can be overridden by a stylesheet. Logical
START sheets mirror to the right in RTL; logical END sheets mirror to the left.

V1 contexts continue to derive the scale from `theme.spacing`. V3 context
options accept a V2 theme directly, and `plainroot_ui_context_set_theme_v2`
updates an existing context while retaining its widget tree. Padding is an
explicit four-edge value. Stylesheet V3 adds per-widget outer margins; parent
layout gaps remain the simplest way to set consistent space between siblings.

Theme V3 adds the Material 3 semantic roles, including primary/on-primary,
their containers, secondary and tertiary pairs, error, surface families,
outlines, inverse colors, fixed colors, shadow, scrim, and surface tint. Its
first nine color slots project onto the V1 API so existing controls continue
to work. `plainroot_ui_context_create_v4` and
`plainroot_ui_context_set_theme_v3` accept the full role set. The CSS variables
`--plainroot-color-primary` and `--plainroot-color-on-primary` are canonical;
`--plainroot-color-accent` and `--plainroot-color-on-accent` remain aliases for
older stylesheets.

Generated theme bundles can embed a versioned `ui_theme` snapshot containing
all semantic colors, theme metrics, and the spacing scale. Consumers can pass
the bundle JSON or the snapshot object to `plainroot_ui_theme_parse_json_v1`;
the parser validates the complete value before returning a theme suitable for
`plainroot_ui_context_set_theme_v3`.

Theme V4 adds a motion scheme identifier without changing the V3 theme ABI.
The built-in schemes are `standard` and `expressive`; each exposes fast,
default, and slow spring tokens for spatial changes and visual effects through
`plainroot_ui_theme_motion_token_v1`. Spatial tokens are for position, size,
and shape. Effects tokens are for properties such as color and opacity. The
token values follow Material 3's published Compose spring values. Theme V4
JSON parsing accepts an optional `motion_scheme` string and defaults it to
`standard` when absent.

UI context V5 accepts a Theme V4 snapshot, and
`plainroot_ui_context_set_theme_v4` updates a live context with its motion
scheme and policy. Existing context versions keep their standard motion
default.

Theme V5 adds product status colors alongside the Material 3 roles:
success, warning, and info each provide foreground and container pairs.
Danger is an alias for Material 3's existing error roles, so themes do not
carry a duplicate danger palette. These three status groups are Plainroot
extensions rather than standard Material 3 roles. Use
`plainroot_ui_theme_default_v5`, `plainroot_ui_theme_color_v5`, and
`plainroot_ui_context_set_theme_v5` to create, query, and apply them;
`plainroot_ui_theme_parse_json_v3` reads the optional `status_colors`
snapshot member. Older snapshots without that member keep working and receive
built-in defaults. Context V7 accepts Theme V5 directly.

Stylesheets can reference the status roles with
`--plainroot-color-danger`, `--plainroot-color-success`,
`--plainroot-color-warning`, and `--plainroot-color-info`, plus each role's
`on-*`, `*-container`, and `on-*-container` companions. Danger aliases
error and its existing on/error-container roles.

`motion_scale` is defined as a duration multiplier: 1 is normal speed, values
above 1 are slower, values between 0 and 1 are faster, and 0 means snap to the
target. `reduced_motion` suppresses nonessential spatial and repeating motion;
essential state feedback remains visible without movement. These fields are
the policy inputs consumed by the spring evaluator below; they do not animate
widgets by themselves.

`<plainroot/ui/motion.h>` provides a deterministic scalar spring evaluator and
the context animation advance API. Tabs use it to glide the Material selection
indicator between pages. It also provides a deterministic transition timeline
for fade, fade-through, crossfade, and shared-axis patterns. Callers select
enter/exit, axis, direction, easing, and an optional duration; `begin` can
retarget or reverse from the current progress, and `cancel` preserves that
progress. Defaults are 150 ms for fade and 300 ms for other patterns, with the
theme motion scale applied to the duration. Reduced motion and zero scale
complete immediately, including when reduced motion is enabled mid-transition.
This evaluator is independent of widgets and rendering; it does not yet draw
subtree opacity or translation. The toolkit advances context animations from
its compositor paced loop, requests redraws while they move, and stops when
they settle.

### Text area colors

Use `plainroot_ui_text_area_set_color_ranges_v1` to attach semantic colors
to end-exclusive UTF-8 ranges in the current text. The text area paints those
colors from the active theme while preserving glyph positioning, caret
locations, and selected text colors. An edit clears the old ranges so an
application can replace them with results for the new text.

### Declarative style rules

`<plainroot/ui/style.h>` provides an in-memory, versioned stylesheet contract.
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
`--plainroot-color-*` and `--plainroot-space-*`; for example,
`--plainroot-color-primary` maps to the Material primary role and
`--plainroot-space-4` resolves through the context spacing scale.

```c
plainroot_ui_style_declarations_v1 declarations = {0};
declarations.struct_size = sizeof(declarations);
declarations.property_mask = PLAINROOT_UI_STYLE_CORNER_RADIUS;
declarations.corner_radius = 12.0f;

plainroot_ui_style_rule_v1 rule = {0};
rule.struct_size = sizeof(rule);
rule.widget_role = PLAINROOT_UI_WIDGET_BUTTON;
rule.classes_utf8 = "rounded";
rule.classes_length = 7;
rule.declarations = declarations;
plainroot_ui_context_set_style_rules_v1(context, &rule, 1);
plainroot_ui_widget_set_style_classes_v1(button, "rounded", 7);
```

V2 rules use `plainroot_ui_style_rule_v2` and
`plainroot_ui_style_declarations_v2`; they preserve the V1 declarations in the
`base` member and add the layout and surface properties. Padding and gaps are
logical units. Padding applies to padding and callout containers; gap replaces
the container's configured sibling spacing. Surface roles override the
background fill of built-in controls and containers. Borders use the selected
semantic color, width, and widget corner radius. Hover state follows the
hit-tested pointer target and bubbles through its widget ancestors. Disabled
state is available for rule matching, and `plainroot_ui_widget_set_enabled_v1`
makes a widget and its subtree skip pointer and keyboard interaction.

For a fixed-size preview, call `plainroot_ui_scroll_area_set_content_size_v1`
on a two-axis scroll area. Its child retains the requested logical dimensions
as the host window resizes. The centered child scrolls when it exceeds the
available bounds. Descendant responsive views and CSS media conditions use
the fixed size. Pass zero for both dimensions to restore natural sizing.
Use `plainroot_ui_scroll_area_set_content_scale_v1` to zoom the fixed content
without changing its layout. A scale of zero fits it inside the available
viewport up to actual size. For overlays and drag targets that use window
coordinates, query `plainroot_ui_widget_visual_bounds_v1`.

`plainroot_ui_context_set_stylesheet_v1` accepts a small CSS subset and maps it
onto the same versioned rules. It supports a single role selector, `*`, any
number of `.class` selectors, and state selectors from `:hover`, `:focus`,
`:active`, `:disabled`, `:enabled`, `:checked`, `:selected`, `:invalid`, and
`:expanded`. Class selectors on one rule all have to match. Supported
declarations are `color`, `background-color`, `border-color`, `border-width`,
`border-radius`, `padding`, `margin`, and `gap`. Padding adds space inside a
container; margin reserves space outside a widget in its parent's layout.
Color values use a semantic variable
such as `var(--plainroot-color-primary)`; lengths accept nonnegative numbers with
optional `px` or one of the `--plainroot-space-*` variables. Padding and margin
follow the one-to-four value CSS shorthand. Spacing tokens follow a 4-unit
base step: 0, 4, 8, 12, 16, 24, 32, and 48 logical units by default.

The loader supports comments, ordinary rule blocks, and bounded nested
`@media` blocks. Media conditions support width and height in logical UI units,
joined with `and`: CSS-style `(min-width: 600px)` and `(max-width: 839px)`
features, plus relational forms such as `(width >= 840px)` and
`(height < 480px)`. The min/max features follow CSS inclusive bounds; relational
comparators retain their stated strict or inclusive behavior. Nested media
depth is limited to four and a stylesheet may contain at most 4096 rules and
1 MiB of source. Media rules use the same logical viewport matcher as
`responsive_view`, so both respond to the current window content size without
device detection. Use `responsive_view` when the structure must change and
media rules when only styles change.

Stylesheets can assign Material 3 typography to labels with `font-role` and a
semantic token such as `var(--plainroot-type-title-large)`. Supported roles are
`display-*`, `headline-*`, `title-*`, `body-*`, and `label-*`, each with its
large, medium, or small size. `body-large` is the compatibility body role.
Typography may vary by media query, but is rejected in state selectors so
hover and focus cannot unexpectedly reflow content.

For visual state feedback, CSS supports a per-widget `opacity` target from 0
through 1 and one `transition` property for `opacity`. Durations use
`--plainroot-motion-duration-short` (150 ms), `-medium` (300 ms), or `-long`
(500 ms). Optional easing tokens are `--plainroot-motion-easing-standard`,
`-decelerate`, `-accelerate`, and `-linear`. These target changes use the UI's
existing transition timeline and honor theme motion scale and reduced motion.
Only opacity is animated; layout geometry and arbitrary CSS animation are not
supported.

The subset does not implement comma selector lists, combinators, inheritance,
arbitrary CSS colors, custom property definitions, orientation or preference
features, general transition lists, keyframes, or SCSS. Invalid or unsupported
syntax leaves the existing stylesheet in place. Theme updates re-resolve color
and spacing variables from the current context.

```css
.card {
  background-color: var(--plainroot-color-surface-container);
  border-radius: 12px;
  padding: var(--plainroot-space-4);
}
button.primary:hover {
  color: var(--plainroot-color-on-primary);
  background-color: var(--plainroot-color-primary);
}
label.page-title { font-role: var(--plainroot-type-title-large); }
button.action {
  opacity: 1;
  transition: opacity var(--plainroot-motion-duration-short);
}
button.action:hover { opacity: 0.88; }
@media (min-width: 600px) and (max-width: 839px) {
  .card { padding: var(--plainroot-space-6); }
}
```

The toolkit showcase demonstrates themed surfaces and hover, focus, pressed,
and disabled states using the stylesheet loader.

Widget input is expressed as backend-neutral events; applications translate
Wayland events and provide logical coordinates. Applications forward pointer
axis deltas with `plainroot_ui_context_handle_scroll_v1`; scroll areas and text
areas consume them at the pointer position. Text layout delegates shaping and
font fallback to `plainroot-render` when the context has an ordered font set.
Within a script the renderer chooses a face per extended grapheme cluster,
keeping combining marks and joined emoji together. The toolkit discovers system faces using the active language and
passes them into UI contexts. Applications remain responsible for line
breaking and paragraph composition. Plain UI text runs containing
Arabic-script characters are explicitly shaped as Arabic, including when a
Latin product name appears earlier in the same string. Mixed-direction
paragraph ordering remains the application's responsibility. The application showcase lives in
`plainroot-toolkit`, which owns bootstrap, window integration, input routing,
and rendering coordination. See
[the roadmap](../plainroot-docs/plainroot-toolkit-roadmap.md).

Keyboard navigation is a primary interaction path, with visible focus and
keyboard access to controls. Pointer clicks, text selection, and pointer-based
scrolling complement keyboard operation. Compositor-provided touchpad gestures
remain a future optional Wayland capability; keyboard and pointer alternatives
are available for navigation and scrolling.

## Build

Install `plainroot-render` and make its pkg-config file available, then build
with Meson:

```sh
meson setup builddir --prefix=/usr
meson compile -C builddir
meson install -C builddir
```

Consumers can depend on the `plainroot-ui` Meson/pkg-config module and include
`<plainroot/ui/ui.h>`, `<plainroot/ui/widgets.h>`, or `<plainroot/ui/style.h>` from C,
or `<plainroot/ui/ui.hpp>` from C++.

### Build against the plainroot-render checkout

For development in the PlainrootDE project family, Meson can resolve
`plainroot-render` directly from its uninstalled build metadata. Build render,
then configure UI with Meson's `pkg_config_path` option pointing to render's
`meson-uninstalled` directory:

```sh
meson compile -C ../plainroot-render/build
meson setup builddir --prefix=/usr \
  -Dpkg_config_path="$(realpath ../plainroot-render/build/meson-uninstalled)"
meson compile -C builddir
```

For an existing UI build directory, update the option with
`meson configure builddir -Dpkg_config_path="$(realpath ../plainroot-render/build/meson-uninstalled)"`.
After changing render sources, rebuild render and UI; no install step is needed.

## Application showcase

The Wayland/Vulkan showcase is part of `plainroot-toolkit` because it demonstrates
application lifecycle, windowing, event routing, rendering, and UI composition.
See the toolkit README for build instructions. `plainroot-ui` remains
independently buildable with `plainroot-render` as its only library dependency.

## License

Copyright © 2026 Alexei Nasra. This project is licensed under the GNU Lesser General Public License, version 3 or any later version. See [LICENSE](LICENSE) and [COPYING](COPYING).
