#include "widgets_internal.hpp"
#include "material_metrics.hpp"

#include <algorithm>
#include <cmath>

namespace {

bool is_view_switcher(const lattice_ui_widget* widget) {
  return widget != nullptr &&
      (widget->role == LATTICE_UI_WIDGET_VIEW_SWITCHER ||
       widget->role == LATTICE_UI_WIDGET_TABS);
}

bool contains_descendant(const lattice_ui_widget* root,
                         const lattice_ui_widget* candidate) {
  if (root == nullptr || candidate == nullptr) return false;
  if (root == candidate) return true;
  for (const auto* child : root->children)
    if (contains_descendant(child, candidate)) return true;
  return false;
}

}  // namespace

namespace lattice::ui::widgets {

float tabs_header_height_internal(const lattice_ui_widget* tabs) {
  if (tabs == nullptr || tabs->owner == nullptr) return 0.0F;
  const float label_height = tabs->owner->theme.font_size * 1.25F;
  return std::max(lattice::ui::material::kTabHeight,
      label_height + lattice::ui::widgets::spacing_token_internal(
          tabs->owner, LATTICE_UI_SPACE_6));
}

bool tabs_header_contains_internal(const lattice_ui_widget* tabs,
                                   float x, float y) {
  return tabs != nullptr && tabs->role == LATTICE_UI_WIDGET_TABS &&
      !tabs->children.empty() && x >= tabs->bounds.x &&
      x < tabs->bounds.x + tabs->bounds.width && y >= tabs->bounds.y &&
      y < tabs->bounds.y + tabs_header_height_internal(tabs);
}

void view_switch_set_active_internal(lattice_ui_widget* switcher,
                                     uint32_t index) {
  if (!is_view_switcher(switcher) || index >= switcher->children.size() ||
      switcher->active_index == index)
    return;
  auto* old_view = switcher->children[switcher->active_index];
  switcher->active_index = index;
  if (switcher->role == LATTICE_UI_WIDGET_TABS &&
      switcher->owner->focused != switcher &&
      contains_descendant(old_view, switcher->owner->focused))
    switcher->owner->focused = switcher;
  else if (switcher->role == LATTICE_UI_WIDGET_VIEW_SWITCHER &&
           contains_descendant(old_view, switcher->owner->focused))
    switcher->owner->focused = nullptr;
  mark_dirty(switcher->owner);
}

void tabs_select_pointer_internal(lattice_ui_widget* tabs, float x) {
  if (tabs == nullptr || tabs->role != LATTICE_UI_WIDGET_TABS ||
      tabs->children.empty() || tabs->bounds.width <= 0.0F)
    return;
  const float offset = std::clamp(x - tabs->bounds.x, 0.0F,
                                  std::nextafter(tabs->bounds.width, 0.0F));
  const size_t index = static_cast<size_t>(offset / tabs->bounds.width *
      static_cast<float>(tabs->children.size()));
  view_switch_set_active_internal(tabs, static_cast<uint32_t>(
      std::min(index, tabs->children.size() - 1)));
}

}  // namespace lattice::ui::widgets

extern "C" lattice_ui_widget* lattice_ui_view_switcher_create_v1(
    lattice_ui_context* context, float flex_weight) {
  return lattice::ui::widgets::create_widget_internal(
      context, LATTICE_UI_WIDGET_VIEW_SWITCHER, flex_weight);
}

extern "C" lattice_ui_result_v1 lattice_ui_view_switcher_get_active_v1(
    const lattice_ui_widget* switcher, uint32_t* index) {
  if (switcher == nullptr || index == nullptr ||
      switcher->role != LATTICE_UI_WIDGET_VIEW_SWITCHER ||
      !lattice::ui::widgets::owns_widget(switcher->owner, switcher))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  *index = switcher->active_index;
  return LATTICE_UI_RESULT_OK;
}

extern "C" lattice_ui_result_v1 lattice_ui_view_switcher_set_active_v1(
    lattice_ui_widget* switcher, uint32_t index) {
  if (switcher == nullptr ||
      switcher->role != LATTICE_UI_WIDGET_VIEW_SWITCHER ||
      !lattice::ui::widgets::owns_widget(switcher->owner, switcher) ||
      index >= switcher->children.size())
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  lattice::ui::widgets::view_switch_set_active_internal(switcher, index);
  return LATTICE_UI_RESULT_OK;
}

extern "C" lattice_ui_widget* lattice_ui_tabs_create_v1(
    lattice_ui_context* context, float flex_weight) {
  return lattice::ui::widgets::create_widget_internal(
      context, LATTICE_UI_WIDGET_TABS, flex_weight);
}

extern "C" lattice_ui_widget* lattice_ui_tab_create_v1(
    lattice_ui_context* context, const char* label_utf8,
    uint32_t label_length) {
  if (context == nullptr || label_utf8 == nullptr || label_length == 0)
    return nullptr;
  auto* page = lattice::ui::widgets::create_widget_internal(
      context, LATTICE_UI_WIDGET_TAB, 0.0F);
  if (page == nullptr) return nullptr;
  if (lattice::ui::widgets::set_widget_text_internal(
          page, std::string(label_utf8, label_length)) !=
      LATTICE_UI_RESULT_OK)
    return nullptr;
  return page;
}

extern "C" lattice_ui_result_v1 lattice_ui_tabs_get_active_v1(
    const lattice_ui_widget* tabs, uint32_t* index) {
  if (tabs == nullptr || index == nullptr ||
      tabs->role != LATTICE_UI_WIDGET_TABS ||
      !lattice::ui::widgets::owns_widget(tabs->owner, tabs))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  *index = tabs->active_index;
  return LATTICE_UI_RESULT_OK;
}

extern "C" lattice_ui_result_v1 lattice_ui_tabs_set_active_v1(
    lattice_ui_widget* tabs, uint32_t index) {
  if (tabs == nullptr || tabs->role != LATTICE_UI_WIDGET_TABS ||
      !lattice::ui::widgets::owns_widget(tabs->owner, tabs) ||
      index >= tabs->children.size())
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  lattice::ui::widgets::view_switch_set_active_internal(tabs, index);
  return LATTICE_UI_RESULT_OK;
}
