#include "test_support.hpp"
#include "../src/widgets_internal.hpp"

#include <algorithm>

using namespace ui_test;

namespace {

struct RenderDestruction {
  plainroot_ui_widget* target = nullptr;
  plainroot_ui_result_v1 result = PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  uint32_t calls = 0;
};

struct DismissDestruction {
  plainroot_ui_widget* target = nullptr;
  plainroot_ui_widget* separate_target = nullptr;
  plainroot_ui_result_v1 result = PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  plainroot_ui_result_v1 separate_result = PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  uint32_t calls = 0;
};

int destroy_during_render(void* data, const plainroot_ui_rect_v1*,
                          const plainroot_ui_theme_v1*,
                          plainroot_render_command_list_v2*) {
  auto* state = static_cast<RenderDestruction*>(data);
  ++state->calls;
  state->result = plainroot_ui_widget_destroy_subtree_v1(state->target);
  return 1;
}

void destroy_during_dismiss(void* data, uint32_t) {
  auto* state = static_cast<DismissDestruction*>(data);
  ++state->calls;
  state->result = plainroot_ui_widget_destroy_subtree_v1(state->target);
  state->separate_result = plainroot_ui_widget_destroy_subtree_v1(state->separate_target);
}

bool overlay_surface_is_optional() {
  Context context;
  auto* ui = context.get();
  if (ui == nullptr) return false;
  auto* root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 1);
  if (!root || plainroot_ui_context_set_root_v1(ui, root) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 64, 64)) return false;
  auto* commands = plainroot_render_command_list_v2_create();
  if (!commands) return false;
  const bool transparent = plainroot_ui_context_emit_v2(ui, commands, PLAINROOT_UI_EMIT_NO_SURFACE) ==
      PLAINROOT_UI_RESULT_OK && plainroot_render_command_list_v2_count(commands) == 0;
  const bool opaque = plainroot_ui_context_emit_v1(ui, commands) == PLAINROOT_UI_RESULT_OK &&
      plainroot_render_command_list_v2_count(commands) == 1;
  plainroot_render_command_list_v2_destroy(commands);
  return transparent && opaque;
}

bool tree_removal_during_event() {
  Context context;
  auto* ui = context.get();
  if (!ui) return false;
  auto* root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 1);
  auto* tree = plainroot_ui_tree_create_v1(ui, "Tree", 4, 0, nullptr, nullptr);
  if (!add(root, tree) || plainroot_ui_context_set_root_v1(ui, root) != PLAINROOT_UI_RESULT_OK)
    return false;
  plainroot_ui_tree_node_v1 nodes[2]{};
  for (auto& node : nodes) {
    node.struct_size = sizeof(node);
    node.label_utf8 = "Node";
    node.label_length = 4;
    node.enabled = node.visible = 1;
    node.children_state = PLAINROOT_UI_TREE_CHILDREN_LOADED;
  }
  nodes[0].id = nodes[1].parent_id = 1;
  nodes[1].id = 2;
  nodes[0].can_have_children = nodes[0].expanded = 1;
  if (plainroot_ui_tree_apply_nodes_v1(tree, nodes, 2) != PLAINROOT_UI_RESULT_OK)
    return false;
  struct Removal {
    plainroot_ui_widget* tree;
    plainroot_ui_widget* group;
    bool detached = false;
  } removal{tree, tree->children.front()->children.back()};
  auto* button = plainroot_ui_button_create_v1(ui, "Remove", 6, 0,
      [](void* data, plainroot_ui_widget*) {
        auto& state = *static_cast<Removal*>(data);
        const uint64_t id = 1;
        state.detached = plainroot_ui_tree_remove_nodes_v1(state.tree, &id, 1) ==
            PLAINROOT_UI_RESULT_OK && state.group->children.empty();
      }, &removal);
  if (!add(root, button) || !layout(ui, 0, 0, 320, 180) ||
      plainroot_ui_widget_accessibility_perform_action_v1(
          button, PLAINROOT_UI_ACCESSIBILITY_ACTION_FOCUS) != PLAINROOT_UI_RESULT_OK)
    return false;
  auto enter = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, PLAINROOT_UI_KEY_ENTER);
  if (plainroot_ui_context_handle_event_v1(ui, &enter) != PLAINROOT_UI_RESULT_OK)
    return false;
  enter.type = PLAINROOT_UI_EVENT_KEY_UP;
  return plainroot_ui_context_handle_event_v1(ui, &enter) == PLAINROOT_UI_RESULT_OK &&
      removal.detached && tree->children.empty() && layout(ui, 0, 0, 320, 180);
}

bool owned_menu_lifetime() {
  Context context;
  auto* ui = context.get();
  if (!ui) return false;
  auto* root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 1);
  auto* view = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  auto* anchor = plainroot_ui_button_create_v1(ui, "Actions", 7, 0, nullptr, nullptr);
  auto* menu = plainroot_ui_menu_create_v1(ui, anchor, 0);
  auto* parent_item = plainroot_ui_menu_item_create_v1(ui, "More", 4, 0, nullptr, nullptr);
  auto* submenu = plainroot_ui_menu_create_v1(ui, nullptr, 0);
  RenderDestruction destruction{view};
  auto* action = plainroot_ui_menu_item_create_v1(ui, "Close view", 10, 0,
      [](void* data, plainroot_ui_widget*) {
        auto& state = *static_cast<RenderDestruction*>(data);
        ++state.calls;
        state.result = plainroot_ui_widget_destroy_subtree_v1(state.target);
      }, &destruction);
  if (!add(root, view) || !add(view, anchor) || !add(menu, parent_item) || !add(submenu, action) ||
      plainroot_ui_context_set_root_v1(ui, root) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_menu_item_set_submenu_v1(parent_item, submenu) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_menu_set_owner_v1(menu, view) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_menu_set_owner_v1(submenu, menu) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_menu_set_owner_v1(menu, action) != PLAINROOT_UI_RESULT_INVALID_ARGUMENT ||
      plainroot_ui_widget_add_child_v1(root, menu) != PLAINROOT_UI_RESULT_INVALID_ARGUMENT ||
      plainroot_ui_context_set_root_v1(ui, menu) != PLAINROOT_UI_RESULT_INVALID_ARGUMENT)
    return false;
  const auto menu_id = menu->accessibility_id;
  const auto submenu_id = submenu->accessibility_id;
  auto* temporary = plainroot_ui_label_create_v1(ui, "Temporary", 9, PLAINROOT_UI_COLOR_ON_SURFACE_V3, 0);
  if (!add(root, temporary) || !layout(ui, 0, 0, 390, 844) ||
      plainroot_ui_menu_set_open_v1(menu, 1) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_widget_destroy_subtree_v1(temporary) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_menu_set_open_v1(submenu, 1) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 390, 844))
    return false;
  plainroot_ui_event_v1 event{};
  event.struct_size = sizeof(event);
  event.type = PLAINROOT_UI_EVENT_KEY_DOWN;
  event.key = PLAINROOT_UI_KEY_ENTER;
  if (plainroot_ui_context_handle_event_v1(ui, &event) != PLAINROOT_UI_RESULT_OK ||
      destruction.calls != 1 || destruction.result != PLAINROOT_UI_RESULT_OK || ui->open_menu != nullptr)
    return false;
  return std::ranges::none_of(ui->widgets, [&](const auto& widget) {
    return widget->accessibility_id == menu_id || widget->accessibility_id == submenu_id;
  });
}

}  // namespace

int main() {
  if (!require(overlay_surface_is_optional(), "transparent overlays omit the default surface")) return 1;
  if (!require(tree_removal_during_event(), "removed Tree items detach before deferred destruction")) return 1;
  if (!require(owned_menu_lifetime(), "a view destroys its open menu tree at the callback boundary")) return 1;
  Context context;
  if (!require(static_cast<bool>(context), "UI context creation")) return 1;
  auto* ui = context.get();
  auto* root = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 8.0F, 1.0F);
  auto* card = plainroot_ui_card_create_v1(
      ui, PLAINROOT_UI_CARD_FILLED, 1.0F);
  auto* label = plainroot_ui_label_create_v1(
      ui, "Temporary", 9, PLAINROOT_UI_COLOR_ON_SURFACE_V3, 0.0F);
  RenderDestruction destruction{card};

  if (!require(root != nullptr && card != nullptr && label != nullptr,
               "creates a tree for destruction checks") ||
      !add(card, label) || !add(root, card) ||
      plainroot_ui_widget_set_render_callback_v1(
          card, destroy_during_render, &destruction) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_context_set_root_v1(ui, root) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0.0F, 0.0F, 320.0F, 180.0F))
    return 1;

  auto* commands = plainroot_render_command_list_v2_create();
  if (!require(commands != nullptr, "creates render commands") ||
      !require(plainroot_ui_widget_destroy_subtree_v1(root) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
               "protects the context root from destruction") ||
      !require(plainroot_ui_context_emit_v1(ui, commands) ==
                       PLAINROOT_UI_RESULT_OK &&
                   destruction.calls == 1 &&
                   destruction.result == PLAINROOT_UI_RESULT_OK,
               "defers subtree destruction until command emission completes")) {
    plainroot_render_command_list_v2_destroy(commands);
    return 1;
  }
  plainroot_render_command_list_v2_destroy(commands);

  auto* replacement = plainroot_ui_label_create_v1(
      ui, "Replacement", 11, PLAINROOT_UI_COLOR_ON_SURFACE_V3, 0.0F);
  if (!require(replacement != nullptr && add(root, replacement),
               "the parent remains usable after deferred destruction") ||
      !layout(ui, 0.0F, 0.0F, 320.0F, 180.0F))
    return 1;

  auto* temporary = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  auto* temporary_label = plainroot_ui_label_create_v1(
      ui, "Temporary", 9, PLAINROOT_UI_COLOR_ON_SURFACE_V3, 0);
  if (!add(root, temporary) || !add(temporary, temporary_label)) return 1;
  auto* modal = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 0.0F);
  auto* modal_label = plainroot_ui_label_create_v1(
      ui, "Modal", 5, PLAINROOT_UI_COLOR_ON_SURFACE_V3, 0.0F);
  DismissDestruction modal_destruction{modal, temporary};
  plainroot_ui_modal_options_v1 modal_options{};
  modal_options.struct_size = sizeof(modal_options);
  modal_options.dismiss_on_escape = 1;
  if (!require(modal != nullptr && modal_label != nullptr && add(modal, modal_label),
               "creates modal content") ||
      plainroot_ui_context_show_modal_v1(
          ui, modal, &modal_options, destroy_during_dismiss,
          &modal_destruction) != PLAINROOT_UI_RESULT_OK ||
      !require(plainroot_ui_widget_destroy_subtree_v1(modal) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
               "protects active modal content from destruction"))
    return 1;

  auto escape = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0,
                      PLAINROOT_UI_KEY_ESCAPE);
  uint8_t has_modal = 0;
  size_t remaining_children = 0;
  if (!require(plainroot_ui_context_handle_event_v1(ui, &escape) ==
                       PLAINROOT_UI_RESULT_OK &&
                   modal_destruction.calls == 1 &&
                   modal_destruction.result == PLAINROOT_UI_RESULT_OK &&
                   modal_destruction.separate_result == PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_has_modal_v1(ui, &has_modal) ==
                       PLAINROOT_UI_RESULT_OK &&
                   has_modal == 0,
               "defers both subtree destructions through modal dismissal") ||
      !require(plainroot_ui_widget_accessibility_child_count_v1(root, &remaining_children) ==
                       PLAINROOT_UI_RESULT_OK && remaining_children == 1,
               "detaches each destroyed subtree from its parent") ||
      !layout(ui, 0.0F, 0.0F, 320.0F, 180.0F))
    return 1;

  std::cout << "UI widget lifetime tests passed\n";
  return 0;
}
