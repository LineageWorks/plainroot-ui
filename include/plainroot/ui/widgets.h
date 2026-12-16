/**
 * @file
 * @brief Built-in widget construction, configuration, interaction, and text-area queries.
 */

#ifndef PLAINROOT_UI_WIDGETS_H
#define PLAINROOT_UI_WIDGETS_H

#include <plainroot/ui/ui.h>
#include <plainroot/ui/theme.h>
#include <plainroot/core/datetime.h>
#include <plainroot/render/text.h>
#include <plainroot/render/text_bidi_source_prototype.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct plainroot_ui_context plainroot_ui_context;
typedef struct plainroot_ui_widget plainroot_ui_widget;

/** Called from a text-analysis worker after an async paragraph result is ready.
 * Use it only to wake or post work to the UI's owner event loop. user_data
 * remains caller-owned and must outlive the UI context. */
typedef void (*plainroot_ui_text_analysis_wakeup_fn_v1)(void *user_data);

/** Custom retained drawing hook. The callback runs during UI emission on the
 * UI thread and appends commands to a temporary list owned by UI. Do not retain
 * the list. UI intersects each command's clip with the assigned widget bounds
 * and enclosing scroll/container clips, preserving fractional coordinates.
 * Target-wide CLEAR_COLOR commands are rejected; draw a rectangle for a local
 * background. A zero return rejects the callback's drawing. */
typedef int (*plainroot_ui_widget_render_fn)(
    void *user_data, const plainroot_ui_rect_v1 *bounds,
    const plainroot_ui_theme_v1 *theme,
    plainroot_render_command_list_v2 *commands);

typedef enum plainroot_ui_text_direction_v1 {
  PLAINROOT_UI_TEXT_DIRECTION_INHERIT = 0,
  PLAINROOT_UI_TEXT_LTR = 1,
  PLAINROOT_UI_TEXT_RTL = 2,
  PLAINROOT_UI_TEXT_DIRECTION_AUTO = 3,
} plainroot_ui_text_direction_v1;

/** Cached whole-paragraph facts for one bounded text-area line. Summaries are
 * tied to the exact UTF-8 string passed with the setter and are discarded by
 * subsequent ordinary text edits. */
typedef struct plainroot_ui_text_area_ascii_summary_v1 {
  uint32_t struct_size;
  uint64_t line_start_utf8_byte;
  plainroot_render_text_ascii_summary_v1 paragraph;
} plainroot_ui_text_area_ascii_summary_v1;

#define PLAINROOT_UI_TEXT_AREA_UNIFORM_CODEPOINT_LIMIT_V1 64u

typedef enum plainroot_ui_text_area_paragraph_summary_kind_v1 {
  PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_ASCII_V1 = 1,
  PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_UNIFORM_V1 = 2,
  PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_DIRECTION_V1 = 3,
  PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_COMPLETE_CONTEXT_V1 = 4,
  PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_BIDI_SOURCE_WINDOW_V1 = 5,
  PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_DIRECTION_LOCAL_BIDI_V1 = 6,
} plainroot_ui_text_area_paragraph_summary_kind_v1;

/** Paragraph-level direction for bounded text windows. Direction-only metadata
 * selects the base direction for visible-slice shaping. The local-Bidi kind
 * uses the paragraph's known base direction, resolves Bidi within the visible
 * text item, and may use V2 shaping_context_utf8 for HarfBuzz shaping context.
 * Complete-context metadata uses AUTO, LTR, or RTL and requires V2
 * shaping_context_utf8 to hold the exact complete paragraph, with item_offset
 * equal to source_slice_offset. */
typedef struct plainroot_ui_text_area_direction_paragraph_summary_v1 {
  uint32_t struct_size;
  uint32_t direction; /**< UI LTR/RTL, or 0 (AUTO) for complete-context kind */
  uint64_t paragraph_byte_length;
  uint64_t source_slice_byte_offset;
} plainroot_ui_text_area_direction_paragraph_summary_v1;

typedef struct plainroot_ui_text_area_uniform_paragraph_summary_v1 {
  uint32_t struct_size;
  uint32_t kind;
  uint32_t direction;
  uint32_t script_tag;
  uint64_t paragraph_byte_length;
  uint64_t source_slice_byte_offset;
  uint32_t codepoint_count;
  uint32_t codepoints[PLAINROOT_UI_TEXT_AREA_UNIFORM_CODEPOINT_LIMIT_V1];
} plainroot_ui_text_area_uniform_paragraph_summary_v1;

/** Cached paragraph facts for a bounded text-area line. The selected payload
 * describes the complete source paragraph while the text contains its visible
 * slice. Summary metadata is copied and invalidated by edits. */
typedef struct plainroot_ui_text_area_paragraph_summary_v1 {
  uint32_t struct_size;
  uint32_t kind;
  uint64_t line_start_utf8_byte;
  union {
    plainroot_render_text_ascii_summary_v1 ascii;
    plainroot_ui_text_area_uniform_paragraph_summary_v1 uniform;
    plainroot_ui_text_area_direction_paragraph_summary_v1 direction;
  } paragraph;
} plainroot_ui_text_area_paragraph_summary_v1;

/** V2 adds an owned-on-call UTF-8 context for shaping a visible paragraph
 * window. The context is prefix + summary item + suffix, and item_offset is
 * the byte offset of the exact visible line bytes within it. Context bytes
 * must come from the same paragraph revision as summary. */
typedef struct plainroot_ui_text_area_paragraph_summary_v2 {
  uint32_t struct_size;
  plainroot_ui_text_area_paragraph_summary_v1 summary;
  const char *shaping_context_utf8;
  uint32_t shaping_context_utf8_length;
  uint32_t shaping_context_item_offset;
} plainroot_ui_text_area_paragraph_summary_v2;

/** V3 adds caller-owned document identity for safe reuse of complete paragraph
 * analysis across successive viewport windows. Reusing document_id and
 * document_revision promises that the paragraph bytes at
 * paragraph_document_byte_base are unchanged. A new document or any edit
 * affecting that paragraph must use a different identity or revision. The
 * paragraph byte base is absolute in the document and may be zero. */
typedef struct plainroot_ui_text_area_paragraph_summary_v3 {
  uint32_t struct_size;
  uint32_t reserved;
  plainroot_ui_text_area_paragraph_summary_v2 base;
  uint64_t document_id;
  uint64_t document_revision;
  uint64_t paragraph_document_byte_base;
} plainroot_ui_text_area_paragraph_summary_v3;

/** V4 adds a caller-owned source-resolved visual-run list for one bounded
 * paragraph window. The text-area copies these runs during the call. The
 * source window byte offset must match the direction summary's slice offset;
 * runs must describe the visible text in paragraph coordinates. Unsupported
 * or incomplete run metadata falls back to ordinary bounded-context shaping. */
typedef struct plainroot_ui_text_area_paragraph_summary_v4 {
  uint32_t struct_size;
  uint32_t reserved;
  plainroot_ui_text_area_paragraph_summary_v3 base;
  uint64_t source_window_byte_offset;
  const plainroot_render_text_bidi_source_visual_run_v1 *visual_runs;
  size_t visual_run_count;
  uint64_t output_budget_bytes;
} plainroot_ui_text_area_paragraph_summary_v4;

/** V5 carries resolved bidi levels for the logical codepoints immediately
 * outside a source-backed paragraph window. This lets the renderer preserve
 * alternate caret affinity at a clipped direction change without requiring
 * whole-paragraph text in the UI layer. */
typedef struct plainroot_ui_text_area_paragraph_summary_v5 {
  uint32_t struct_size;
  uint32_t reserved;
  plainroot_ui_text_area_paragraph_summary_v4 base;
  uint32_t has_preceding_level;
  uint32_t preceding_resolved_level;
  uint32_t has_following_level;
  uint32_t following_resolved_level;
} plainroot_ui_text_area_paragraph_summary_v5;

typedef enum plainroot_ui_widget_role_v1 {
  PLAINROOT_UI_WIDGET_CONTAINER = 1,
  PLAINROOT_UI_WIDGET_LABEL = 2,
  PLAINROOT_UI_WIDGET_BUTTON = 3,
  PLAINROOT_UI_WIDGET_TEXT_FIELD = 4,
  PLAINROOT_UI_WIDGET_CHECKBOX = 5,
  PLAINROOT_UI_WIDGET_RADIO_GROUP = 6,
  PLAINROOT_UI_WIDGET_RADIO_BUTTON = 7,
  PLAINROOT_UI_WIDGET_FORM_FIELD = 8,
  PLAINROOT_UI_WIDGET_TEXT_AREA = 9,
  PLAINROOT_UI_WIDGET_SWITCH = 10,
  PLAINROOT_UI_WIDGET_SLIDER = 11,
  PLAINROOT_UI_WIDGET_NUMBER_STEPPER = 12,
  PLAINROOT_UI_WIDGET_LIST_BOX = 13,
  PLAINROOT_UI_WIDGET_LIST_BOX_OPTION = 14,
  PLAINROOT_UI_WIDGET_SCROLL_AREA = 15,
  PLAINROOT_UI_WIDGET_IMAGE = 16,
  PLAINROOT_UI_WIDGET_PADDING = 17,
  PLAINROOT_UI_WIDGET_ALIGNMENT = 18,
  PLAINROOT_UI_WIDGET_GRID = 19,
  PLAINROOT_UI_WIDGET_OVERLAY = 20,
  PLAINROOT_UI_WIDGET_WRAP = 21,
  PLAINROOT_UI_WIDGET_SPLIT_PANE = 22,
  PLAINROOT_UI_WIDGET_DROPDOWN = 23,
  PLAINROOT_UI_WIDGET_VIEW_SWITCHER = 24,
  PLAINROOT_UI_WIDGET_TABS = 25,
  PLAINROOT_UI_WIDGET_TAB = 26,
  PLAINROOT_UI_WIDGET_RICH_TEXT = 27,
  PLAINROOT_UI_WIDGET_LINK = 28,
  PLAINROOT_UI_WIDGET_CALLOUT = 29,
  PLAINROOT_UI_WIDGET_DIVIDER = 30,
  PLAINROOT_UI_WIDGET_DISCLOSURE = 31,
  PLAINROOT_UI_WIDGET_BUTTON_GROUP = 32,
  PLAINROOT_UI_WIDGET_BUTTON_GROUP_OPTION = 33,
  PLAINROOT_UI_WIDGET_SPLIT_BUTTON = 34,
  PLAINROOT_UI_WIDGET_TABLE = 35,
  PLAINROOT_UI_WIDGET_PAGINATION = 36,
  PLAINROOT_UI_WIDGET_LIST = 37,
  PLAINROOT_UI_WIDGET_LIST_ITEM = 38,
  PLAINROOT_UI_WIDGET_ICON = 39,
  PLAINROOT_UI_WIDGET_CARD = 40,
  PLAINROOT_UI_WIDGET_CHIP = 41,
  PLAINROOT_UI_WIDGET_MENU = 42,
  PLAINROOT_UI_WIDGET_MENU_ITEM = 43,
  PLAINROOT_UI_WIDGET_MENU_SEPARATOR = 44,
  PLAINROOT_UI_WIDGET_PROGRESS_INDICATOR = 45,
  PLAINROOT_UI_WIDGET_SNACKBAR = 46,
  PLAINROOT_UI_WIDGET_DATE_PICKER = 47,
  PLAINROOT_UI_WIDGET_TIME_PICKER = 48,
  PLAINROOT_UI_WIDGET_NAVIGATION_DRAWER_ITEM = 49,
  PLAINROOT_UI_WIDGET_TREE = 50,
  PLAINROOT_UI_WIDGET_TREE_ITEM = 51,
  PLAINROOT_UI_WIDGET_TREE_GROUP = 52,
  PLAINROOT_UI_WIDGET_TREE_ROW = 53,
  PLAINROOT_UI_WIDGET_TREE_ACTION_GROUP = 54,
  PLAINROOT_UI_WIDGET_CAROUSEL = 55,
  PLAINROOT_UI_WIDGET_TOOLBAR = 56,
  PLAINROOT_UI_WIDGET_TERMINAL = 57, /**< Accessibility role for custom controls. */
  PLAINROOT_UI_WIDGET_CHART = 58, /**< Accessibility role for a custom plot of quantitative data. */
} plainroot_ui_widget_role_v1;

typedef enum plainroot_ui_card_variant_v1 {
  PLAINROOT_UI_CARD_ELEVATED = 1,
  PLAINROOT_UI_CARD_FILLED = 2,
  PLAINROOT_UI_CARD_OUTLINED = 3,
} plainroot_ui_card_variant_v1;

typedef enum plainroot_ui_chip_type_v1 {
  PLAINROOT_UI_CHIP_ASSIST = 1,
  PLAINROOT_UI_CHIP_FILTER = 2,
  PLAINROOT_UI_CHIP_SUGGESTION = 3,
  PLAINROOT_UI_CHIP_INPUT = 4,
} plainroot_ui_chip_type_v1;

typedef enum plainroot_ui_badge_variant_v1 {
  PLAINROOT_UI_BADGE_DOT = 1,
  PLAINROOT_UI_BADGE_LABEL = 2,
} plainroot_ui_badge_variant_v1;

typedef enum plainroot_ui_list_item_variant_v1 {
  PLAINROOT_UI_LIST_ITEM_ONE_LINE = 1,
  PLAINROOT_UI_LIST_ITEM_TWO_LINE = 2,
  PLAINROOT_UI_LIST_ITEM_THREE_LINE = 3,
} plainroot_ui_list_item_variant_v1;

/** Stable semantic identifiers from the bundled Material Symbols Outlined
 * subset. Keep upstream glyph codepoints private to plainroot-ui. */
typedef enum plainroot_ui_icon_v1 {
  PLAINROOT_UI_ICON_ADD = 1,
  PLAINROOT_UI_ICON_ARROW_BACK = 2,
  PLAINROOT_UI_ICON_ARROW_FORWARD = 3,
  PLAINROOT_UI_ICON_CHECK = 4,
  PLAINROOT_UI_ICON_CHEVRON_LEFT = 5,
  PLAINROOT_UI_ICON_CHEVRON_RIGHT = 6,
  PLAINROOT_UI_ICON_CLOSE = 7,
  PLAINROOT_UI_ICON_DELETE = 8,
  PLAINROOT_UI_ICON_EDIT = 9,
  PLAINROOT_UI_ICON_FAVORITE = 10,
  PLAINROOT_UI_ICON_HOME = 11,
  PLAINROOT_UI_ICON_INFO = 12,
  PLAINROOT_UI_ICON_MENU = 13,
  PLAINROOT_UI_ICON_MORE = 14,
  PLAINROOT_UI_ICON_SEARCH = 15,
  PLAINROOT_UI_ICON_SETTINGS = 16,
  PLAINROOT_UI_ICON_EXPAND_MORE = 17,
  PLAINROOT_UI_ICON_FOLDER = 18,
  PLAINROOT_UI_ICON_INSERT_DRIVE_FILE = 19,
  PLAINROOT_UI_ICON_DEVICES = 20,
  PLAINROOT_UI_ICON_SCREEN_ROTATION = 21,
  PLAINROOT_UI_ICON_START_PANEL = 22,
  PLAINROOT_UI_ICON_END_PANEL = 23,
  PLAINROOT_UI_ICON_ARROW_UP = 24,
  PLAINROOT_UI_ICON_ARROW_DOWN = 25,
  PLAINROOT_UI_ICON_VISIBILITY = 26,
  PLAINROOT_UI_ICON_CODE = 27,
  PLAINROOT_UI_ICON_ZOOM_IN = 28,
  PLAINROOT_UI_ICON_VIEW_LIST = 29,
  PLAINROOT_UI_ICON_GRID_VIEW = 30,
  PLAINROOT_UI_ICON_REFRESH = 31,
  PLAINROOT_UI_ICON_CREATE_NEW_FOLDER = 32,
  PLAINROOT_UI_ICON_CHECKLIST = 33,
  PLAINROOT_UI_ICON_BOOKMARK = 34,
  PLAINROOT_UI_ICON_FOLDER_OPEN = 35,
  PLAINROOT_UI_ICON_HARD_DRIVE = 36,
  PLAINROOT_UI_ICON_DOWNLOAD = 37,
  PLAINROOT_UI_ICON_DESKTOP_WINDOWS = 38,
  PLAINROOT_UI_ICON_MUSIC_NOTE = 39,
  PLAINROOT_UI_ICON_IMAGE = 40,
  PLAINROOT_UI_ICON_MOVIE = 41,
  PLAINROOT_UI_ICON_HISTORY = 42,
  PLAINROOT_UI_ICON_COUNT = 43,
} plainroot_ui_icon_v1;

/** Stable case-sensitive identifier for a bundled icon. Names are borrowed
 * process-lifetime strings. An unknown name or ID returns zero or NULL. */
PLAINROOT_UI_API const char *plainroot_ui_icon_name_v1(uint32_t icon);
PLAINROOT_UI_API uint32_t plainroot_ui_icon_from_name_v1(
    const char *name_utf8, uint32_t name_length);

typedef enum plainroot_ui_fab_size_v1 {
  PLAINROOT_UI_FAB_SIZE_STANDARD = 1,
  PLAINROOT_UI_FAB_SIZE_LARGE = 2,
} plainroot_ui_fab_size_v1;

typedef enum plainroot_ui_progress_indicator_type_v1 {
  PLAINROOT_UI_PROGRESS_LINEAR = 1,
  PLAINROOT_UI_PROGRESS_CIRCULAR = 2,
} plainroot_ui_progress_indicator_type_v1;

typedef enum plainroot_ui_progress_indicator_style_v1 {
  /** Append new styles while preserving existing values. */
  PLAINROOT_UI_PROGRESS_STYLE_STANDARD = 1,
  PLAINROOT_UI_PROGRESS_STYLE_WAVY = 2,
} plainroot_ui_progress_indicator_style_v1;

typedef enum plainroot_ui_button_style_v1 {
  /** RAISED is retained as the original name for the filled style. */
  PLAINROOT_UI_BUTTON_STYLE_RAISED = 1,
  PLAINROOT_UI_BUTTON_STYLE_FILLED = PLAINROOT_UI_BUTTON_STYLE_RAISED,
  /** FLAT is retained as the original name for the text style. */
  PLAINROOT_UI_BUTTON_STYLE_FLAT = 2,
  PLAINROOT_UI_BUTTON_STYLE_TEXT = PLAINROOT_UI_BUTTON_STYLE_FLAT,
  PLAINROOT_UI_BUTTON_STYLE_OUTLINED = 3,
  PLAINROOT_UI_BUTTON_STYLE_ELEVATED = 4,
  PLAINROOT_UI_BUTTON_STYLE_FILLED_TONAL = 5,
} plainroot_ui_button_style_v1;

typedef enum plainroot_ui_alignment_v1 {
  /** Horizontal START/END follow the widget's effective text direction.
   * Vertical START/END remain the top and bottom edges, respectively. */
  PLAINROOT_UI_ALIGN_START = 1,
  PLAINROOT_UI_ALIGN_CENTER = 2,
  PLAINROOT_UI_ALIGN_END = 3,
  PLAINROOT_UI_ALIGN_STRETCH = 4,
} plainroot_ui_alignment_v1;

typedef enum plainroot_ui_image_fit_v1 {
  PLAINROOT_UI_IMAGE_FIT_CONTAIN = 1,
  PLAINROOT_UI_IMAGE_FIT_COVER = 2,
  PLAINROOT_UI_IMAGE_FIT_STRETCH = 3,
} plainroot_ui_image_fit_v1;

typedef enum plainroot_ui_widget_state_v1 {
  PLAINROOT_UI_WIDGET_STATE_FOCUSED = 1u << 0,
  PLAINROOT_UI_WIDGET_STATE_PRESSED = 1u << 1,
  PLAINROOT_UI_WIDGET_STATE_ENABLED = 1u << 2,
  PLAINROOT_UI_WIDGET_STATE_CHECKED = 1u << 3,
  PLAINROOT_UI_WIDGET_STATE_SELECTED = 1u << 4,
  PLAINROOT_UI_WIDGET_STATE_INVALID = 1u << 5,
  PLAINROOT_UI_WIDGET_STATE_EXPANDED = 1u << 6,
  PLAINROOT_UI_WIDGET_STATE_HOVERED = 1u << 7,
  PLAINROOT_UI_WIDGET_STATE_DISABLED = 1u << 8,
  PLAINROOT_UI_WIDGET_STATE_BUSY = 1u << 9,
  /** For accessibility nodes and parts with pixels inside the current UI viewport. */
  PLAINROOT_UI_WIDGET_STATE_SHOWING = 1u << 10,
} plainroot_ui_widget_state_v1;

typedef enum plainroot_ui_event_type_v1 {
  PLAINROOT_UI_EVENT_POINTER_DOWN = 1,
  PLAINROOT_UI_EVENT_POINTER_UP = 2,
  PLAINROOT_UI_EVENT_KEY_DOWN = 3,
  PLAINROOT_UI_EVENT_FOCUS_LOST = 4,
  PLAINROOT_UI_EVENT_POINTER_MOVE = 5,
  PLAINROOT_UI_EVENT_KEY_UP = 6,
} plainroot_ui_event_type_v1;

/** Key identifiers delivered to focused widgets through key events. */
typedef enum plainroot_ui_key_v1 {
  PLAINROOT_UI_KEY_TAB = 1,
  PLAINROOT_UI_KEY_ENTER = 2,
  PLAINROOT_UI_KEY_SPACE = 3,
  PLAINROOT_UI_KEY_ESCAPE = 4,
  PLAINROOT_UI_KEY_BACKSPACE = 5,
  PLAINROOT_UI_KEY_DELETE = 6,
  PLAINROOT_UI_KEY_LEFT = 7,
  PLAINROOT_UI_KEY_RIGHT = 8,
  PLAINROOT_UI_KEY_HOME = 9,
  PLAINROOT_UI_KEY_END = 10,
  PLAINROOT_UI_KEY_UP = 11,
  PLAINROOT_UI_KEY_DOWN = 12,
  PLAINROOT_UI_KEY_SELECT_ALL = 13,
  PLAINROOT_UI_KEY_PAGE_UP = 14,
  PLAINROOT_UI_KEY_PAGE_DOWN = 15,
  PLAINROOT_UI_KEY_PASTE = 16,
  PLAINROOT_UI_KEY_COPY = 17,
  PLAINROOT_UI_KEY_CUT = 18,
  PLAINROOT_UI_KEY_F2 = 19, /**< The original widget identifier for F2. */
  PLAINROOT_UI_KEY_INSERT = 20,
  PLAINROOT_UI_KEY_F1 = 0x110101,
  PLAINROOT_UI_KEY_F3 = 0x110103,
  PLAINROOT_UI_KEY_F4 = 0x110104,
  PLAINROOT_UI_KEY_F5 = 0x110105,
  PLAINROOT_UI_KEY_F6 = 0x110106,
  PLAINROOT_UI_KEY_F7 = 0x110107,
  PLAINROOT_UI_KEY_F8 = 0x110108,
  PLAINROOT_UI_KEY_F9 = 0x110109,
  PLAINROOT_UI_KEY_F10 = 0x11010a,
  PLAINROOT_UI_KEY_F11 = 0x11010b,
  PLAINROOT_UI_KEY_F12 = 0x11010c,
} plainroot_ui_key_v1;

/* Printable layout-aware key identifiers use this base plus a Unicode scalar
 * value. They are for key events; text input still uses insert_text(). */
#define PLAINROOT_UI_KEY_CHARACTER_BASE_V1 0x200000u

enum {
  PLAINROOT_UI_MODIFIER_SHIFT = 1u << 0,
  PLAINROOT_UI_MODIFIER_CONTROL = 1u << 1,
  PLAINROOT_UI_MODIFIER_ALT = 1u << 2,
  PLAINROOT_UI_MODIFIER_SUPER = 1u << 3,
};

typedef struct plainroot_ui_context_options_v1 {
  uint32_t struct_size;
  const plainroot_ui_theme_v1 *theme; /**< NULL selects the built-in dark theme. */
  const void *font_data;
  size_t font_data_size;
  uint32_t font_face_index;
  uint32_t text_direction;
  const char *language; /**< BCP 47 tag, copied by context creation. */
} plainroot_ui_context_options_v1;

/** V2 carries the same UI settings as v1 and adds OpenType variable-font axis
 * coordinates. The variation values and axis tags follow plainroot-render's
 * `plainroot_render_text_variation_v1` contract. */
typedef struct plainroot_ui_context_options_v2 {
  uint32_t struct_size;
  plainroot_ui_context_options_v1 base;
  const plainroot_render_text_variation_v1 *font_variations;
  size_t font_variation_count;
} plainroot_ui_context_options_v2;

/** V3 adds the extensible theme contract. When theme is non-NULL it takes
 * precedence over base.base.theme. A NULL theme preserves V2 behavior. */
typedef struct plainroot_ui_context_options_v3 {
  uint32_t struct_size;
  plainroot_ui_context_options_v2 base;
  const plainroot_ui_theme_v2 *theme;
} plainroot_ui_context_options_v3;

/** V4 adds the full V3 semantic-color theme while retaining V3's V2 fallback.
 * A non-NULL V4 theme takes precedence over base.theme. */
typedef struct plainroot_ui_context_options_v4 {
  uint32_t struct_size;
  plainroot_ui_context_options_v3 base;
  const plainroot_ui_theme_v3 *theme;
} plainroot_ui_context_options_v4;

/** V5 accepts the V4 theme, including its motion scheme. */
typedef struct plainroot_ui_context_options_v5 {
  uint32_t struct_size;
  plainroot_ui_context_options_v4 base;
  const plainroot_ui_theme_v4 *theme;
} plainroot_ui_context_options_v5;

/** A font in the ordered UI fallback set. Bytes and variation data are copied
 * during context creation. Earlier entries have higher priority. */
typedef struct plainroot_ui_font_face_v1 {
  uint32_t struct_size;
  const void *font_data;
  size_t font_data_size;
  uint32_t face_index;
  const plainroot_render_text_variation_v1 *variations;
  size_t variation_count;
} plainroot_ui_font_face_v1;

/** V6 adds an ordered font set. When font_face_count is nonzero, font_faces
 * supplies all text faces and takes precedence over the single face in the
 * embedded options. When empty, V5 behavior is preserved. */
typedef struct plainroot_ui_context_options_v6 {
  uint32_t struct_size;
  plainroot_ui_context_options_v5 base;
  const plainroot_ui_font_face_v1 *font_faces;
  size_t font_face_count;
} plainroot_ui_context_options_v6;

/** V7 accepts the V5 status-color extension. */
typedef struct plainroot_ui_context_options_v7 {
  uint32_t struct_size;
  plainroot_ui_context_options_v6 base;
  const plainroot_ui_theme_v5 *theme;
} plainroot_ui_context_options_v7;

typedef struct plainroot_ui_event_v1 {
  uint32_t struct_size;
  uint32_t type;
  uint32_t key;
  uint32_t modifiers;
  /** Pointer positions use logical UI units, top-left origin, +Y downward. */
  float x;
  float y;
} plainroot_ui_event_v1;

/* Custom input callback results. HANDLED suppresses built-in widget behavior
 * while preserving the toolkit's normal clipboard handling. HANDLED_NO_DEFAULT
 * also suppresses toolkit defaults for the event, including clipboard I/O.
 * HANDLED_NO_DEFAULT_NO_REDRAW is for an asynchronous action that will request
 * a refresh after its visible state is ready; it avoids drawing stale state. */
enum {
  PLAINROOT_UI_EVENT_UNHANDLED = 0,
  PLAINROOT_UI_EVENT_HANDLED = 1,
  PLAINROOT_UI_EVENT_HANDLED_NO_DEFAULT = 2,
  PLAINROOT_UI_EVENT_HANDLED_NO_DEFAULT_NO_REDRAW = 3,
  /** Let the built-in control process the event but defer the immediate frame
   * refresh. The caller remains responsible for requesting a later refresh. */
  PLAINROOT_UI_EVENT_UNHANDLED_NO_REDRAW = 4,
};

/** Input extensions let an application implement a composite or virtual
 * control on an ordinary widget. Callbacks run on the UI owner thread. They
 * must not retain event or text pointers. Set handled to
 * PLAINROOT_UI_EVENT_UNHANDLED when built-in focus/navigation may continue,
 * PLAINROOT_UI_EVENT_HANDLED when the callback consumes the event but allows
 * toolkit clipboard handling, or PLAINROOT_UI_EVENT_HANDLED_NO_DEFAULT to
 * consume it without toolkit default handling. Use
 * PLAINROOT_UI_EVENT_HANDLED_NO_DEFAULT_NO_REDRAW when the callback will
 * request a refresh after asynchronous visible state is ready. Use
 * PLAINROOT_UI_EVENT_UNHANDLED_NO_REDRAW when the built-in widget should
 * process the event without an immediate refresh; the caller must arrange a
 * later refresh. The user data is borrowed until callbacks are replaced. */
typedef plainroot_ui_result_v1 (*plainroot_ui_widget_input_fn)(
    void *user_data, plainroot_ui_widget *widget,
    const plainroot_ui_event_v1 *event, uint8_t *handled);
typedef plainroot_ui_result_v1 (*plainroot_ui_widget_text_input_fn)(
    void *user_data, plainroot_ui_widget *widget, const char *utf8,
    uint32_t utf8_length, uint8_t *handled);
typedef plainroot_ui_result_v1 (*plainroot_ui_widget_scroll_fn)(
    void *user_data, plainroot_ui_widget *widget, float delta_x,
    float delta_y, uint8_t *handled);

/** One compositor scroll callback. Coordinates use the same logical space as
 * custom pointer input after ancestor scroll transforms. Modifiers use the
 * PLAINROOT_UI_MODIFIER_* flags captured at delivery. */
typedef struct plainroot_ui_scroll_input_v1 {
  uint32_t struct_size;
  uint32_t modifiers;
  float x, y;
  float delta_x, delta_y;
} plainroot_ui_scroll_input_v1;

typedef plainroot_ui_result_v1 (*plainroot_ui_widget_scroll_input_fn)(
    void *user_data, plainroot_ui_widget *widget,
    const plainroot_ui_scroll_input_v1 *event, uint8_t *consumed);

enum plainroot_ui_middle_phase_v1 {
  PLAINROOT_UI_MIDDLE_BEGIN = 1,
  PLAINROOT_UI_MIDDLE_UPDATE,
  PLAINROOT_UI_MIDDLE_END,
  PLAINROOT_UI_MIDDLE_CANCEL,
};

/** The deepest eligible ancestor with this callback owns the sequence.
 * Event delivery is synchronous. The owner is cleared before END or CANCEL.
 * Coordinates use the same logical space as custom pointer input. */
typedef void (*plainroot_ui_widget_middle_fn)(
    void *user_data, plainroot_ui_widget *widget, uint32_t phase, float x, float y);

typedef struct plainroot_ui_accessibility_info_v1 {
  uint32_t struct_size;
  uint32_t role;
  uint32_t state;
  const char *name_utf8; /**< Borrowed until the accessible name changes. */
  uint32_t name_length;
  /** Available when struct_size includes these appended V2 fields. Exposed for
   * controls with a scalar value, including sliders, number steppers,
   * determinate progress indicators, and time pickers. */
  float value;
  uint32_t has_value;
  /** V3 exposes a localized or machine-readable textual value for controls
   * whose value is not adequately described by a scalar. Borrowed until the
   * widget value changes; has_value is true when either value form is set. */
  const char *value_utf8;
  uint32_t value_length;
  /** V4 exposes an optional accessible description, for example a badge's
   * localized status text. Borrowed until that description changes. */
  const char *description_utf8;
  uint32_t description_length;
  /** V5 reports logical tree hierarchy for tree items. Zero when this widget
   * is not a tree item or the value is not applicable. */
  uint32_t level;
  uint32_t position_in_set;
  uint32_t set_size;
} plainroot_ui_accessibility_info_v1;

typedef enum plainroot_ui_accessibility_action_v1 {
  PLAINROOT_UI_ACCESSIBILITY_ACTION_DEFAULT = 1,
  PLAINROOT_UI_ACCESSIBILITY_ACTION_FOCUS = 2,
  PLAINROOT_UI_ACCESSIBILITY_ACTION_INCREMENT = 3,
  PLAINROOT_UI_ACCESSIBILITY_ACTION_DECREMENT = 4,
  PLAINROOT_UI_ACCESSIBILITY_ACTION_EXPAND = 5,
  PLAINROOT_UI_ACCESSIBILITY_ACTION_COLLAPSE = 6,
  PLAINROOT_UI_ACCESSIBILITY_ACTION_SELECT = 7,
} plainroot_ui_accessibility_action_v1;

typedef enum plainroot_ui_accessibility_change_v1 {
  PLAINROOT_UI_ACCESSIBILITY_CHANGE_STATE = 1u << 0,
  PLAINROOT_UI_ACCESSIBILITY_CHANGE_VALUE = 1u << 1,
  PLAINROOT_UI_ACCESSIBILITY_CHANGE_FOCUS = 1u << 2,
  PLAINROOT_UI_ACCESSIBILITY_CHANGE_TREE = 1u << 3,
  PLAINROOT_UI_ACCESSIBILITY_CHANGE_ANNOUNCEMENT = 1u << 4,
} plainroot_ui_accessibility_change_v1;

typedef enum plainroot_ui_accessibility_announcement_priority_v1 {
  PLAINROOT_UI_ACCESSIBILITY_ANNOUNCEMENT_POLITE = 1,
  PLAINROOT_UI_ACCESSIBILITY_ANNOUNCEMENT_ASSERTIVE = 2,
} plainroot_ui_accessibility_announcement_priority_v1;

typedef struct plainroot_ui_accessibility_event_v1 {
  uint32_t struct_size;
  uint64_t node_id; /**< Zero for context-wide changes or source-less announcements. */
  uint32_t changes; /**< One or more plainroot_ui_accessibility_change_v1 flags. */
  uint32_t priority; /**< Set for announcements; otherwise zero. */
  const char *message_utf8; /**< Borrowed until the next queue read. */
  uint32_t message_length;
} plainroot_ui_accessibility_event_v1;

typedef void (*plainroot_ui_button_activated_fn)(void *user_data,
                                               plainroot_ui_widget *button);
typedef void (*plainroot_ui_value_changed_fn)(void *user_data,
                                            plainroot_ui_widget *widget);
typedef void (*plainroot_ui_pagination_page_changed_fn)(
    void *user_data, plainroot_ui_widget *pagination, uint32_t page_index,
    uint32_t page_count);

typedef struct plainroot_ui_table_column_v1 {
  uint32_t struct_size;
  const char *header_utf8;
  uint32_t header_length;
  float width_weight;
} plainroot_ui_table_column_v1;

typedef struct plainroot_ui_table_cell_v1 {
  uint32_t struct_size;
  const char *utf8;
  uint32_t utf8_length;
} plainroot_ui_table_cell_v1;

typedef enum plainroot_ui_table_sort_direction_v1 {
  PLAINROOT_UI_TABLE_SORT_ASCENDING = 1,
  PLAINROOT_UI_TABLE_SORT_DESCENDING = 2,
} plainroot_ui_table_sort_direction_v1;

typedef void (*plainroot_ui_table_sort_changed_fn)(
    void *user_data, plainroot_ui_widget *table, uint32_t column,
    uint32_t direction);

typedef enum plainroot_ui_modal_dismiss_reason_v1 {
  PLAINROOT_UI_MODAL_DISMISS_PROGRAMMATIC = 1,
  PLAINROOT_UI_MODAL_DISMISS_ESCAPE = 2,
  PLAINROOT_UI_MODAL_DISMISS_BACKDROP = 3,
  PLAINROOT_UI_MODAL_DISMISS_DRAG = 4,
} plainroot_ui_modal_dismiss_reason_v1;

typedef enum plainroot_ui_sheet_edge_v1 {
  PLAINROOT_UI_SHEET_BOTTOM = 1,
  /** Logical inline-end: right in LTR and left in RTL. */
  PLAINROOT_UI_SHEET_END = 2,
  /** Logical inline-start: left in LTR and right in RTL. */
  PLAINROOT_UI_SHEET_START = 3,
  /** Bottom below 600 logical pixels, otherwise logical inline-end. */
  PLAINROOT_UI_SHEET_ADAPTIVE = 4,
} plainroot_ui_sheet_edge_v1;

typedef struct plainroot_ui_modal_options_v1 {
  uint32_t struct_size;
  uint32_t dismiss_on_escape;
  uint32_t dismiss_on_backdrop;
  /** Zero sizes use the content's preferred size. Otherwise these are desired
   * panel sizes in logical units; the panel is constrained to the window. */
  float width;
  float height;
} plainroot_ui_modal_options_v1;

typedef struct plainroot_ui_string_v1 {
  const char *utf8;
  uint32_t utf8_length;
} plainroot_ui_string_v1;

/* Month labels are ordered January through December; weekday labels are
 * ordered Sunday through Saturday. For each array, pass NULL with count zero
 * to use labels from the context language at creation. A selected date,
 * today, and inclusive date limits are optional. Without a selected date,
 * displayed_year/month chooses the initial calendar page. */
#define PLAINROOT_UI_DATE_PICKER_FIRST_WEEKDAY_LOCALE 7U

typedef struct plainroot_ui_date_picker_options_v1 {
  uint32_t struct_size;
  uint32_t has_selected_date;
  plainroot_core_civil_date_v1 selected_date;
  uint32_t has_today;
  plainroot_core_civil_date_v1 today;
  uint32_t has_minimum_date;
  plainroot_core_civil_date_v1 minimum_date;
  uint32_t has_maximum_date;
  plainroot_core_civil_date_v1 maximum_date;
  uint32_t displayed_year;
  uint32_t displayed_month;
  /** Sunday = 0 through Saturday = 6, or the locale's first weekday. */
  uint32_t first_day_of_week;
  const plainroot_ui_string_v1 *month_names;
  size_t month_name_count;
  const plainroot_ui_string_v1 *weekday_names;
  size_t weekday_name_count;
  plainroot_ui_string_v1 accessible_name;
  plainroot_ui_value_changed_fn changed;
  void *user_data;
} plainroot_ui_date_picker_options_v1;

typedef enum plainroot_ui_calendar_system_v1 {
  PLAINROOT_UI_CALENDAR_GREGORIAN = 0,
  PLAINROOT_UI_CALENDAR_ISLAMIC_CIVIL = 1,
  PLAINROOT_UI_CALENDAR_HEBREW = 2,
} plainroot_ui_calendar_system_v1;

typedef enum plainroot_ui_time_picker_mode_v1 {
  PLAINROOT_UI_TIME_PICKER_DIAL = 1,
  PLAINROOT_UI_TIME_PICKER_INPUT = 2,
} plainroot_ui_time_picker_mode_v1;

/** A time picker selects a wall-clock time to minute precision, without a date
 * or time zone. The caller owns localized period and visible dial/input toggle
 * labels. 24-hour mode omits periods. */
typedef struct plainroot_ui_time_picker_options_v1 {
  uint32_t struct_size;
  plainroot_core_time_of_day_v1 initial_time;
  uint32_t use_24_hour_time;
  uint32_t mode;
  plainroot_ui_string_v1 am_label;
  plainroot_ui_string_v1 pm_label;
  plainroot_ui_string_v1 dial_mode_label;
  plainroot_ui_string_v1 input_mode_label;
  plainroot_ui_string_v1 accessible_name;
  plainroot_ui_value_changed_fn changed;
  void *user_data;
} plainroot_ui_time_picker_options_v1;

typedef void (*plainroot_ui_modal_dismissed_fn)(
    void *user_data, uint32_t reason);

/** Text uses plainroot-render's horizontal run and paragraph layout contracts.
 * V1-V5 contexts use one font; V6 accepts an ordered fallback set. The render
 * shaper selects the first face covering each bidi/script run and shapes that
 * run together. A face must cover the whole run; otherwise the first face is
 * used and may produce missing glyphs. The context copies theme/font inputs
 * and owns all widget handles it creates. Context mutation and widget access
 * require external synchronization. Activation callbacks run synchronously
 * inside handle_event and user_data remains caller-owned. Widget handles are
 * borrowed and become invalid when context_clear/destroy is called. Children
 * may only be attached once and must share a context. */
PLAINROOT_UI_API plainroot_ui_context *plainroot_ui_context_create_v1(
    const plainroot_ui_context_options_v1 *options);
PLAINROOT_UI_API plainroot_ui_context *plainroot_ui_context_create_v2(
    const plainroot_ui_context_options_v2 *options);
PLAINROOT_UI_API plainroot_ui_context *plainroot_ui_context_create_v3(
    const plainroot_ui_context_options_v3 *options);
PLAINROOT_UI_API plainroot_ui_context *plainroot_ui_context_create_v4(
    const plainroot_ui_context_options_v4 *options);
PLAINROOT_UI_API plainroot_ui_context *plainroot_ui_context_create_v5(
    const plainroot_ui_context_options_v5 *options);
PLAINROOT_UI_API plainroot_ui_context *plainroot_ui_context_create_v6(
    const plainroot_ui_context_options_v6 *options);
PLAINROOT_UI_API plainroot_ui_context *plainroot_ui_context_create_v7(
    const plainroot_ui_context_options_v7 *options);
PLAINROOT_UI_API void plainroot_ui_context_destroy(plainroot_ui_context *context);
/** Installs the event-loop wakeup used by opted-in text areas. Set this before
 * async analysis work begins. The callback runs on a worker thread. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_context_set_text_analysis_wakeup_v1(
    plainroot_ui_context *context,
    plainroot_ui_text_analysis_wakeup_fn_v1 callback, void *user_data);
/** Apply newly completed async paragraph analyses to opted-in text areas.
 * Call on the UI thread from the wakeup task before requesting a redraw. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_context_dispatch_text_analysis_v1(
    plainroot_ui_context *context);
/** Clears all widgets. When called from a UI callback during dispatch,
 * animation advancement, or emission, the clear runs after that operation. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_clear(
    plainroot_ui_context *context);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_set_theme_v1(
    plainroot_ui_context *context, const plainroot_ui_theme_v1 *theme);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_set_theme_v2(
    plainroot_ui_context *context, const plainroot_ui_theme_v2 *theme);
/** V3 supplies the complete Material semantic color set. Its V1 color slots
 * are projected into existing widgets, so older controls keep working. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_set_theme_v3(
    plainroot_ui_context *context, const plainroot_ui_theme_v3 *theme);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_set_theme_v4(
    plainroot_ui_context *context, const plainroot_ui_theme_v4 *theme);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_set_theme_v5(
    plainroot_ui_context *context, const plainroot_ui_theme_v5 *theme);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_theme_color_v3(
    const plainroot_ui_context *context, uint32_t role, float rgba[4]);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_theme_color_v5(
    const plainroot_ui_context *context, uint32_t role, float rgba[4]);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_spacing_v2(
    const plainroot_ui_context *context, uint32_t token, float *value);

PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_box_create_v1(
    plainroot_ui_context *context, uint32_t axis, float spacing,
    float flex_weight);
/** Horizontal row with three child slots in logical start, center, end
 * order. Keep empty containers as placeholders for unused slots. The center
 * uses the full row's midpoint when it fits and is then constrained to the
 * space between the side children. Placement mirrors in RTL. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_centered_row_create_v1(
    plainroot_ui_context *context, float spacing, float flex_weight);
/** Adaptive boxes use compact_axis when their allocated logical width is less
 * than compact_max_width, and expanded_axis at or above that width. Children
 * remain attached to one box as it changes layout, preserving their state. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_adaptive_box_create_v1(
    plainroot_ui_context *context, uint32_t compact_axis,
    uint32_t expanded_axis, float compact_max_width, float spacing,
    float flex_weight);
/** For a vertical-to-horizontal adaptive box, also keep the vertical layout
 * until the children fit horizontally at their current text and theme sizes.
 * Fixed children keep their natural widths, and flexible children can shrink
 * to their minimum reflow widths. The configured breakpoint remains a floor. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_adaptive_box_set_fit_v1(
    plainroot_ui_widget *box, uint32_t enabled);
/** Lists are vertical collections of ListItem containers. List items provide
 * Material 3 one-, two-, and three-line minimum heights (56, 72, and 88
 * logical units). One- and two-line content is vertically centered; three-line
 * content is top aligned. Children arrange horizontally with direction-aware
 * leading/trailing placement and an inset divider between list items. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_list_create_v1(
    plainroot_ui_context *context, float flex_weight);
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_list_item_create_v1(
    plainroot_ui_context *context, float flex_weight);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_list_item_set_variant_v1(
    plainroot_ui_widget *list_item, uint32_t variant);
/** Padding and alignment containers each accept one child. Padding values use
 * logical UI units. Alignment stretches a child on the selected axis or keeps
 * its natural size at the start, center, or end. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_padding_create_v1(
    plainroot_ui_context *context, float left, float top, float right,
    float bottom, float flex_weight);
/** Changes the padding without detaching its child or changing child focus. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_padding_set_insets_v1(
    plainroot_ui_widget *padding, float left, float top, float right,
    float bottom);
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_alignment_create_v1(
    plainroot_ui_context *context, uint32_t horizontal, uint32_t vertical,
    float flex_weight);
/** Grid places children in insertion order, left to right and then top to
 * bottom, with equal-width flexible columns and content-sized rows. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_grid_create_v1(
    plainroot_ui_context *context, uint32_t columns, float column_spacing,
    float row_spacing, float flex_weight);
/** Adaptive grid chooses as many equal-width columns as fit while keeping each
 * column at least min_column_width when space allows. The count is also capped
 * by max_columns and the number of children. Column placement follows the
 * active layout direction; child and keyboard traversal order stays in
 * insertion order. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_adaptive_grid_create_v1(
    plainroot_ui_context *context, float min_column_width,
    uint32_t max_columns, float column_spacing, float row_spacing,
    float flex_weight);
/** Read-only data table. Column headers and row-major cell values are copied.
 * Width weights distribute space left after intrinsic cell widths. Text stays
 * on one line; put the table in a scroll area when its rows exceed the window.
 * Header getter pointers remain borrowed until the table is destroyed; cell
 * pointers remain borrowed until its rows are replaced or it is destroyed. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_table_create_v1(
    plainroot_ui_context *context,
    const plainroot_ui_table_column_v1 *columns, uint32_t column_count,
    const char *accessible_name_utf8, uint32_t accessible_name_length,
    float flex_weight);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_table_set_rows_v1(
    plainroot_ui_widget *table, const plainroot_ui_table_cell_v1 *cells,
    uint32_t row_count, uint32_t column_count);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_table_get_dimensions_v1(
    const plainroot_ui_widget *table, uint32_t *column_count,
    uint32_t *row_count);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_table_get_header_v1(
    const plainroot_ui_widget *table, uint32_t column,
    const char **utf8, uint32_t *utf8_length);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_table_get_cell_v1(
    const plainroot_ui_widget *table, uint32_t row, uint32_t column,
    const char **utf8, uint32_t *utf8_length);
/** Enables sortable table headers. Clicking a header selects its column;
 * clicking its hover-only direction chip toggles ascending/descending. New
 * columns begin in ascending order. When focused, Left/Right moves between
 * headers, Enter selects the current column, and Space toggles its direction.
 * Sort data in the application and update rows with table_set_rows(). The
 * callback and user data are borrowed until replaced. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_table_set_sort_callback_v1(
    plainroot_ui_widget *table,
    plainroot_ui_table_sort_changed_fn callback, void *user_data);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_table_set_sort_state_v1(
    plainroot_ui_widget *table, uint32_t column, uint32_t direction);
/** Overlay draws children in insertion order in the same bounds; later
 * children appear above earlier ones. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_overlay_create_v1(
    plainroot_ui_context *context, float flex_weight);
/** Wrap lays children from the logical leading edge and starts a new row when
 * one no longer fits. In RTL it starts at the right edge. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_wrap_create_v1(
    plainroot_ui_context *context, float column_spacing, float row_spacing,
    float flex_weight);
/** A docked action surface. Add ordinary UI controls as children. It wraps
 * actions onto additional rows as space narrows, mirrors placement in RTL,
 * and preserves insertion order for keyboard and accessibility traversal.
 * The localized accessible name is required and copied by the toolbar. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_toolbar_create_v1(
    plainroot_ui_context *context, const char *accessible_name_utf8,
    uint32_t accessible_name_length, float flex_weight);
/** Align the final child to the logical end of its row. Add a container as
 * the final child to keep multiple trailing controls together when wrapping. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_toolbar_set_end_slot_v1(
    plainroot_ui_widget *toolbar, uint32_t enabled);
/** Split pane has two children and a keyboard- and pointer-adjustable divider.
 * Ratio is the requested first-child share after the divider. A horizontal
 * pane places the first child at logical start (right in RTL). Each pane's
 * effective minimum is the larger of its configured minimum and its child's
 * minimum widget size, including margins. Minimums are honored when space
 * permits. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_split_pane_create_v1(
    plainroot_ui_context *context, uint32_t axis, float ratio,
    float first_minimum, float second_minimum, float divider_size,
    float flex_weight);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_split_pane_get_ratio_v1(
    const plainroot_ui_widget *split_pane, float *ratio);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_split_pane_set_ratio_v1(
    plainroot_ui_widget *split_pane, float ratio);
/** A scroll area clips one child to its viewport. Its preferred viewport size
 * may shrink to fit parent constraints; overflowing content scrolls inside the
 * area. Wheel input and Page Up/Down move the content; pointer scrolling uses
 * logical units, positive right/down. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_scroll_area_create_v1(
    plainroot_ui_context *context, float viewport_width, float viewport_height,
    float flex_weight);
/** A vertical scroll area reserves a vertical scrollbar gutter when needed,
 * lays its child out at the remaining viewport width, and clips horizontal
 * overflow. Horizontal wheel deltas can continue to an ancestor scroll area. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_vertical_scroll_area_create_v1(
    plainroot_ui_context *context, float viewport_width, float viewport_height,
    float flex_weight);
/** A horizontal scroll area clips its child to the assigned width while laying
 * it out at intrinsic content width. Its height includes the horizontal
 * scrollbar when needed, so vertical scrolling can bubble to a parent area. */
PLAINROOT_UI_API plainroot_ui_widget *
plainroot_ui_horizontal_scroll_area_create_v1(
    plainroot_ui_context *context, float viewport_width, float flex_weight);
/** Opt in to keyboard focus when the area overflows. Arrow keys scroll on
 * their respective axes. Home/End jump to the start/end of the vertical
 * range, or the horizontal range if there is no vertical overflow.
 * Page Up/Down move along the primary scroll axis. On two-axis areas,
 * Shift+Page Up/Down move horizontally. Enabled must be zero or one. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_scroll_area_set_keyboard_navigation_v1(
    plainroot_ui_widget *scroll_area, uint32_t enabled);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_scroll_area_set_viewport_width_v1(
    plainroot_ui_widget *scroll_area, float viewport_width);
/** Give a two-axis scroll area's child an exact logical size. If it fits,
 * the child is centered horizontally and top-aligned. Otherwise it scrolls.
 * Descendant responsive views and viewport style rules use this size.
 * Pass two zeros to restore content-sized layout. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_scroll_area_set_content_size_v1(
    plainroot_ui_widget *scroll_area, float width, float height);
/** Scale fixed-size content after layout. Set the logical content size first.
 * Use 0 to shrink the content to fit the viewport, 1 for actual size, or a
 * factor between 0.0625 and 4. Scroll offsets remain in window units.
 * Custom input callbacks receive window coordinates as usual. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_scroll_area_set_content_scale_v1(
    plainroot_ui_widget *scroll_area, float scale);
/** For horizontal-only areas, pass FLT_MAX as x to follow the logical end
 * across layouts. An explicit offset or horizontal navigation away from the
 * end releases this alignment. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_scroll_area_set_offset_v1(
    plainroot_ui_widget *scroll_area, float x, float y);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_scroll_area_get_offset_v1(
    const plainroot_ui_widget *scroll_area, float *x, float *y);
/** Forward compositor scroll deltas at the pointer position to an open menu,
 * the deepest scroll area, or a text area under it. Horizontal-only scroll
 * areas consume horizontal deltas and pass vertical deltas to ancestor areas. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_handle_scroll_v1(
    plainroot_ui_context *context, float pointer_x, float pointer_y,
    float delta_x, float delta_y);
/** Forward the axis event once with modifier context. A declined event
 * continues through the existing custom and built-in scroll routes. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_handle_scroll_v2(
    plainroot_ui_context *context, const plainroot_ui_scroll_input_v1 *event);
/** Deliver a middle sequence phase on the UI owner thread. Use CANCEL when
 * loss is observed before release. A release already delivered as END cannot
 * later be canceled. CANCEL uses the last pointer position. delivered may be
 * NULL. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_handle_middle_v1(
    plainroot_ui_context *context, uint32_t phase, float x, float y,
    uint8_t *delivered);
/** Image IDs are borrowed renderer resources and must remain valid while a
 * submitted frame refers to them. A zero ID displays an empty placeholder
 * until set_image_resource is called. Source dimensions are pixels; viewport
 * dimensions use logical units. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_image_create_v1(
    plainroot_ui_context *context, plainroot_render_image_id image_id,
    uint32_t source_width, uint32_t source_height, float viewport_width,
    float viewport_height, uint32_t fit, const char *accessible_name_utf8,
    uint32_t accessible_name_length, float flex_weight);
/** Decorative images require a NULL name and are omitted from accessibility
 * traversal. Informative images require a localized accessible name. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_image_create_v2(
    plainroot_ui_context *context, plainroot_render_image_id image_id,
    uint32_t source_width, uint32_t source_height, float viewport_width,
    float viewport_height, uint32_t fit, const char *accessible_name_utf8,
    uint32_t accessible_name_length, uint32_t decorative, float flex_weight);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_image_set_resource_v1(
    plainroot_ui_widget *image, plainroot_render_image_id image_id,
    uint32_t source_width, uint32_t source_height);
/** Labels stay single-line. If their assigned width is too small, the UI
 * shapes a grapheme-safe ellipsized run and clips drawing to the label bounds. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_label_create_v1(
    plainroot_ui_context *context, const char *utf8, uint32_t utf8_length,
    uint32_t text_color_role, float flex_weight);
/** A label with this option can receive focus while truncated. The context
 * reports a delayed tooltip on hover or keyboard focus to the host, which
 * can present the complete text outside the UI surface. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_label_set_overflow_tooltip_v1(plainroot_ui_widget *label,
                                           uint32_t enabled);
/** Reports whether the label's current layout has an enabled tooltip for
 * clipped text. Check after layout when offering keyboard entry to a view. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_label_get_overflow_tooltip_needed_v1(
    const plainroot_ui_widget *label, uint32_t *needed);
/** The host receives the current tooltip during successful command emission.
 * A null label clears it. A label with null text is a pointer target still
 * in its hover delay. Arguments are borrowed for the callback. Schedule
 * native surface changes after emission returns. */
typedef void (*plainroot_ui_overflow_tooltip_fn)(
    void *user_data, const plainroot_ui_widget *label, const char *utf8,
    uint32_t utf8_length, uint32_t pointer_triggered);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_context_set_overflow_tooltip_callback_v1(
    plainroot_ui_context *context, plainroot_ui_overflow_tooltip_fn callback,
    void *user_data);
typedef enum plainroot_ui_label_typography_v1 {
  PLAINROOT_UI_LABEL_BODY = 1,
  /** Kept at value 2 for source and binary compatibility. */
  PLAINROOT_UI_LABEL_TITLE_LARGE = 2,
  PLAINROOT_UI_LABEL_DISPLAY_LARGE = 3,
  PLAINROOT_UI_LABEL_DISPLAY_MEDIUM = 4,
  PLAINROOT_UI_LABEL_DISPLAY_SMALL = 5,
  PLAINROOT_UI_LABEL_HEADLINE_LARGE = 6,
  PLAINROOT_UI_LABEL_HEADLINE_MEDIUM = 7,
  PLAINROOT_UI_LABEL_HEADLINE_SMALL = 8,
  PLAINROOT_UI_LABEL_TITLE_MEDIUM = 9,
  PLAINROOT_UI_LABEL_TITLE_SMALL = 10,
  PLAINROOT_UI_LABEL_BODY_MEDIUM = 11,
  PLAINROOT_UI_LABEL_BODY_SMALL = 12,
  PLAINROOT_UI_LABEL_LABEL_LARGE = 13,
  PLAINROOT_UI_LABEL_LABEL_MEDIUM = 14,
  PLAINROOT_UI_LABEL_LABEL_SMALL = 15,
} plainroot_ui_label_typography_v1;
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_label_set_typography_v1(
    plainroot_ui_widget *label, uint32_t typography);
/** Cards are non-interactive content containers. Add vertically arranged
 * content as children; the card applies Material 3 padding, spacing, shape,
 * and one of the elevated, filled, or outlined surface treatments. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_card_create_v1(
    plainroot_ui_context *context, uint32_t variant, float flex_weight);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_card_get_variant_v1(
    const plainroot_ui_widget *card, uint32_t *variant);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_card_set_variant_v1(
    plainroot_ui_widget *card, uint32_t variant);
/** Assist and suggestion chips invoke `activated`. Filter chips toggle their
 * selected state before invoking it. Chips are independent keyboard targets;
 * use a wrapping container for a set. Their visible face is 32 logical units
 * tall inside a 40-unit pointer and focus target. The generic constructor
 * accepts ASSIST, FILTER, or SUGGESTION; use input_chip_create for removable
 * tokens. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_chip_create_v1(
    plainroot_ui_context *context, uint32_t type, const char *label_utf8,
    uint32_t label_length, uint32_t selected, float flex_weight,
    plainroot_ui_button_activated_fn activated, void *user_data);
/** V2 lets filter chips omit the selected checkmark and its layout space.
 * show_selection_indicator must be 0 for assist and suggestion chips.
 * Selection still controls styling, input, and accessibility state. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_chip_create_v2(
    plainroot_ui_context *context, uint32_t type, const char *label_utf8,
    uint32_t label_length, uint32_t selected, uint32_t show_selection_indicator,
    float flex_weight, plainroot_ui_button_activated_fn activated,
    void *user_data);
/** Input chips represent committed values. Clicking their trailing close
 * target or activating a focused chip with Enter, Space, Backspace, or Delete
 * invokes `removed`. The callback requests removal; the consumer updates its
 * model and/or detaches the widget. In RTL, the close target moves to the
 * visual left edge. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_input_chip_create_v1(
    plainroot_ui_context *context, const char *label_utf8,
    uint32_t label_length, float flex_weight,
    plainroot_ui_button_activated_fn removed, void *user_data);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_chip_get_selected_v1(
    const plainroot_ui_widget *chip, uint32_t *selected);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_chip_set_selected_v1(
    plainroot_ui_widget *chip, uint32_t selected);
/** A square, non-interactive Material Symbols Outlined icon. The subset is
 * bundled with plainroot-ui and kept out of the application text font set.
 * An accessible name is required. Size is in
 * logical units (24 is the Material default). Directional arrow and chevron
 * identifiers follow the context direction and are mirrored for RTL. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_icon_create_v1(
    plainroot_ui_context *context, uint32_t icon, float size,
    uint32_t text_color_role, const char *accessible_name_utf8,
    uint32_t accessible_name_length, float flex_weight);
/** V2 supports decorative artwork. Set decorative=1 with a NULL name and zero
 * length to omit the icon from accessibility traversal. Otherwise a localized
 * accessible name is required as in V1. Decorative icons remain visible. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_icon_create_v2(
    plainroot_ui_context *context, uint32_t icon, float size,
    uint32_t text_color_role, const char *accessible_name_utf8,
    uint32_t accessible_name_length, uint32_t decorative,
    float flex_weight);
/** Icon buttons use the bundled icon font and have a 40 logical-unit circular
 * target. The accessible name is required; tooltips may supplement it. The
 * standard form invokes `activated`; the toggle form changes checked state
 * before invoking `changed`. Both support pointer and Enter/Space activation. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_icon_button_create_v1(
    plainroot_ui_context *context, uint32_t icon,
    const char *accessible_name_utf8, uint32_t accessible_name_length,
    float flex_weight, plainroot_ui_button_activated_fn activated,
    void *user_data);
/* Replaces the glyph with a contained runtime image at the same visual size.
 * The caller owns the image resource. Pass zero to restore the glyph. */
/** Also accepts selection tiles. A zero image ID restores the built-in glyph. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_icon_button_set_image_v1(
    plainroot_ui_widget *button, plainroot_render_image_id image_id,
    uint32_t source_width, uint32_t source_height);

PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_toggle_icon_button_create_v1(
    plainroot_ui_context *context, uint32_t icon,
    const char *accessible_name_utf8, uint32_t accessible_name_length,
    uint32_t checked, float flex_weight,
    plainroot_ui_value_changed_fn changed, void *user_data);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_icon_button_get_checked_v1(const plainroot_ui_widget *button,
                                        uint32_t *checked);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_icon_button_set_checked_v1(plainroot_ui_widget *button,
                                        uint32_t checked);
/** FABs are independent primary-action buttons. Standard and large FABs use
 * 56- and 96-unit square faces with 24- and 36-unit icons. The extended FAB is
 * 56 units tall, places its optional 24-unit icon before its label in the
 * reading direction, and uses that label as its accessible name. All forms use
 * primary-container colors and support pointer and Enter/Space activation. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_fab_create_v1(
    plainroot_ui_context *context, uint32_t icon, const char *accessible_name_utf8,
    uint32_t accessible_name_length, uint32_t size, float flex_weight,
    plainroot_ui_button_activated_fn activated, void *user_data);
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_extended_fab_create_v1(
    plainroot_ui_context *context, uint32_t icon, const char *label_utf8,
    uint32_t label_length, float flex_weight,
    plainroot_ui_button_activated_fn activated, void *user_data);
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_button_create_v1(
    plainroot_ui_context *context, const char *utf8, uint32_t utf8_length,
    float flex_weight, plainroot_ui_button_activated_fn callback,
    void *user_data);
/** A single-focus selectable icon and label. The caller owns selection;
 * activation does not change it. Stacked tiles center the icon above the label;
 * unstacked tiles place the icon at the reading-direction start. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_selection_tile_create_v1(
    plainroot_ui_context *context, uint32_t icon, const char *label_utf8,
    uint32_t label_length, uint32_t stacked, uint32_t selected,
    float flex_weight, plainroot_ui_button_activated_fn activated,
    void *user_data);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_selection_tile_set_selected_v1(
    plainroot_ui_widget *tile, uint32_t selected);
/** Opt in to delayed single and double primary-pointer clicks on a button or
 * checkbox. A single callback runs after the 400 ms double-click interval;
 * a matching second click within 8 logical units runs double_clicked instead.
 * Callbacks replace normal pointer activation, including checkbox toggling.
 * Keyboard and accessibility activation keep their normal behavior. Passing
 * both callbacks as NULL unregisters the gesture and cancels pending clicks.
 * The host must advance context animations while active, including when
 * reduced motion is enabled. Detaching or destroying the widget cancels it. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_set_click_handlers_v1(
    plainroot_ui_widget *widget, plainroot_ui_button_activated_fn clicked,
    plainroot_ui_button_activated_fn double_clicked, void *user_data);
/** Receives primary clicks immediately on release, with the modifiers from
 * the matching press. A second unmodified click within the double-click
 * interval arrives with click_count=2. Modified clicks always report one.
 * Replaces primary pointer activation on a button or checkbox. */
typedef void (*plainroot_ui_pointer_click_fn)(
    void *user_data, plainroot_ui_widget *widget, uint32_t modifiers, uint32_t click_count);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_set_click_handler_v2(
    plainroot_ui_widget *widget, plainroot_ui_pointer_click_fn callback, void *user_data);
/** Enables primary-pointer rubber-band selection within a container. A drag
 * that crosses the movement threshold suppresses click activation. The
 * callback runs on release with a clipped window-coordinate rectangle and
 * the modifiers from the press. Escape or focus loss cancels the drag.
 * Pass NULL to unregister. Replacing the handler cancels an active drag. */
typedef void (*plainroot_ui_rubber_band_fn)(
    void *user_data, plainroot_ui_widget *widget, const plainroot_ui_rect_v1 *bounds,
    uint32_t modifiers);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_set_rubber_band_handler_v1(
    plainroot_ui_widget *widget, plainroot_ui_rubber_band_fn callback, void *user_data);
typedef enum plainroot_ui_rubber_band_phase_v1 {
  PLAINROOT_UI_RUBBER_BAND_UPDATE = 1,
  PLAINROOT_UI_RUBBER_BAND_COMMIT,
  PLAINROOT_UI_RUBBER_BAND_CANCEL
} plainroot_ui_rubber_band_phase_v1;
/** Reports the moving rectangle after the drag threshold, then a final commit
 * or cancellation. Coordinates and modifiers follow the v1 handler contract.
 * CANCEL passes NULL bounds and can run during layout when the area's branch
 * becomes inactive. Detaching or destroying the area ends delivery. */
typedef void (*plainroot_ui_rubber_band_update_fn)(
    void *user_data, plainroot_ui_widget *widget, uint32_t phase,
    const plainroot_ui_rect_v1 *bounds, uint32_t modifiers);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_set_rubber_band_handler_v2(
    plainroot_ui_widget *widget, plainroot_ui_rubber_band_update_fn callback, void *user_data);
/** Register a context-menu action on a widget or a container of controls.
 * Pass NULL to clear it. The callback receives the registered widget. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_set_context_menu_handler_v1(
    plainroot_ui_widget *widget, plainroot_ui_button_activated_fn callback, void *user_data);
/** Dispatch a secondary-pointer request at window-local coordinates. When
 * keyboard is nonzero, use the focused control and ignore the coordinates.
 * Returns one when a handler ran or an open menu dismissed the request. */
PLAINROOT_UI_API uint32_t plainroot_ui_context_request_context_menu_v1(
    plainroot_ui_context *context, uint32_t keyboard, float x, float y);
/** Buttons are raised by default. Flat buttons use a transparent resting
 * surface; outlined buttons use the surface with a visible border. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_button_set_style_v1(
    plainroot_ui_widget *button, uint32_t style);
/** Button labels are centered by default. START and END follow the effective
 * text direction; STRETCH is not supported for button text. Applies to regular
 * and split buttons. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_button_set_text_alignment_v1(plainroot_ui_widget *button,
                                          uint32_t alignment);
/** Add a decorative icon before a regular button's label in reading order.
 * Pass zero to clear it. The label remains the button's accessible name. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_button_set_leading_icon_v1(plainroot_ui_widget *button,
                                       uint32_t icon);
/** Pagination is a standalone horizontal widget with localized Previous and
 * Next buttons and a current-page indicator. Page indices are zero-based.
 * The indicator displays "0 / 0" when there are no pages. The caller supplies
 * localized button labels and an accessible name. `changed` runs only when
 * the current page index changes, including changes caused by the buttons. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_pagination_create_v1(
    plainroot_ui_context *context, const char *previous_utf8,
    uint32_t previous_length, const char *next_utf8, uint32_t next_length,
    const char *accessible_name_utf8, uint32_t accessible_name_length,
    float flex_weight, plainroot_ui_pagination_page_changed_fn changed,
    void *user_data);
/** Changing the page count preserves the current page when possible and clamps
 * it to the final page otherwise. A zero page count selects page zero. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_pagination_set_page_count_v1(plainroot_ui_widget *pagination,
                                          uint32_t page_count);
/** With zero pages, only page index zero is valid. Otherwise page_index must be
 * less than page_count. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_pagination_set_page_v1(
    plainroot_ui_widget *pagination, uint32_t page_index);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_pagination_get_page_v1(
    const plainroot_ui_widget *pagination, uint32_t *page_index,
    uint32_t *page_count);
typedef struct plainroot_ui_carousel_options_v1 {
  uint32_t struct_size;
  const char *previous_utf8;
  uint32_t previous_length;
  const char *next_utf8;
  uint32_t next_length;
  const char *accessible_name_utf8;
  uint32_t accessible_name_length;
} plainroot_ui_carousel_options_v1;
/** A hero carousel shows one slide at a time. Its localized navigation is
 * hidden for a single slide. Slides are owned by the UI context. Append them
 * with add_slide and clear them with clear, which destroys the slide trees.
 * Selection is zero-based. An empty carousel reports index and count zero. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_carousel_create_v1(
    plainroot_ui_context *context, const plainroot_ui_carousel_options_v1 *options,
    float flex_weight);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_carousel_add_slide_v1(
    plainroot_ui_widget *carousel, plainroot_ui_widget *slide);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_carousel_clear_v1(
    plainroot_ui_widget *carousel);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_carousel_set_active_v1(
    plainroot_ui_widget *carousel, uint32_t index);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_carousel_get_active_v1(
    const plainroot_ui_widget *carousel, uint32_t *index, uint32_t *count);
/** Disable interactive slide navigation while preserving programmatic
 * selection and the visible navigation layout. Enabled by default. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_carousel_set_navigation_enabled_v1(plainroot_ui_widget *carousel,
                                                 uint8_t enabled);
/** Observe index changes on a pagination widget or carousel. This replaces
 * the previous observer. Pass NULL to clear it. Changes from native setters
 * are reported synchronously, while initialization emits no event. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_paged_widget_set_changed_v1(
    plainroot_ui_widget *widget, plainroot_ui_pagination_page_changed_fn changed,
    void *user_data);
/** A split button has a primary action and a secondary menu action. Down
 * opens the secondary action from the keyboard; pointer activation uses the
 * trailing segment. Accessibility DEFAULT activates the primary action and
 * EXPAND activates the secondary action. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_split_button_create_v1(
    plainroot_ui_context *context, const char *utf8, uint32_t utf8_length,
    float flex_weight, plainroot_ui_button_activated_fn primary,
    plainroot_ui_button_activated_fn secondary, void *user_data);
/** A button group is a horizontal single-selection group. It has one tab stop;
 * arrow keys move selection. Values must be unique within a group. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_button_group_create_v1(
    plainroot_ui_context *context, float flex_weight,
    plainroot_ui_value_changed_fn changed, void *user_data);
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_button_group_option_create_v1(
    plainroot_ui_context *context, const char *utf8, uint32_t utf8_length,
    int32_t value, float flex_weight);
/** V2 can put a decorative Material Symbols icon before the label. Pass zero
 * for the V1 text-only appearance. The label names the entire option. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_button_group_option_create_v2(
    plainroot_ui_context *context, const char *utf8, uint32_t utf8_length,
    int32_t value, uint32_t icon, float flex_weight);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_button_group_get_value_v1(
    const plainroot_ui_widget *group, int32_t *value, uint32_t *has_value);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_button_group_set_value_v1(
    plainroot_ui_widget *group, int32_t value);
/** Single-line UTF-8 field. The viewport follows the caret horizontally when
 * text exceeds the assigned width. max_bytes == 0 means unlimited. The value
 * getter returns a borrowed pointer valid until the next edit or widget
 * destruction. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_text_field_create_v1(
    plainroot_ui_context *context, const char *initial_utf8,
    uint32_t initial_length, const char *placeholder_utf8,
    uint32_t placeholder_length, uint32_t max_bytes, float flex_weight,
    plainroot_ui_value_changed_fn changed, void *user_data);
/** Multiline UTF-8 editor. visible_lines sets its viewport height; the caret
 * scrolls the viewport as it moves. Text soft-wraps at the available width.
 * Wrapping never changes the underlying UTF-8 bytes. Tab inserts a literal
 * tab and displays it through
 * four-column tab stops. Shift+Tab moves focus backward; Ctrl+Tab moves focus
 * forward. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_text_area_create_v1(
    plainroot_ui_context *context, const char *initial_utf8,
    uint32_t initial_length, const char *placeholder_utf8,
    uint32_t placeholder_length, uint32_t max_bytes, uint32_t visible_lines,
    float flex_weight, plainroot_ui_value_changed_fn changed, void *user_data);
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_checkbox_create_v1(
    plainroot_ui_context *context, const char *label_utf8,
    uint32_t label_length, uint32_t checked, float flex_weight,
    plainroot_ui_value_changed_fn changed, void *user_data);
/** A switch is a compact binary setting control with the same checked-value
 * contract as a checkbox. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_switch_create_v1(
    plainroot_ui_context *context, const char *label_utf8,
    uint32_t label_length, uint32_t checked, float flex_weight,
    plainroot_ui_value_changed_fn changed, void *user_data);
/** A list box is a vertically navigable, single-selection option group. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_list_box_create_v1(
    plainroot_ui_context *context, float spacing, float flex_weight,
    plainroot_ui_value_changed_fn changed, void *user_data);
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_list_box_option_create_v1(
    plainroot_ui_context *context, const char *label_utf8,
    uint32_t label_length, int32_t value, float flex_weight);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_list_box_get_value_v1(
    const plainroot_ui_widget *list_box, int32_t *value, uint32_t *has_value);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_list_box_set_value_v1(
    plainroot_ui_widget *list_box, int32_t value);
/** A single-selection navigation drawer. Destinations use the same stable
 * integer value contract as list-box options, with MD3 drawer styling and
 * selected semantics. Arrow keys move focus without changing selection;
 * Enter/Space activate the focused destination. Home/End move focus to the
 * first/last enabled destination. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_navigation_drawer_create_v1(
    plainroot_ui_context *context, float flex_weight,
    plainroot_ui_value_changed_fn changed, void *user_data);
PLAINROOT_UI_API plainroot_ui_widget *
plainroot_ui_navigation_drawer_item_create_v1(
    plainroot_ui_context *context, const char *label_utf8,
    uint32_t label_length, int32_t value, float flex_weight);
/** V2 adds an optional semantic Material Symbols icon while preserving the
 * destination label as its accessible name. Pass zero to omit the icon. */
PLAINROOT_UI_API plainroot_ui_widget *
plainroot_ui_navigation_drawer_item_create_v2(
    plainroot_ui_context *context, const char *label_utf8,
    uint32_t label_length, int32_t value, uint32_t icon,
    float flex_weight);
/** Compact presentation renders destinations as a labeled navigation rail. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_navigation_drawer_set_compact_v1(
    plainroot_ui_widget *drawer, uint32_t compact);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_navigation_drawer_get_value_v1(
    const plainroot_ui_widget *drawer, int32_t *value, uint32_t *has_value);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_navigation_drawer_set_value_v1(
    plainroot_ui_widget *drawer, int32_t value);
/** A dropdown is a compact single-selection control with a popup option list.
 * Options use the same value and label contract as list-box options. It is a
 * single tab stop; arrows navigate its popup, Enter selects, and Escape
 * closes it. Only one dropdown may be open in a context at a time. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_dropdown_create_v1(
    plainroot_ui_context *context, const char *placeholder_utf8,
    uint32_t placeholder_length, float flex_weight,
    plainroot_ui_value_changed_fn changed, void *user_data);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_dropdown_get_value_v1(
    const plainroot_ui_widget *dropdown, int32_t *value, uint32_t *has_value);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_dropdown_set_value_v1(
    plainroot_ui_widget *dropdown, int32_t value);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_dropdown_get_open_v1(
    const plainroot_ui_widget *dropdown, uint32_t *is_open);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_dropdown_set_open_v1(
    plainroot_ui_widget *dropdown, uint32_t is_open);
/** Action menus are detached popup containers. Attach menu items and optional
 * separators to the menu, then set an anchor (or pointer position) and open it.
 * Menus dismiss after an action is activated, Escape is pressed, or the user
 * clicks outside. Items are keyboard navigable; disabled items are skipped.
 * Menus with a maximum height scroll with wheel input and keep keyboard focus
 * visible. A maximum height of zero allows the menu to use available space. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_menu_create_v1(
    plainroot_ui_context *context, plainroot_ui_widget *anchor,
    float flex_weight);
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_menu_item_create_v1(
    plainroot_ui_context *context, const char *label_utf8,
    uint32_t label_length, float flex_weight,
    plainroot_ui_button_activated_fn activated, void *user_data);
/** A radio menu item is a single-choice option within its parent menu. Opening
 * a menu does not change selection; activating an item selects it, clears the
 * other radio items in that menu, closes the menu, then invokes `activated`.
 * The selected state is exposed through accessibility and may be updated by
 * the owner when the model changes elsewhere. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_menu_radio_item_create_v1(
    plainroot_ui_context *context, const char *label_utf8,
    uint32_t label_length, uint32_t selected, float flex_weight,
    plainroot_ui_button_activated_fn activated, void *user_data);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_menu_radio_item_get_selected_v1(
    const plainroot_ui_widget *item, uint32_t *selected);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_menu_radio_item_set_selected_v1(
    plainroot_ui_widget *item, uint32_t selected);
/** A checked menu item toggles independently and reports its state to
 * accessibility. Activating it closes the menu and invokes the callback. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_menu_check_item_create_v1(
    plainroot_ui_context *context, const char *label_utf8,
    uint32_t label_length, uint32_t checked, float flex_weight,
    plainroot_ui_button_activated_fn activated, void *user_data);
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_menu_separator_create_v1(
    plainroot_ui_context *context, float flex_weight);
/** A submenu is another detached menu. The parent item must already belong to
 * a menu; the submenu opens from that item and is closed with its parent. Pass
 * nullptr to remove an existing submenu. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_menu_item_set_submenu_v1(plainroot_ui_widget *item,
                                      plainroot_ui_widget *submenu);
/** Set zero to use all available window height; a positive limit enables menu
 * scrolling when the items need more space. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_menu_set_max_height_v1(
    plainroot_ui_widget *menu, float max_height);
/** A detached menu can follow the lifetime of a view or another widget in the
 * same context. Destroying that owner destroys the menu tree. Ownership is
 * independent of the popup anchor and affects neither layout nor input.
 * Pass NULL to resume caller ownership. Destroying the menu also clears the
 * association. Ownership cannot form a cycle. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_menu_set_owner_v1(
    plainroot_ui_widget *menu, plainroot_ui_widget *owner);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_menu_set_anchor_v1(
    plainroot_ui_widget *menu, plainroot_ui_widget *anchor);
/** Allow a primary click outside this menu to dismiss it and start a click
 * gesture on an enabled widget with registered click handlers. Other outside
 * clicks retain normal menu dismissal behavior. Disabled by default. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_menu_set_click_through_v1(
    plainroot_ui_widget *menu, uint32_t enabled);
/** Pointer coordinates are logical UI coordinates. Setting a position makes
 * this a context menu; set an anchor again to restore anchored positioning. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_menu_set_position_v1(
    plainroot_ui_widget *menu, float x, float y);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_menu_get_open_v1(
    const plainroot_ui_widget *menu, uint32_t *is_open);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_menu_set_open_v1(
    plainroot_ui_widget *menu, uint32_t is_open);
/** Tooltip text is optional and supplements the widget's accessible name. It
 * appears after a short pause while the widget is hovered or keyboard focused.
 * Tooltip text is also used as the accessible description when no explicit or
 * badge description has been set. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_widget_set_tooltip_v1(plainroot_ui_widget *widget,
                                   const char *utf8, uint32_t utf8_length);
/** A rich tooltip presents a title and wrapped supporting text on the same
 * delayed, non-interactive surface. Both strings must be non-empty. Supporting
 * text is used as the accessible description unless another description is
 * set. Clear it with set_tooltip_v1(widget, nullptr, 0). */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_widget_set_rich_tooltip_v1(
    plainroot_ui_widget *widget, const char *title_utf8,
    uint32_t title_length, const char *supporting_utf8,
    uint32_t supporting_length);
/** Progress values are normalized to 0..1. Indeterminate indicators animate
 * through the context animation API and become static when reduced motion is
 * enabled. Their accessibility snapshot reports determinate values. The
 * extensible style enum selects the visual treatment. STANDARD is the default. */
PLAINROOT_UI_API plainroot_ui_widget *
plainroot_ui_progress_indicator_create_v1(
    plainroot_ui_context *context, uint32_t type, uint32_t determinate,
    float value, float flex_weight);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_progress_indicator_set_value_v1(plainroot_ui_widget *indicator,
                                             float value);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_progress_indicator_set_indeterminate_v1(
    plainroot_ui_widget *indicator, uint32_t indeterminate);
/** Pause or resume motion without changing an indeterminate indicator into a
 * determinate one. Running controls apply only while the indicator is
 * indeterminate; paused indicators keep their current visual phase. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_progress_indicator_set_running_v1(plainroot_ui_widget *indicator,
                                               uint32_t running);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_progress_indicator_set_style_v1(plainroot_ui_widget *indicator,
                                             uint32_t style);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_progress_indicator_get_style_v1(
    const plainroot_ui_widget *indicator, uint32_t *style);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_progress_indicator_get_value_v1(
    const plainroot_ui_widget *indicator, float *value,
    uint32_t *determinate);
/** Picker views are focusable, single-tab-stop controls. Put them inside the
 * generic modal foundation when modal presentation is appropriate. Their
 * value-changed callbacks run for user interaction; programmatic setters do
 * not invoke callbacks. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_date_picker_create_v1(
    plainroot_ui_context *context,
    const plainroot_ui_date_picker_options_v1 *options, float flex_weight);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_date_picker_get_date_v1(
    const plainroot_ui_widget *picker,
    plainroot_core_civil_date_v1 *date, uint32_t *has_date);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_date_picker_set_date_v1(
    plainroot_ui_widget *picker, const plainroot_core_civil_date_v1 *date);
/** The selected value remains a Gregorian civil date. The calendar system
 * controls the displayed month/year and grid. Islamic Civil is the supported
 * Hijri variant; Hebrew uses ICU calendar rules and locale month labels. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_date_picker_set_calendar_system_v1(
    plainroot_ui_widget *picker, uint32_t calendar_system);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_date_picker_get_calendar_system_v1(
    const plainroot_ui_widget *picker, uint32_t *calendar_system);
/** Displayed year and month use the selected calendar system. Month is a
 * 1-based ordinal within that year, not a stable Hebrew month identity. Query
 * the count for a year before setting its month; valid ordinals are 1..count. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_date_picker_get_displayed_month_v1(
    const plainroot_ui_widget *picker, uint32_t *year, uint32_t *month);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_date_picker_set_displayed_month_v1(
    plainroot_ui_widget *picker, uint32_t year, uint32_t month);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_date_picker_get_month_count_for_year_v1(
    const plainroot_ui_widget *picker, uint32_t year, uint32_t *month_count);
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_time_picker_create_v1(
    plainroot_ui_context *context,
    const plainroot_ui_time_picker_options_v1 *options, float flex_weight);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_time_picker_get_time_v1(
    const plainroot_ui_widget *picker,
    plainroot_core_time_of_day_v1 *time);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_time_picker_set_time_v1(
    plainroot_ui_widget *picker,
    const plainroot_core_time_of_day_v1 *time);
/** Inclusive limits within one day at minute precision. Pass NULL for either
 * endpoint to remove that limit. A change that excludes the selected time
 * or reverses the limits fails without changing the previous limits. When
 * selecting another hour, the minute moves to the nearest allowed minute
 * in that hour. Selecting a minute outside the limits keeps the selection. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_time_picker_set_bounds_v1(
    plainroot_ui_widget *picker, const plainroot_core_time_of_day_v1 *minimum,
    const plainroot_core_time_of_day_v1 *maximum);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_time_picker_get_mode_v1(
    const plainroot_ui_widget *picker, uint32_t *mode);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_time_picker_set_mode_v1(
    plainroot_ui_widget *picker, uint32_t mode);
/** Replaces the user-change callback for a native date or time picker. Pass
 * NULL to detach it. The application owns user_data. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_date_time_picker_set_changed_v1(
    plainroot_ui_widget *picker, plainroot_ui_value_changed_fn changed,
    void *user_data);
/** Snackbars are reusable, detached status surfaces. Showing a new snackbar
 * queues a polite accessibility announcement using its message. Show them
 * through the UI context or toolkit window API. A nonempty action label
 * requires a callback. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_snackbar_create_v1(
    plainroot_ui_context *context, const char *message_utf8,
    uint32_t message_length, const char *action_label_utf8,
    uint32_t action_label_length,
    plainroot_ui_button_activated_fn action_activated, void *user_data);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_context_show_snackbar_v1(plainroot_ui_context *context,
                                      plainroot_ui_widget *snackbar);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_context_dismiss_snackbar_v1(plainroot_ui_context *context,
                                         plainroot_ui_widget *snackbar);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_context_dismiss_current_snackbar_v1(
    plainroot_ui_context *context);
/** Window size classes use available logical window content dimensions, not
 * device identity. These values follow the Material adaptive breakpoints. */
typedef enum plainroot_ui_window_width_class_v1 {
  PLAINROOT_UI_WINDOW_WIDTH_CLASS_ANY = 0,
  PLAINROOT_UI_WINDOW_WIDTH_CLASS_COMPACT = 1,
  PLAINROOT_UI_WINDOW_WIDTH_CLASS_MEDIUM = 2,
  PLAINROOT_UI_WINDOW_WIDTH_CLASS_EXPANDED = 3,
  PLAINROOT_UI_WINDOW_WIDTH_CLASS_LARGE = 4,
  PLAINROOT_UI_WINDOW_WIDTH_CLASS_EXTRA_LARGE = 5,
} plainroot_ui_window_width_class_v1;

typedef enum plainroot_ui_window_height_class_v1 {
  PLAINROOT_UI_WINDOW_HEIGHT_CLASS_ANY = 0,
  PLAINROOT_UI_WINDOW_HEIGHT_CLASS_COMPACT = 1,
  PLAINROOT_UI_WINDOW_HEIGHT_CLASS_MEDIUM = 2,
  PLAINROOT_UI_WINDOW_HEIGHT_CLASS_EXPANDED = 3,
} plainroot_ui_window_height_class_v1;

typedef enum plainroot_ui_responsive_constraint_v1 {
  PLAINROOT_UI_RESPONSIVE_MIN_WIDTH = 1u << 0,
  PLAINROOT_UI_RESPONSIVE_MAX_WIDTH = 1u << 1,
  PLAINROOT_UI_RESPONSIVE_MIN_HEIGHT = 1u << 2,
  PLAINROOT_UI_RESPONSIVE_MAX_HEIGHT = 1u << 3,
} plainroot_ui_responsive_constraint_v1;

typedef struct plainroot_ui_responsive_rule_v1 {
  uint32_t struct_size;
  uint32_t width_class;
  uint32_t height_class;
  uint32_t constraint_flags;
  float min_width;
  float max_width;
  float min_height;
  float max_height;
} plainroot_ui_responsive_rule_v1;

/** View switchers retain several child trees and expose only the active child
 * to layout, rendering, input, focus, and accessibility traversal. Indices
 * are zero-based. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_view_switcher_create_v1(
    plainroot_ui_context *context, float flex_weight);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_view_switcher_get_active_v1(
    const plainroot_ui_widget *switcher, uint32_t *index);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_view_switcher_set_active_v1(
    plainroot_ui_widget *switcher, uint32_t index);
/** A responsive view is a view switcher whose active child is selected from
 * the logical window content size on each layout. Width classes are compact
 * (<600), medium (600–<840), expanded (840–<1200), large (1200–<1600), and
 * extra-large (>=1600). Height classes are compact (<480), medium (480–<900),
 * and expanded (>=900). All dimensions are logical units. Rules are tested
 * in insertion order and all specified conditions must match. A class and
 * explicit range constraints may be combined. Ranges are min-inclusive and
 * max-exclusive. If no rule matches, the optional default child is selected;
 * with no default, no branch is active. At most 64 rules may be added. Branch
 * widgets remain owned by the UI context and retain local state while
 * inactive. When a branch containing keyboard focus is hidden, the replacement
 * restores a visible saved focus target or focuses its first eligible control,
 * including controls in nested responsive views. Pass nullptr to clear the
 * default child. Branch arguments must be direct children of the responsive
 * view. */
PLAINROOT_UI_API plainroot_ui_widget *
plainroot_ui_responsive_view_create_v1(plainroot_ui_context *context,
                                       float flex_weight);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_responsive_view_set_default_v1(
    plainroot_ui_widget *responsive_view, plainroot_ui_widget *branch);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_responsive_view_add_rule_v1(
    plainroot_ui_widget *responsive_view, plainroot_ui_widget *branch,
    const plainroot_ui_responsive_rule_v1 *rule);
/** Returns the active direct child, or nullptr when no rule or default
 * matches. The returned widget is borrowed from the UI context. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_responsive_view_get_active_v1(
    const plainroot_ui_widget *responsive_view,
    const plainroot_ui_widget **branch);
/** Tabs are a view switcher with a keyboard and pointer tab strip. Create each
 * page with a UTF-8 label, attach its content as its single child, then attach
 * the page to the tabs widget. Left/Right changes the active tab. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_tabs_create_v1(
    plainroot_ui_context *context, float flex_weight);
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_tab_create_v1(
    plainroot_ui_context *context, const char *label_utf8,
    uint32_t label_length);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_tabs_get_active_v1(
    const plainroot_ui_widget *tabs, uint32_t *index);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_tabs_set_active_v1(
    plainroot_ui_widget *tabs, uint32_t index);
/** Calls changed synchronously after an activation changes the active index.
 * The callback can query the active index and update page contents. Keep the
 * tabs widget and its direct children attached during the callback. Pass NULL
 * to clear the callback. Registering and editing the tab list do not emit it. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_tabs_set_changed_v1(
    plainroot_ui_widget *tabs, plainroot_ui_value_changed_fn changed,
    void *user_data);
/** Slider values are clamped to [minimum, maximum]. A step of zero means
 * continuous values; otherwise values snap to the nearest step. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_slider_create_v1(
    plainroot_ui_context *context, const char *label_utf8,
    uint32_t label_length, double minimum, double maximum, double step,
    double value, float flex_weight,
    plainroot_ui_value_changed_fn changed, void *user_data);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_slider_get_value_v1(
    const plainroot_ui_widget *slider, double *value);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_slider_set_value_v1(
    plainroot_ui_widget *slider, double value);
/** Numeric stepper applies the configured step on arrow keys and its leading
 * and trailing pointer hit regions. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_number_stepper_create_v1(
    plainroot_ui_context *context, const char *label_utf8,
    uint32_t label_length, double minimum, double maximum, double step,
    double value, float flex_weight,
    plainroot_ui_value_changed_fn changed, void *user_data);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_number_stepper_get_value_v1(
    const plainroot_ui_widget *stepper, double *value);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_number_stepper_set_value_v1(
    plainroot_ui_widget *stepper, double value);
/** Search/password fields preserve the same editing API as text fields. The
 * password variant never emits its contents as visible text. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_search_field_create_v1(
    plainroot_ui_context *context, const char *initial_utf8,
    uint32_t initial_length, const char *placeholder_utf8,
    uint32_t placeholder_length, uint32_t max_bytes, float flex_weight,
    plainroot_ui_value_changed_fn changed, void *user_data);
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_password_field_create_v1(
    plainroot_ui_context *context, const char *initial_utf8,
    uint32_t initial_length, const char *placeholder_utf8,
    uint32_t placeholder_length, uint32_t max_bytes, float flex_weight,
    plainroot_ui_value_changed_fn changed, void *user_data);
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_radio_group_create_v1(
    plainroot_ui_context *context, float spacing, float flex_weight,
    plainroot_ui_value_changed_fn changed, void *user_data);
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_radio_button_create_v1(
    plainroot_ui_context *context, const char *label_utf8,
    uint32_t label_length, int32_t value, float flex_weight);
/* A form field is a vertical labeled group. Attach one control as a child
 * after creating it; optional description text appears below the label. */
/** A supporting description can contain line breaks. The field supplies its
 * caption as the accessible name of its input. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_form_field_create_v1(
    plainroot_ui_context *context, const char *label_utf8,
    uint32_t label_length, const char *description_utf8,
    uint32_t description_length, float spacing, float flex_weight);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_add_child_v1(
    plainroot_ui_widget *parent, plainroot_ui_widget *child);
/** Widgets are visible by default. Immediate visibility changes take effect on
 * the next layout/render pass. A hidden widget remains owned by its context. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_set_visible_v1(
    plainroot_ui_widget *widget, uint8_t visible);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_get_visible_v1(
    const plainroot_ui_widget *widget, uint8_t *visible);
/** Overrides text direction for this widget and its descendants. INHERIT
 * follows the nearest ancestor or UI context. AUTO is valid for rich text:
 * each paragraph uses its first strong character, falling back to the
 * inherited direction for neutral text. Container layout still inherits. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_widget_set_text_direction_v1(
    plainroot_ui_widget *widget, uint32_t text_direction);
/** Detaches a child while keeping the widget owned by its context. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_remove_child_v1(
    plainroot_ui_widget *parent, plainroot_ui_widget *child);
/** Destroys a widget and all of its descendants. An attached widget is first
 * detached from its parent. The context root and any subtree containing or
 * contained by the active modal cannot be destroyed. Destruction requested
 * during event dispatch, animation advancement, or command emission is
 * deferred until that operation completes. Handles become invalid immediately
 * outside those operations, and at the end of the enclosing operation when
 * destruction is deferred. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_widget_destroy_subtree_v1(plainroot_ui_widget *widget);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_set_root_v1(
    plainroot_ui_context *context, plainroot_ui_widget *root);
/** A modal is a detached container in the same context. It is drawn above the
 * window content with a dimmed backdrop and receives all input while open.
 * Only one modal can be open initially. Closing restores the prior focus. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_show_modal_v1(
    plainroot_ui_context *context, plainroot_ui_widget *content,
    const plainroot_ui_modal_options_v1 *options,
    plainroot_ui_modal_dismissed_fn dismissed, void *user_data);
/** Opens a modal sheet with the same focus, backdrop, and dismissal behavior as
 * a modal. Bottom sheets sit at the bottom edge; END sheets follow logical
 * inline-end and therefore move to the left in RTL. START sheets mirror this
 * at inline-start, for navigation drawers. Zero width/height selects
 * a desktop-friendly preferred size constrained to the window. The dismissed
 * callback runs after the exit motion completes, or immediately when motion
 * is disabled by the theme. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_show_sheet_v1(
    plainroot_ui_context *context, plainroot_ui_widget *content,
    uint32_t edge, const plainroot_ui_modal_options_v1 *options,
    plainroot_ui_modal_dismissed_fn dismissed, void *user_data);
/** V2 adds an opt-in drag gesture on the sheet's visible grab handle. The
 * gesture follows the sheet's dismissal direction and does not capture drags
 * that begin in the content area. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_show_sheet_v2(
    plainroot_ui_context *context, plainroot_ui_widget *content,
    uint32_t edge, const plainroot_ui_modal_options_v1 *options,
    uint32_t dismiss_on_drag, plainroot_ui_modal_dismissed_fn dismissed,
    void *user_data);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_dismiss_modal_v1(
    plainroot_ui_context *context);
/** Dismisses an active modal synchronously and invokes its callback before
 * returning. Intended for owner teardown when there will be no more frames to
 * finish an animated sheet dismissal. Interactive dismissal should use the
 * animated function above. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_context_dismiss_modal_immediately_v1(
    plainroot_ui_context *context);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_set_flex_v1(
    plainroot_ui_widget *widget, float flex_weight);
/** Lower bounds for natural measurement, before margins. Zero clears an axis.
 * Parent constraints can still shrink the assigned bounds in a small window. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_set_minimum_size_v1(
    plainroot_ui_widget *widget, float width, float height);
/** Default semantic surface for a container, below stylesheet declarations.
 * UINT32_MAX clears it. Does not change layout or rounded-corner policy. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_set_surface_color_role_v1(
    plainroot_ui_widget *widget, uint32_t color_role);
/** Rounded widget surfaces inherit the context theme radius by default. Set an
 * override from 0 through 256 logical units, or reset to follow future theme
 * changes. The getter returns the effective radius and whether it still
 * follows the theme. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_set_corner_radius_v1(
    plainroot_ui_widget *widget, float corner_radius);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_reset_corner_radius_v1(
    plainroot_ui_widget *widget);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_get_corner_radius_v1(
    const plainroot_ui_widget *widget, float *corner_radius,
    uint32_t *uses_theme_default);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_set_text_v1(
    plainroot_ui_widget *widget, const char *utf8, uint32_t utf8_length);
typedef struct plainroot_ui_text_color_range_v1 {
  uint32_t struct_size;
  uint32_t color_role;
  size_t begin_utf8_byte;
  size_t end_utf8_byte;
} plainroot_ui_text_color_range_v1;

/** Copy end-exclusive color ranges for the current text, in ascending order
 * with no overlap and endpoints on UTF-8 boundaries. Passing zero clears
 * the ranges. Successful changes to the text bytes clear existing ranges.
 * Colors resolve at paint time, without changing shaping or selection.
 * A shaped cluster uses the color at its first logical byte. Call on the
 * context thread and schedule a redraw as needed. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_text_area_set_color_ranges_v1(
    plainroot_ui_widget *text_area, const plainroot_ui_text_color_range_v1 *ranges,
    size_t count);
/** Set a text area's visible text and zero or more cached summaries for its
 * bounded lines. Each line_start_utf8_byte points to a logical line start in
 * utf8; the summary may describe the full source line while utf8 contains only
 * its visible slice. Summary metadata is copied and invalidated by edits. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_text_area_set_text_with_ascii_summaries_v1(
    plainroot_ui_widget *text_area, const char *utf8, uint32_t utf8_length,
    const plainroot_ui_text_area_ascii_summary_v1 *summaries,
    size_t summary_count);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_text_area_set_text_with_paragraph_summaries_v1(
    plainroot_ui_widget *text_area, const char *utf8, uint32_t utf8_length,
    const plainroot_ui_text_area_paragraph_summary_v1 *summaries,
    size_t summary_count);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_text_area_set_text_with_paragraph_summaries_v2(
    plainroot_ui_widget *text_area, const char *utf8, uint32_t utf8_length,
    const plainroot_ui_text_area_paragraph_summary_v2 *summaries,
    size_t summary_count);
/** V3 preserves the V2 summary contract and associates each entry with a
 * document identity. All entries in one update describe the same document
 * revision. Changing identity or revision discards stale async analysis. This
 * enables cached full-paragraph bidi/script analysis and bounded range
 * shaping while a large paragraph is viewed incrementally. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_text_area_set_text_with_paragraph_summaries_v3(
    plainroot_ui_widget *text_area, const char *utf8, uint32_t utf8_length,
    const plainroot_ui_text_area_paragraph_summary_v3 *summaries,
    size_t summary_count);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_text_area_set_text_with_paragraph_summaries_v4(
    plainroot_ui_widget *text_area, const char *utf8, uint32_t utf8_length,
    const plainroot_ui_text_area_paragraph_summary_v4 *summaries,
    size_t summary_count);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_text_area_set_text_with_paragraph_summaries_v5(
    plainroot_ui_widget *text_area, const char *utf8, uint32_t utf8_length,
    const plainroot_ui_text_area_paragraph_summary_v5 *summaries,
    size_t summary_count);
/** Opt a text area into background analysis for complete paragraph summaries.
 * Until analysis is ready, the visible line is shaped from its own text. A
 * context wakeup callback should be installed so the owner can schedule a
 * redraw when full paragraph analysis completes. Disabled by default. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_text_area_set_async_paragraph_analysis_v1(
    plainroot_ui_widget *text_area, uint32_t enabled);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_widget_set_accessible_name_v1(
    plainroot_ui_widget *widget, const char *utf8, uint32_t utf8_length);
/** Set or clear supplemental localized text exposed with the accessible name.
 * It can describe an action or provide context not visible in the control. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_widget_set_accessible_description_v1(
    plainroot_ui_widget *widget, const char *utf8, uint32_t utf8_length);
/** A badge is a non-interactive top-end adornment. It mirrors to the logical
 * end in RTL, uses tertiary/on-tertiary theme roles, and does not change the
 * widget's layout or hit target. DOT has no visible label; LABEL requires a
 * visible UTF-8 label. Both require a localized accessible description such
 * as "3 unread messages". Use clear_badge to hide it. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_set_badge_v1(
    plainroot_ui_widget *widget, uint32_t variant,
    const char *label_utf8, uint32_t label_length,
    const char *accessible_description_utf8,
    uint32_t accessible_description_length);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_widget_clear_badge_v1(plainroot_ui_widget *widget);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_set_render_callback_v1(
    plainroot_ui_widget *widget, plainroot_ui_widget_render_fn callback,
    void *user_data);
/** Installs optional pointer/key, committed-text, and scroll callbacks for a
 * custom control. A widget with input or text callbacks joins keyboard focus
 * traversal. Scroll callbacks are offered deltas before ancestor scroll areas. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_widget_set_input_callbacks_v1(
    plainroot_ui_widget *widget, plainroot_ui_widget_input_fn input_callback,
    plainroot_ui_widget_text_input_fn text_callback,
    plainroot_ui_widget_scroll_fn scroll_callback, void *user_data);
/** Set opt-in pointer callbacks independently of the existing input handlers.
 * user_data is borrowed until callbacks are replaced or the widget is removed.
 * Replacing the middle callback cancels its interaction before replacement.
 * A callback may change the widget tree and must not destroy the UI context. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_widget_set_pointer_callbacks_v1(
    plainroot_ui_widget *widget, plainroot_ui_widget_scroll_input_fn scroll,
    plainroot_ui_widget_middle_fn middle, void *user_data);
/** Overrides the role reported by the accessibility tree for a custom
 * control. For a plot, set PLAINROOT_UI_WIDGET_CHART and provide a localized
 * accessible name and description. The underlying widget retains its
 * rendering, layout, and input behavior. Pass zero to restore its default
 * role. Must be called on the thread that owns the widget. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_widget_set_accessibility_role_v1(
    plainroot_ui_widget *widget, uint32_t role);
/** Set or clear a form field's visible error. Empty text clears the error. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_form_field_set_error_v1(
    plainroot_ui_widget *field, const char *utf8, uint32_t utf8_length);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_insert_text_v1(
    plainroot_ui_context *context, const char *utf8, uint32_t utf8_length);
/** Returns the current text selection as borrowed UTF-8. The pointer remains
 * valid until the next UI context operation that changes its selection or
 * text. A password field always returns an empty selection. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_get_selection_v1(
    plainroot_ui_context *context, const char **utf8, uint32_t *utf8_length);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_text_field_get_text_v1(
    const plainroot_ui_widget *widget, const char **utf8, uint32_t *utf8_length);
/** Submit on an unmodified Enter press and release in the same focused field.
 * Pass NULL to remove the callback. The caller owns user_data. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_text_field_set_submit_callback_v1(
    plainroot_ui_widget *widget, plainroot_ui_value_changed_fn submitted, void *user_data);
/** Text-area cursor and selection positions are UTF-8 byte offsets. Set rejects
 * offsets inside a code point. The getter returns anchor and cursor separately
 * so callers can preserve selection direction. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_text_area_get_selection_v1(
    const plainroot_ui_widget *text_area, size_t *anchor_utf8_byte,
    size_t *cursor_utf8_byte);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_text_area_set_selection_v1(
    plainroot_ui_widget *text_area, size_t anchor_utf8_byte,
    size_t cursor_utf8_byte);
/** V2 preserves the visual caret side at ambiguous bidirectional boundaries.
 * Affinities use plainroot_render_text_caret_affinity_v1 values. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_text_area_get_selection_v2(
    const plainroot_ui_widget *text_area, size_t *anchor_utf8_byte,
    size_t *cursor_utf8_byte, uint32_t *anchor_affinity,
    uint32_t *cursor_affinity);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_text_area_set_selection_v2(
    plainroot_ui_widget *text_area, size_t anchor_utf8_byte,
    size_t cursor_utf8_byte, uint32_t anchor_affinity,
    uint32_t cursor_affinity);
/** Observe the settled anchor and cursor when an input event changes the
 * selection or focuses this textarea, or when a selection setter changes the
 * byte offsets. Read both offsets with the selection getter. Observe text
 * edits through the existing value-changed callback. Pass NULL to remove the
 * observer. The callback must not throw and its data is borrowed. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_text_area_set_selection_callback_v1(
    plainroot_ui_widget *text_area, plainroot_ui_value_changed_fn changed,
    void *user_data);
/** Optional, one-based line-number gutter. Disabled by default. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_text_area_get_line_numbers_v1(
    const plainroot_ui_widget *text_area, uint32_t *enabled);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_text_area_set_line_numbers_v1(
    plainroot_ui_widget *text_area, uint32_t enabled);
/** Zero wraps at the viewport width. Values 1 through 1000 limit wrapping to
 * the smaller of the viewport and that many digit advances in the active font.
 * A guide marks the requested column when it fits inside the text area.
 * Changing the column does not edit text or notify the value-change callback. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_text_area_set_wrap_column_v1(
    plainroot_ui_widget *text_area, uint32_t column);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_text_area_get_wrap_column_v1(
    const plainroot_ui_widget *text_area, uint32_t *column);
/** Scrolls within the loaded text if it has soft wraps. moved reports whether
 * any visual rows moved, so a document viewport can handle its outer boundary. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_text_area_scroll_wrapped_rows_v1(
    plainroot_ui_widget *text_area, int32_t rows, uint32_t *moved);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_checkbox_get_checked_v1(
    const plainroot_ui_widget *widget, uint32_t *checked);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_checkbox_set_checked_v1(
    plainroot_ui_widget *widget, uint32_t checked);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_switch_get_checked_v1(
    const plainroot_ui_widget *widget, uint32_t *checked);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_switch_set_checked_v1(
    plainroot_ui_widget *widget, uint32_t checked);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_radio_group_get_value_v1(
    const plainroot_ui_widget *group, int32_t *value, uint32_t *has_value);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_radio_group_set_value_v1(
    plainroot_ui_widget *group, int32_t value);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_bounds_v1(
    const plainroot_ui_widget *widget, plainroot_ui_rect_v1 *bounds);
/** Window-space bounds after applying ancestor scroll content scales. The
 * rectangle is unclipped. The regular bounds query reports layout geometry. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_visual_bounds_v1(
    const plainroot_ui_widget *widget, plainroot_ui_rect_v1 *bounds);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_accessibility_v1(
    const plainroot_ui_widget *widget,
    plainroot_ui_accessibility_info_v1 *information);
/** Accessibility traversal exposes the current root and its direct children.
 * Node identifiers are unique and never reused during one context lifetime;
 * widget pointers and IDs remain valid until that widget is destroyed. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_context_get_accessibility_root_v1(
    const plainroot_ui_context *context, const plainroot_ui_widget **root);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_widget_get_accessibility_id_v1(
    const plainroot_ui_widget *widget, uint64_t *node_id);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_widget_accessibility_child_count_v1(
    const plainroot_ui_widget *widget, size_t *child_count);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_widget_accessibility_child_at_v1(
    const plainroot_ui_widget *widget, size_t index,
    const plainroot_ui_widget **child);
/** Performs a semantic accessibility action. DEFAULT activates actionable
 * controls and focuses editable controls; FOCUS applies to keyboard-focusable
 * controls and may be requested before the first layout; INCREMENT and
 * DECREMENT apply to sliders and number steppers. EXPAND and COLLAPSE set the
 * state of a disclosure, dropdown, or expandable tree item. EXPAND on a
 * split button invokes its secondary action. SELECT applies to tabs,
 * selectable tree items, radio buttons, button group options, and list box
 * options. Disabled, inactive, or unsupported actions return INVALID_ARGUMENT. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_widget_accessibility_perform_action_v1(
    plainroot_ui_widget *widget, uint32_t action);
/** Reads one queued accessibility event. An empty queue returns OK with
 * changes set to zero. Announcements are copied into the context and returned
 * as borrowed UTF-8 valid until the next call to this function. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_context_next_accessibility_event_v1(
    plainroot_ui_context *context,
    plainroot_ui_accessibility_event_v1 *event);
/** Queues a live announcement for a screen-reader bridge. Text is copied. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_context_announce_accessibility_v1(
    plainroot_ui_context *context, const plainroot_ui_widget *source,
    const char *message_utf8, uint32_t message_length, uint32_t priority);

/** Layout assigns the root the supplied bounds and arranges all descendants.
 * Below 600 logical units, the default 16-unit theme uses compact typography:
 * display labels reduce by one fifth, headlines by fifteen percent, and title,
 * body, and rich text by one eighth, with a 14-unit minimum. Smaller styles,
 * larger custom theme fonts, component labels, and control hit areas keep their
 * scale.
 * Emit appends commands to the supplied list; callers clear it between frames. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_layout_v1(
    plainroot_ui_context *context, const plainroot_ui_rect_v1 *bounds);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_emit_v1(
    plainroot_ui_context *context, plainroot_render_command_list_v2 *commands);
/* Omit the default surface behind the root for composited overlays. Widgets,
 * modals and popups still render according to the context's theme. */
enum { PLAINROOT_UI_EMIT_NO_SURFACE = 1u << 0 };
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_emit_v2(
    plainroot_ui_context *context, plainroot_render_command_list_v2 *commands,
    uint32_t flags);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_handle_event_v1(
    plainroot_ui_context *context, const plainroot_ui_event_v1 *event);
/** V2 reports event handling: zero is unhandled, one is handled with normal
 * toolkit defaults, PLAINROOT_UI_EVENT_HANDLED_NO_DEFAULT is handled with
 * toolkit defaults suppressed, and PLAINROOT_UI_EVENT_HANDLED_NO_DEFAULT_NO_REDRAW
 * is handled without an immediate refresh. A custom callback may return
 * PLAINROOT_UI_EVENT_UNHANDLED_NO_REDRAW to let the built-in widget process
 * the event while deferring the caller's immediate refresh. An unhandled key
 * event allows toolkit shortcuts to run after focused controls have first
 * refusal. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_handle_event_v2(
    plainroot_ui_context *context, const plainroot_ui_event_v1 *event,
    uint8_t *handled);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_has_modal_v1(
    const plainroot_ui_context *context, uint8_t *is_open);

#ifdef __cplusplus
}
#endif

#endif
