#pragma once

#include <plainroot/ui/ui.h>

#include <cmath>

namespace plainroot::ui::internal {

inline bool finite_nonnegative(float value) {
  return std::isfinite(value) && value >= 0.0F;
}

inline bool valid_rect(const plainroot_ui_rect_v1* rect) {
  return rect != nullptr && rect->struct_size >= sizeof(*rect) &&
         std::isfinite(rect->x) && std::isfinite(rect->y) &&
         finite_nonnegative(rect->width) &&
         finite_nonnegative(rect->height);
}

}  // namespace plainroot::ui::internal
