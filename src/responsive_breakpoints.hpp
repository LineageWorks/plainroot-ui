#pragma once

#include <plainroot/ui/widgets.h>

namespace plainroot::ui::widgets {

inline uint32_t window_width_class_internal(float width) noexcept {
  if (width < 600.0F) return PLAINROOT_UI_WINDOW_WIDTH_CLASS_COMPACT;
  if (width < 840.0F) return PLAINROOT_UI_WINDOW_WIDTH_CLASS_MEDIUM;
  if (width < 1200.0F) return PLAINROOT_UI_WINDOW_WIDTH_CLASS_EXPANDED;
  if (width < 1600.0F) return PLAINROOT_UI_WINDOW_WIDTH_CLASS_LARGE;
  return PLAINROOT_UI_WINDOW_WIDTH_CLASS_EXTRA_LARGE;
}

inline uint32_t window_height_class_internal(float height) noexcept {
  if (height < 480.0F) return PLAINROOT_UI_WINDOW_HEIGHT_CLASS_COMPACT;
  if (height < 900.0F) return PLAINROOT_UI_WINDOW_HEIGHT_CLASS_MEDIUM;
  return PLAINROOT_UI_WINDOW_HEIGHT_CLASS_EXPANDED;
}

inline bool viewport_condition_matches_internal(
    const plainroot_ui_responsive_rule_v1& rule, float width,
    float height) noexcept {
  if (rule.width_class != PLAINROOT_UI_WINDOW_WIDTH_CLASS_ANY &&
      rule.width_class != window_width_class_internal(width))
    return false;
  if (rule.height_class != PLAINROOT_UI_WINDOW_HEIGHT_CLASS_ANY &&
      rule.height_class != window_height_class_internal(height))
    return false;
  if ((rule.constraint_flags & PLAINROOT_UI_RESPONSIVE_MIN_WIDTH) != 0U &&
      width < rule.min_width)
    return false;
  if ((rule.constraint_flags & PLAINROOT_UI_RESPONSIVE_MAX_WIDTH) != 0U &&
      width >= rule.max_width)
    return false;
  if ((rule.constraint_flags & PLAINROOT_UI_RESPONSIVE_MIN_HEIGHT) != 0U &&
      height < rule.min_height)
    return false;
  if ((rule.constraint_flags & PLAINROOT_UI_RESPONSIVE_MAX_HEIGHT) != 0U &&
      height >= rule.max_height)
    return false;
  return true;
}

}  // namespace plainroot::ui::widgets
