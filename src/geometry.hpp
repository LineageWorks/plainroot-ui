#pragma once

#include <lattice/ui/ui.h>

#include <cmath>

namespace lattice::ui::internal {

inline bool finite_nonnegative(float value) {
  return std::isfinite(value) && value >= 0.0F;
}

inline bool valid_rect(const lattice_ui_rect_v1* rect) {
  return rect != nullptr && rect->struct_size >= sizeof(*rect) &&
         std::isfinite(rect->x) && std::isfinite(rect->y) &&
         finite_nonnegative(rect->width) &&
         finite_nonnegative(rect->height);
}

}  // namespace lattice::ui::internal
