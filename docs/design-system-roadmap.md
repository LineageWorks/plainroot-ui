# Typography, icons, and shared component roadmap

This note records the next shared UI work for PlainrootDE. Material 3 is a
behavior and design reference; components should be adapted for desktop,
keyboard-first interaction, and the Plainroot project boundaries.

## Typography and font ownership

### Current state

- `plainroot-render` shapes one font per run and supports OpenType variation
  axes. The caller currently owns fallback and font selection.
- `plainroot-ui` accepts one text font when a UI context is created. Its theme
  has a base font size and line-height multiplier, but no named type roles.
- Showcase and consumer applications locate and load font files themselves.

### Direction

1. `plainroot-toolkit` will resolve fonts using the host's font configuration
   and the active language/script. Fontconfig stays private to toolkit; no
   Fontconfig objects or host paths enter public APIs.
2. `plainroot-ui` will accept an owned/copied font set with ordered fallback
   faces and will split text into fallback-safe shaped runs. `plainroot-render`
   remains renderer-neutral and keeps its single-font-per-run contract.
3. Add a semantic typography scale to `plainroot-ui`: display, headline,
   title, body, and label, each with large, medium, and small roles. Components
   use roles (buttons use label-large); body styles remain comfortable for
   longer reading. Preserve the existing font-size API as the compatibility
   default while consumers migrate.
4. The settings service may later persist a preferred UI family. It stores the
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
so applications do not depend on font internals. The icon widget currently
requires a caller-supplied accessible name. Icon buttons and support for
decorative icons inside named controls remain follow-up work because the
current accessibility contract has no decorative-child state.

Keep the registry small and stable at first. Add Filled or Rounded styles only
when a consumer needs them. Treat icon rendering and icon buttons as separate
concerns: an icon can be decorative, informational, or part of an interactive
control. Icon buttons need a tooltip or accessible name, visible focus, hover
and pressed feedback, and a desktop-sized hit target. Do not require each
consumer to install or find a symbol font independently.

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
| Sheets | Generic modal and side-panel compositions exist in consumers | Defer a shared bottom/side sheet API until a desktop consumer establishes presentation and dismissal needs. |
| Date/time pickers | Gregorian calendar and minute-precision time views with localized month, weekday, period, and mode labels; inclusive date bounds; dial/text entry; and keyboard navigation | Consumers provide locale labels, first weekday, and date limits. Compose the focusable picker views inside the generic modal foundation when modal presentation is appropriate. Use `plainroot-core` for local date/time conversion and timezone policy; the picker itself selects a civil date or wall-clock time without timezone ownership. |

## Delivery order

1. Define the font-set and fallback contract, then add semantic typography
   roles and migrate shared widgets to those roles.
2. Bundle the curated icon subset with its license and expose a semantic icon
   widget with accessible labels.
3. Add showcase coverage for cards, assist/filter/suggestion/input chips,
   icon-button states, and FAB forms. Cards, chips, icon buttons, and FABs
   now have examples.
4. Add the general action menu and tooltip, then progress indicators and
   snackbar. All four are implemented in `plainroot-ui` and shown in the
   toolkit showcase; toolkit owns snackbar deadlines per window.
5. Add badges as a small composition primitive. Dot and labeled badges now
   have API and showcase coverage. Rich tooltips now support a title and
   wrapped supporting text. Nested and scrolling menus now have UI APIs and
   showcase coverage. Reusable alert and confirmation dialogs now have toolkit
   APIs and showcase coverage. Continue with shared sheet APIs as consumer
   needs establish stable behavior. Date/time picker views
   use the consumer-supplied locale contract and are demonstrated in modal
   form by the toolkit showcase. The showcase uses `plainroot-core` for its
   local initial date and time; the shared picker remains independent of
   timezone policy.

## Remaining component sequence

The remaining components are ordered by how much existing UI behavior they
need to extend:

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
5. Shared bottom and side sheets: define presentation and dismissal behavior
   after the existing consumer compositions have been exercised.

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
a visible scrollbar; Up/Down and Home/End keep the focused item in view.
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
loop, so the UI library does not own an application timer.

Date pickers can display Gregorian, Islamic Civil, or Hebrew calendar months.
The selected value remains a Gregorian civil date; ICU supplies alternate
calendar conversion, month arithmetic, and localized month/year headings.
Consumers continue to supply localized weekday labels and the locale's first
weekday. Pickers support optional today highlighting and inclusive
minimum/maximum Gregorian dates. Left/Right and Up/Down move the focused day,
Home/End move to the week's first/last day, Page Up/Down changes month, and
Shift+Page Up/Down changes year. Enter or Space selects the focused date. In
RTL layouts the calendar columns and previous/next month affordances follow the
logical direction. Time pickers select wall-clock times to minute precision;
they offer a dial and text-entry mode, 12/24-hour display, localized period and
mode labels, arrow-key adjustment, and numeric-key entry. Both picker views are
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
