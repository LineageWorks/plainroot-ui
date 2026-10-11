#include <plainroot/ui/ui.h>

#include "geometry.hpp"

#include <algorithm>
#include <cmath>
#include <new>
#include <vector>

extern "C" {

plainroot_ui_result_v1 plainroot_ui_layout_linear_v1(
    uint32_t axis, float spacing, const plainroot_ui_rect_v1* bounds,
    const plainroot_ui_linear_item_v1* items, size_t item_count,
    plainroot_ui_rect_v1* outputs) {
  if ((axis != PLAINROOT_UI_AXIS_HORIZONTAL &&
       axis != PLAINROOT_UI_AXIS_VERTICAL) ||
      !std::isfinite(spacing) || spacing < 0.0F ||
      !plainroot::ui::internal::valid_rect(bounds) ||
      (item_count != 0 && (items == nullptr || outputs == nullptr)))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (item_count == 0) return PLAINROOT_UI_RESULT_OK;

  for (size_t index = 0; index < item_count; ++index) {
    if (items[index].struct_size < sizeof(items[index]) ||
        outputs[index].struct_size < sizeof(outputs[index]) ||
        !plainroot::ui::internal::finite_nonnegative(
            items[index].minimum_size) ||
        !plainroot::ui::internal::finite_nonnegative(
            items[index].preferred_size) ||
        items[index].minimum_size > items[index].preferred_size ||
        !plainroot::ui::internal::finite_nonnegative(
            items[index].flex_weight))
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  }

  try {
    const bool horizontal = axis == PLAINROOT_UI_AXIS_HORIZONTAL;
    const double main_extent = horizontal ? bounds->width : bounds->height;
    const double cross_extent = horizontal ? bounds->height : bounds->width;
    const double total_spacing =
        static_cast<double>(spacing) * static_cast<double>(item_count - 1);
    if (!std::isfinite(total_spacing) || total_spacing > main_extent)
      return PLAINROOT_UI_RESULT_INSUFFICIENT_SPACE;

    std::vector<double> sizes(item_count);
    double preferred_total = 0.0;
    double flex_total = 0.0;
    for (size_t index = 0; index < item_count; ++index) {
      const auto& item = items[index];
      sizes[index] = item.preferred_size;
      preferred_total += sizes[index];
      flex_total += item.flex_weight;
    }
    if (!std::isfinite(preferred_total) || !std::isfinite(flex_total))
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

    const double available = main_extent - total_spacing;
    if (preferred_total > available) {
      double deficit = preferred_total - available;
      double shrink_capacity = 0.0;
      for (size_t index = 0; index < item_count; ++index) {
        if (items[index].flex_weight > 0.0F)
          shrink_capacity += sizes[index] - items[index].minimum_size;
      }
      if (deficit > shrink_capacity + 1e-6)
        return PLAINROOT_UI_RESULT_INSUFFICIENT_SPACE;

      while (deficit > 1e-6) {
        double active_weight = 0.0;
        for (size_t index = 0; index < item_count; ++index) {
          if (items[index].flex_weight > 0.0F &&
              sizes[index] > items[index].minimum_size + 1e-6)
            active_weight += items[index].flex_weight;
        }
        if (active_weight <= 0.0)
          return PLAINROOT_UI_RESULT_INSUFFICIENT_SPACE;

        double removed = 0.0;
        for (size_t index = 0; index < item_count; ++index) {
          if (items[index].flex_weight <= 0.0F) continue;
          const double capacity = sizes[index] - items[index].minimum_size;
          if (capacity <= 1e-6) continue;
          const double share = deficit * items[index].flex_weight /
                               active_weight;
          const double amount = std::min(capacity, share);
          sizes[index] -= amount;
          removed += amount;
        }
        if (removed <= 1e-9)
          return PLAINROOT_UI_RESULT_INSUFFICIENT_SPACE;
        deficit = std::max(0.0, deficit - removed);
      }
    } else if (flex_total > 0.0) {
      const double extra = available - preferred_total;
      for (size_t index = 0; index < item_count; ++index) {
        if (items[index].flex_weight > 0.0F)
          sizes[index] += extra * items[index].flex_weight / flex_total;
      }
    }

    std::vector<plainroot_ui_rect_v1> arranged(item_count);
    double cursor = horizontal ? bounds->x : bounds->y;
    for (size_t index = 0; index < item_count; ++index) {
      auto& rect = arranged[index];
      rect.struct_size = sizeof(rect);
      if (horizontal) {
        rect.x = static_cast<float>(cursor);
        rect.y = bounds->y;
        rect.width = static_cast<float>(sizes[index]);
        rect.height = static_cast<float>(cross_extent);
      } else {
        rect.x = bounds->x;
        rect.y = static_cast<float>(cursor);
        rect.width = static_cast<float>(cross_extent);
        rect.height = static_cast<float>(sizes[index]);
      }
      if (!std::isfinite(rect.x) || !std::isfinite(rect.y) ||
          !std::isfinite(rect.width) || !std::isfinite(rect.height))
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      cursor += sizes[index] + spacing;
    }
    for (size_t index = 0; index < item_count; ++index) {
      const uint32_t output_size = outputs[index].struct_size;
      outputs[index] = arranged[index];
      outputs[index].struct_size = output_size;
    }
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

}  // extern "C"
