#include <lattice/ui/ui.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <new>
#include <vector>

namespace {

using Palette = std::array<std::array<float, 4>, LATTICE_UI_COLOR_ROLE_COUNT>;

constexpr Palette kLightColors{{
    {{0.96F, 0.97F, 0.99F, 1.0F}},  // canvas
    {{1.0F, 1.0F, 1.0F, 1.0F}},     // surface
    {{0.91F, 0.93F, 0.96F, 1.0F}},  // surface variant
    {{0.08F, 0.10F, 0.14F, 1.0F}},  // primary text
    {{0.30F, 0.33F, 0.39F, 1.0F}},  // secondary text
    {{0.12F, 0.30F, 0.72F, 1.0F}},  // accent
    {{1.0F, 1.0F, 1.0F, 1.0F}},     // text on accent
    {{0.78F, 0.35F, 0.02F, 1.0F}},  // focus
    {{0.70F, 0.08F, 0.12F, 1.0F}}, // danger
}};

constexpr Palette kDarkColors{{
    {{0.035F, 0.045F, 0.070F, 1.0F}}, // canvas
    {{0.075F, 0.090F, 0.130F, 1.0F}}, // surface
    {{0.12F, 0.15F, 0.21F, 1.0F}},    // surface variant
    {{0.94F, 0.95F, 0.98F, 1.0F}},    // primary text
    {{0.69F, 0.73F, 0.81F, 1.0F}},    // secondary text
    {{0.43F, 0.63F, 1.0F, 1.0F}},     // accent
    {{0.035F, 0.055F, 0.10F, 1.0F}},  // text on accent
    {{1.0F, 0.78F, 0.32F, 1.0F}},     // focus
    {{1.0F, 0.40F, 0.44F, 1.0F}},     // danger
}};

constexpr Palette kHighContrastColors{{
    {{0.0F, 0.0F, 0.0F, 1.0F}},       // canvas
    {{0.0F, 0.0F, 0.0F, 1.0F}},       // surface
    {{0.12F, 0.12F, 0.12F, 1.0F}},    // surface variant
    {{1.0F, 1.0F, 1.0F, 1.0F}},       // primary text
    {{0.88F, 0.88F, 0.88F, 1.0F}},    // secondary text
    {{0.20F, 0.45F, 1.0F, 1.0F}},    // accent
    {{1.0F, 1.0F, 1.0F, 1.0F}},       // text on accent
    {{1.0F, 0.95F, 0.0F, 1.0F}},      // focus
    {{1.0F, 0.25F, 0.25F, 1.0F}},    // danger
}};

bool finite_nonnegative(float value) {
  return std::isfinite(value) && value >= 0.0F;
}

bool valid_rect(const lattice_ui_rect_v1* rect) {
  return rect != nullptr && rect->struct_size >= sizeof(*rect) &&
         std::isfinite(rect->x) && std::isfinite(rect->y) &&
         finite_nonnegative(rect->width) &&
         finite_nonnegative(rect->height);
}

const Palette* palette_for(uint32_t preset) {
  switch (preset) {
    case LATTICE_UI_THEME_LIGHT:
      return &kLightColors;
    case LATTICE_UI_THEME_DARK:
      return &kDarkColors;
    case LATTICE_UI_THEME_HIGH_CONTRAST:
      return &kHighContrastColors;
    default:
      return nullptr;
  }
}

}  // namespace

extern "C" {

uint32_t lattice_ui_abi_version(void) { return LATTICE_UI_ABI_VERSION; }

lattice_ui_result_v1 lattice_ui_theme_default_v1(
    uint32_t preset, lattice_ui_theme_v1* theme) {
  if (theme == nullptr || theme->struct_size < sizeof(*theme))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  const Palette* palette = palette_for(preset);
  if (palette == nullptr) return LATTICE_UI_RESULT_INVALID_ARGUMENT;

  lattice_ui_theme_v1 value{};
  value.struct_size = sizeof(value);
  for (size_t role = 0; role < LATTICE_UI_COLOR_ROLE_COUNT; ++role)
    std::copy((*palette)[role].begin(), (*palette)[role].end(),
              value.colors[role]);
  value.font_size = 16.0F;
  value.line_height = 1.4F;
  value.spacing = 8.0F;
  value.control_radius = 6.0F;
  value.focus_width = preset == LATTICE_UI_THEME_HIGH_CONTRAST ? 3.0F : 2.0F;
  value.motion_scale = 1.0F;
  value.reduced_motion = 0;
  *theme = value;
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_result_v1 lattice_ui_theme_validate_v1(
    const lattice_ui_theme_v1* theme) {
  if (theme == nullptr || theme->struct_size < sizeof(*theme))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  for (const auto& color : theme->colors) {
    for (const float component : color) {
      if (!std::isfinite(component) || component < 0.0F || component > 1.0F)
        return LATTICE_UI_RESULT_INVALID_ARGUMENT;
    }
  }
  if (!std::isfinite(theme->font_size) || theme->font_size <= 0.0F ||
      theme->font_size > 4096.0F || !std::isfinite(theme->line_height) ||
      theme->line_height < 1.0F || theme->line_height > 4.0F ||
      !finite_nonnegative(theme->spacing) || theme->spacing > 256.0F ||
      !finite_nonnegative(theme->control_radius) ||
      theme->control_radius > 256.0F ||
      !finite_nonnegative(theme->focus_width) || theme->focus_width > 64.0F ||
      !std::isfinite(theme->motion_scale) || theme->motion_scale < 0.0F ||
      theme->motion_scale > 2.0F || theme->reduced_motion > 1U)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_result_v1 lattice_ui_theme_color_v1(
    const lattice_ui_theme_v1* theme, uint32_t role, float rgba[4]) {
  if (lattice_ui_theme_validate_v1(theme) != LATTICE_UI_RESULT_OK ||
      role >= LATTICE_UI_COLOR_ROLE_COUNT || rgba == nullptr)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  std::copy(theme->colors[role], theme->colors[role] + 4, rgba);
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_result_v1 lattice_ui_layout_linear_v1(
    uint32_t axis, float spacing, const lattice_ui_rect_v1* bounds,
    const lattice_ui_linear_item_v1* items, size_t item_count,
    lattice_ui_rect_v1* outputs) {
  if ((axis != LATTICE_UI_AXIS_HORIZONTAL &&
       axis != LATTICE_UI_AXIS_VERTICAL) ||
      !std::isfinite(spacing) || spacing < 0.0F || !valid_rect(bounds) ||
      (item_count != 0 && (items == nullptr || outputs == nullptr)))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  if (item_count == 0) return LATTICE_UI_RESULT_OK;

  for (size_t index = 0; index < item_count; ++index) {
    if (items[index].struct_size < sizeof(items[index]) ||
        outputs[index].struct_size < sizeof(outputs[index]) ||
        !finite_nonnegative(items[index].minimum_size) ||
        !finite_nonnegative(items[index].preferred_size) ||
        items[index].minimum_size > items[index].preferred_size ||
        !finite_nonnegative(items[index].flex_weight))
      return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  }

  try {
    const bool horizontal = axis == LATTICE_UI_AXIS_HORIZONTAL;
    const double main_extent = horizontal ? bounds->width : bounds->height;
    const double cross_extent = horizontal ? bounds->height : bounds->width;
    const double total_spacing =
        static_cast<double>(spacing) * static_cast<double>(item_count - 1);
    if (!std::isfinite(total_spacing) || total_spacing > main_extent)
      return LATTICE_UI_RESULT_INSUFFICIENT_SPACE;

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
      return LATTICE_UI_RESULT_INVALID_ARGUMENT;

    const double available = main_extent - total_spacing;
    if (preferred_total > available) {
      double deficit = preferred_total - available;
      double shrink_capacity = 0.0;
      for (size_t index = 0; index < item_count; ++index) {
        if (items[index].flex_weight > 0.0F)
          shrink_capacity += sizes[index] - items[index].minimum_size;
      }
      if (deficit > shrink_capacity + 1e-6)
        return LATTICE_UI_RESULT_INSUFFICIENT_SPACE;

      while (deficit > 1e-6) {
        double active_weight = 0.0;
        for (size_t index = 0; index < item_count; ++index) {
          if (items[index].flex_weight > 0.0F &&
              sizes[index] > items[index].minimum_size + 1e-6)
            active_weight += items[index].flex_weight;
        }
        if (active_weight <= 0.0)
          return LATTICE_UI_RESULT_INSUFFICIENT_SPACE;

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
          return LATTICE_UI_RESULT_INSUFFICIENT_SPACE;
        deficit = std::max(0.0, deficit - removed);
      }
    } else if (flex_total > 0.0) {
      const double extra = available - preferred_total;
      for (size_t index = 0; index < item_count; ++index) {
        if (items[index].flex_weight > 0.0F)
          sizes[index] += extra * items[index].flex_weight / flex_total;
      }
    }

    std::vector<lattice_ui_rect_v1> arranged(item_count);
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
        return LATTICE_UI_RESULT_INVALID_ARGUMENT;
      cursor += sizes[index] + spacing;
    }
    for (size_t index = 0; index < item_count; ++index) {
      const uint32_t output_size = outputs[index].struct_size;
      outputs[index] = arranged[index];
      outputs[index].struct_size = output_size;
    }
    return LATTICE_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return LATTICE_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return LATTICE_UI_RESULT_INTERNAL_ERROR;
  }
}

lattice_ui_result_v1 lattice_ui_emit_surface_v1(
    const lattice_ui_theme_v1* theme, uint32_t color_role,
    const lattice_ui_rect_v1* bounds, float corner_radius,
    lattice_render_command_list* commands) {
  if (lattice_ui_theme_validate_v1(theme) != LATTICE_UI_RESULT_OK ||
      color_role >= LATTICE_UI_COLOR_ROLE_COUNT || !valid_rect(bounds) ||
      !finite_nonnegative(corner_radius) || commands == nullptr)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;

  lattice_render_command_v1 command{};
  command.struct_size = sizeof(command);
  command.type = LATTICE_RENDER_COMMAND_RECTANGLE;
  std::copy(theme->colors[color_role], theme->colors[color_role] + 4,
            command.color);
  command.x = bounds->x;
  command.y = bounds->y;
  command.width = bounds->width;
  command.height = bounds->height;
  command.corner_radius = corner_radius;
  return lattice_render_command_list_emit(commands, &command) != 0
             ? LATTICE_UI_RESULT_OK
             : LATTICE_UI_RESULT_RENDER_ERROR;
}

}  // extern "C"
