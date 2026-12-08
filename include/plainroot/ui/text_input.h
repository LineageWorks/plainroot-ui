/**
 * @file
 * @brief Text-input state, editing operations, and input-method synchronization.
 *
 * Connect editable state, selection, and input-method updates to the owning
 * widget. Read the operation's versioned contract for index units and
 * replacement ranges.
 */

#ifndef PLAINROOT_UI_TEXT_INPUT_H
#define PLAINROOT_UI_TEXT_INPUT_H
#include <plainroot/ui/widgets.h>
#ifdef __cplusplus
extern "C" {
#endif

/** A snapshot for a platform input method. Surrounding text is a bounded
 * UTF-8 slice. Cursor and anchor are byte offsets relative to the slice.
 * Passwords and custom controls expose no surrounding text. */
typedef struct plainroot_ui_text_input_state_v1 {
  uint32_t struct_size;
  uint64_t field_id;
  plainroot_ui_rect_v1 caret;
  uint8_t password, multiline, has_surrounding;
  uint32_t cursor, anchor;
  char surrounding[4001];
} plainroot_ui_text_input_state_v1;

typedef struct plainroot_ui_text_edit_v1 {
  uint32_t struct_size;
  uint64_t field_id;
  const char *preedit, *commit;
  int32_t cursor_begin, cursor_end;
  uint32_t delete_before, delete_after;
} plainroot_ui_text_edit_v1;

/** A zero field ID means that focus does not accept input. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_get_text_input_v1(
    plainroot_ui_context *context, plainroot_ui_text_input_state_v1 *state);
/** A null commit preserves the selection. An empty commit replaces it.
 * Preedit is transient and never changes the widget's stored value. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_apply_text_edit_v1(
    plainroot_ui_context *context, const plainroot_ui_text_edit_v1 *edit);
PLAINROOT_UI_API void plainroot_ui_context_clear_preedit_v1(plainroot_ui_context *context);
#ifdef __cplusplus
}
#endif
#endif
