# Changelog

## Unreleased

- Keep a visible keyboard focus target in view when resizing reflows
  content inside a scroll area.

- Expose a chart accessibility role for custom plots.

- Expose visible character bounds for text fields and text areas as they scroll.

- Name F1 through F12 and Insert in the focused-widget input contract.
- Support direct accessible text editing through the standard field and area edit path.
- Keep keyboard focus in the visible alternative when nested responsive views
  switch and cancel drag selections as soon as layout hides their area.
- Expose visible rich-text character geometry to accessibility clients.
- Apply explicit accessibility Expand and Collapse actions to disclosures and
  dropdowns and reject unsupported actions on ordinary controls.
- Let custom rendered viewports expose visible text ranges together with their
  text and caret for screen-reader review.
- Expose the active sortable table header to accessibility bridges.
- Keep the active sortable table header in view during keyboard navigation
  and when assistive technology activates it.
- Resolve all four margins in one stylesheet lookup during widget layout.
- Keep tooltips within the active dialog or sheet and let Escape dismiss it
  even when a tooltip is visible.
- Let custom rendered containers expose read-only text and caret position to
  assistive technologies.
- Expose a text-area selection callback for input navigation and explicit
  selection changes, including accessibility actions.
- Outline the focused list option so keyboard navigation distinguishes it
  from the filled, selected option.
- Publish caret and selection changes from vertical text navigation to
  accessibility clients, including Page Up and Page Down.
- Rich text can follow each paragraph's direction for display and selection.
- Replace plain text in a wrapping rich-text widget in one operation.
- Size dropdowns to fit the selected label, indicator, and focus outline when
  the layout has room.
- Preserve the requested trailing edge of horizontal scroll areas through
  resize, including right-to-left breadcrumb strips.
