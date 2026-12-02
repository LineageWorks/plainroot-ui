# Typography, icons, and shared component roadmap

This note records the next shared UI work for PlainrootDE. Material 3 is a
behavior and design reference; components should be adapted for desktop,
keyboard-first interaction, and the Plainroot project boundaries.

## Typography and font ownership

### Current state

- `plainroot-render` accepts an ordered font set, resolves bidi and script
  runs, and first checks whether a face covers each complete run. With mixed
  coverage, it switches faces at grapheme boundaries and shapes adjacent
  graphemes using the same face together. A grapheme missing from every face
  uses the primary face. Weight, tracking, and line height are supported by
  the versioned text layout API.
- `plainroot-ui` accepts an ordered, copied font set and exposes the Material 3
  display, headline, title, body, and label roles. Buttons and menu items use
  label-large sizing. The render text-run V2 API now supports variable-font
  weight, grapheme-cluster letter spacing, and line height, and the named UI
  roles apply their size, weight, tracking, and line-height metrics.
- `plainroot-toolkit` resolves system fonts through Fontconfig and selects
  language/script-aware faces for UI contexts. Fontconfig stays private to
  toolkit; no Fontconfig objects or host paths enter public APIs.

### Direction

1. Done: add versioned text-run and paragraph typography options and wire them
   to the named Material 3 typography roles.
2. Done: the renderer shapes bidi/script runs and applies the UI's ordered font
   fallback set. Keep this with shaping and bidi resolution in `plainroot-render`;
   `plainroot-ui` supplies font preferences and owns widget text behavior.
   Complete runs and bounded paragraph layouts both use grapheme-safe fallback.
3. The settings service may later persist a preferred UI family. It stores the
   preference, while toolkit resolves installed faces and script fallbacks.
   The UI theme snapshot stays data-only and does not load fonts itself.

Use the system UI sans family by default rather than hard-coding an application
font path. Make family preferences explicit and allow script fallback; a
single Latin-oriented font is not an adequate default for Arabic, Hebrew, or
other scripts. Font bytes and face indices passed into `plainroot-ui` must be
copied or held through a clearly documented immutable handle.

## Icon system

Use a separate icon font channel from body and label typography. The initial
curated Material Symbols Outlined subset is bundled into `plainroot-ui` and
identified by the upstream font and subset SHA-256 hashes in
`data/icons/README.md`. Expose semantic icon identifiers (for example `home`,
`search`, `settings`, `close`, `more`), not raw Unicode private-use codepoints,
so applications do not depend on font internals. Named icons and icon buttons
require a caller-supplied accessible name. The V2 icon API also supports
decorative artwork that remains visible while omitted from accessibility
traversal.

Keep the registry small and stable at first. Add Filled or Rounded styles only
when a consumer needs them. Treat icon rendering and icon buttons as separate
concerns: an icon can be decorative, informational, or part of an interactive
control. Icon buttons require an accessible name, visible focus, hover and
pressed feedback, and a desktop-sized hit target. A tooltip can supplement the
name but must not replace it. Do not require each consumer to install or find a
symbol font independently.

Material Symbols are available under Apache 2.0 and expose variable fill,
weight, grade, and optical-size axes. Keep the upstream license and attribution
with the bundled subset. See the [Material Symbols guide](https://developers.google.com/fonts/docs/material_symbols).

## Component collection audit

| Component | Current support | Recommendation |
| --- | --- | --- |
| Cards | Named elevated, filled, and outlined content container with theme spacing and shape; shown in the toolkit showcase | Keep cards non-interactive and compose their content from existing widgets. |
| Chips | Assist, filter, suggestion, and input chips with action callbacks, filter selection state, removable-token behavior, accessibility state, keyboard/pointer activation, and RTL-aware wrapping | Keep chip groups compact and use input chips for committed values that can be removed. |
| Icon buttons / FAB | Bundled semantic icon catalog, standard and checked toggle icon buttons, plus standard, large, and extended FABs are implemented with accessible names, keyboard/pointer activation, state layers, primary-container colors, and RTL-aware icon placement. Tooltips supplement their accessible names. | Use FABs for a screen's primary action. Standard and large forms are square 56/96-unit targets with 24/36-unit icons; extended is 56 units high with a 24-unit icon, 8-unit icon-label gap, and 16-unit horizontal insets. |
| Menus | Dropdown provides value selection; general action menus support anchored and pointer-positioned popups, nested submenus, constrained scrolling, dismissal, keyboard navigation, and RTL-aware placement | Keep dropdown for choosing a value. Use a submenu for a second level of related actions and cap long menus when the available space is limited. |
| Tooltips | Delayed, inverse-surface tooltips appear on pointer hover or keyboard focus; simple and rich forms supplement accessible names | Use the rich form for a concise title and wrapped supporting text; keep tooltip content non-interactive. |
| Progress indicators | Linear and circular determinate/indeterminate indicators with determinate accessibility values and reduced-motion behavior | Keep progress tied to real task state; use determinate values when the amount of work is known. |
| Snackbar | Inverse-surface message overlay, optional action, Escape/manual dismissal, and toolkit-owned 1–60 second deadlines or persistent display | Keep messages brief and non-blocking; show one per window and replace the current message when another is shown. |
| Badge / loading | Dot and labeled badges adorn existing widgets at the logical top-end, use tertiary theme roles, expose a localized accessibility description, and do not affect layout or hit targets | Use badges for concise counts or status; prefer progress indicators for ongoing work rather than a generic spinner API. |
| Dialogs | Generic modal foundation in `plainroot-ui`; toolkit provides reusable alert and confirmation compositions with localized content, action callbacks, and dismissal callbacks | Keep application lifecycle and presentation in `plainroot-toolkit`; consumers own localized copy and choose Escape/backdrop dismissal policy. |
| Sheets | Toolkit presents modal bottom and logical start/end sheets with coordinated focus, dismissal, animation, and callbacks; the showcase demonstrates bottom and end sheets | Keep the shared API and refine sizes, drag dismissal, and responsive behavior from consumer feedback. |
| Date/time pickers | Gregorian, Islamic Civil, and Hebrew calendar views and minute-precision time views with localized labels, inclusive bounds, dial/text entry, and keyboard navigation | Consumers can override the context locale's calendar labels and first weekday. Consumers supply period labels, mode labels, and any date or time limits. Compose the focusable picker views inside the generic modal foundation when modal presentation is appropriate. |

## Remaining design-system work

- Done: decorative icon support through the versioned icon API. V2 lets a
  decorative icon remain visible while omitting it from accessibility
  traversal; named icons retain their existing accessible name requirement.
- Shared sheet sizing now adapts to compact, medium, and expanded window
  widths. Compact sheets use edge-to-edge placement with 24-unit content
  insets; wider windows use 24- or 32-unit outer margins and cap bottom/side
  sheet widths at 640/420 units. V2 sheet presentation also offers opt-in
  handle-based drag dismissal. Gestures that begin in content remain owned by
  its widgets, so scrollable content keeps its normal pointer behavior.
- High-contrast theme application now preserves its dedicated focus color;
  regression coverage checks the emitted focus ring. Tests with custom light,
  dark and high-contrast palettes also verify the disabled button foreground
  and fill opacities and the invalid field outline and error message colors.

## Delivered component work

The low-dependency component sequence is implemented. The following list
records those deliveries and the remaining sheet refinement:

1. Badges (implemented): a visual adornment over an existing widget, with no
   new layout or input behavior.
2. Rich tooltips (implemented): extend the current delayed surface with a
   concise title and wrapped supporting text. Tooltip content stays
   non-interactive.
3. Nested and scrolling menus (implemented): submenu chains open on hover,
   pointer activation, or the direction arrow key; long menus can set a maximum
   height and scroll with wheel input while keyboard focus stays visible.
4. Reusable alert and confirmation compositions (implemented in
   `plainroot-toolkit`): consumers provide translated titles, messages, and
   action labels; the toolkit composes and presents the modal with focus,
   action, dismissal, and RTL behavior.
5. Refine shared bottom and side sheets with responsive sizing and optional
   interactive dismissal based on consumer feedback.

Before each component is implemented, review its current Material 3 guidance
and document the desktop adaptation, state behavior, keyboard operation,
accessibility contract, and RTL behavior in its API and showcase example.

Chips use a 32-unit visual face within a 40-unit desktop target so pointer and
focus interaction remains comfortable. Each chip is an independent Tab stop;
wrapping sets follow the logical leading edge in RTL. Filter chips expose their
selected state and render a leading checkmark. Unselected filter chips use a
transparent fill, on-surface-variant label, and outline-variant border; the
selected state uses the secondary container. All chip types and interaction
states use the MD3 small corner shape; outlined assist and unselected filter
chips retain that rounded shape. Assist and suggestion chips are actions. Input
chips represent committed values and use a trailing close icon. Clicking the
close target or activating a focused chip with Enter, Space, Backspace, or
Delete invokes the consumer's removal callback; the consumer owns model and
widget-tree updates. The close target moves to the visual left edge in RTL.

Action menus are detached overlays so they can open from any control or at a
logical pointer position. Menu items use a 48-unit minimum height, keyboard
focus moves with Up/Down and Home/End, Enter activates, Space activates on key
release, Escape closes, and Tab closes before moving focus onward. Clicking
outside dismisses the popup. Anchored menus align to the logical start edge in
RTL and flip above the anchor when the lower edge has insufficient room.
Nested menus open beside their parent item, prefer the inline direction, and
flip to the opposite side when needed. Hover and pointer activation open a
submenu; the arrow key toward it opens the submenu from the keyboard, while the
opposite arrow key or Escape returns to its parent. Escape closes the root
menu when no submenu is open. A menu maximum height enables wheel scrolling and
a draggable scrollbar. Arrow keys, Home/End, and label-prefix search reveal
the focused item. The same interactions work in dropdowns.
Tooltips appear after a 500 ms pause on pointer hover or keyboard focus and use
the inverse surface color roles. Simple tooltip text supplements the
accessible name. Rich tooltips add a concise title and wrapped supporting text;
both forms align content to the logical start edge, remain non-interactive, and
supplement rather than replace the accessible name.

Progress indicators support normalized determinate values, standard and wavy
visual styles, and indeterminate motion for both linear and circular shapes.
Indeterminate indicators can pause and resume while preserving their visual
phase. The public style enum leaves room to add treatments without changing
widget creation. Reduced motion keeps indeterminate indicators static, while
accessibility snapshots report a busy state and expose a value only when the
indicator is determinate. Snackbars sit above the window content, use inverse
surface colors, preserve the user's existing focus, and can expose one action.
Their action, Escape, manual dismissal, or a toolkit-owned deadline removes the
message. Persistent snackbars use a zero timeout and require an action or
explicit dismissal. The toolkit expires each window's snackbar on its event
loop, so the UI library does not own an application timer. Showing a new
snackbar queues one polite announcement tagged with the snackbar node; refreshing
the same visible instance does not repeat it.

Date pickers can display Gregorian, Islamic Civil, or Hebrew calendar months.
The selected value remains a Gregorian civil date; ICU supplies alternate
calendar conversion, month arithmetic, and localized month/year headings.
When the caller omits the label arrays, ICU supplies the Gregorian month and
weekday labels from the context language at creation. The caller can also use
the locale's first weekday. Pickers support optional today highlighting and inclusive
minimum/maximum Gregorian dates. Left/Right and Up/Down move the focused day,
Home/End move to the week's first/last day, Page Up/Down changes month, and
Shift+Page Up/Down changes year. Enter or Space selects the focused date. In
RTL layouts the calendar columns and previous/next month affordances follow the
logical direction. Time pickers select wall-clock times to minute precision;
they offer a dial and text-entry mode, 12/24-hour display, localized period and
mode labels, arrow-key adjustment, and numeric-key entry. Inclusive time limits
apply to programmatic setters, keyboard input, and dial selection. When the
user picks an hour with fewer than 60 selectable minutes, the selected minute
moves to the nearest permitted minute in that hour. The dial accepts each
minute and dims unavailable labels. Both picker views are
single Tab stops, expose their selected value to accessibility snapshots, and
can be composed into the generic modal foundation. They do not choose a
timezone or convert local times to instants; consumers use `plainroot-core`
when their feature needs that policy. See the [Material 3 date picker](https://m3.material.io/components/date-pickers/overview)
and [Material 3 time picker](https://m3.material.io/components/time-pickers/overview)
guidance.

## Material 3 references

- [Typography roles and readability](https://m3.material.io/styles/typography/applying-type)
- [Cards](https://m3.material.io/components/cards)
- [Chips](https://m3.material.io/components/chips)
- [Icon buttons](https://m3.material.io/components/icon-buttons)
- [Floating action buttons](https://m3.material.io/components/floating-action-button/overview)
- [Menus](https://m3.material.io/components/menus)
- [Tooltips](https://m3.material.io/components/tooltips)
- [Progress indicators](https://m3.material.io/components/progress-indicators/overview)
- [Snackbar](https://m3.material.io/components/snackbar/overview)
- [Date picker](https://m3.material.io/components/date-pickers/overview)
- [Time picker](https://m3.material.io/components/time-pickers/overview)
