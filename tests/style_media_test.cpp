#include "test_support.hpp"

#include <plainroot/ui/style.h>

#include <string_view>

using namespace ui_test;

namespace {

bool set_stylesheet(plainroot_ui_context* context, std::string_view css) {
  return require(plainroot_ui_context_set_stylesheet_v1(
                     context, css.data(), css.size()) == PLAINROOT_UI_RESULT_OK,
                 "sets responsive stylesheet");
}

bool check_label_x(plainroot_ui_context* context, plainroot_ui_widget* label,
                   float width, float height, float expected,
                   const char* message) {
  if (!layout(context, 10.0F, 20.0F, width, height)) return false;
  return require(near(bounds(label).x, 10.0F + expected), message);
}

}  // namespace

int main() {
  Context context;
  if (!context) return 1;
  auto* card = plainroot_ui_card_create_v1(
      context.get(), PLAINROOT_UI_CARD_FILLED, 1.0F);
  auto* label = plainroot_ui_label_create_v1(
      context.get(), "Responsive content", 18,
      PLAINROOT_UI_COLOR_ON_SURFACE_V3, 0.0F);
  constexpr char style_class[] = "responsive";
  if (!require(card != nullptr && label != nullptr,
               "creates responsive card and content") ||
      !require(plainroot_ui_widget_set_style_classes_v1(
                   card, style_class, sizeof(style_class) - 1) ==
                   PLAINROOT_UI_RESULT_OK,
               "assigns CSS class to card") ||
      !add(card, label) ||
      !require(plainroot_ui_context_set_root_v1(context.get(), card) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets responsive card as root"))
    return 1;

  constexpr std::string_view css = R"CSS(
.responsive { padding: 4px; }
@media (width < 600px) {
  .responsive { padding: 5px; }
}
@media (max-width: 500px) {
  .responsive { padding: 8px; }
}
@media (min-width: 600px) and (max-width: 839px) {
  .responsive { padding: 16px; }
}
@media (width >= 840px) {
  @media (height >= 480px) {
    .responsive { padding: 24px; }
  }
}
)CSS";
  if (!set_stylesheet(context.get(), css) ||
      !check_label_x(context.get(), label, 500.0F, 800.0F, 8.0F,
                     "legacy max-width query includes its boundary") ||
      !check_label_x(context.get(), label, 599.0F, 800.0F, 5.0F,
                     "strict relational query excludes the 600 boundary") ||
      !check_label_x(context.get(), label, 600.0F, 800.0F, 16.0F,
                     "legacy min/max query includes the minimum width") ||
      !check_label_x(context.get(), label, 839.0F, 800.0F, 16.0F,
                     "medium range stays active before the upper boundary") ||
      !check_label_x(context.get(), label, 840.0F, 479.0F, 4.0F,
                     "nested height condition excludes short viewports") ||
      !check_label_x(context.get(), label, 840.0F, 480.0F, 24.0F,
                     "nested media conditions combine with logical AND"))
    return 1;

  Context rtl(PLAINROOT_UI_TEXT_RTL, "ar");
  auto* rtl_card = plainroot_ui_card_create_v1(
      rtl.get(), PLAINROOT_UI_CARD_FILLED, 1.0F);
  auto* rtl_label = plainroot_ui_label_create_v1(
      rtl.get(), "RTL content", 11, PLAINROOT_UI_COLOR_ON_SURFACE_V3, 0.0F);
  if (!require(rtl && rtl_card != nullptr && rtl_label != nullptr,
               "creates responsive controls in RTL") ||
      !require(plainroot_ui_widget_set_style_classes_v1(
                   rtl_card, style_class, sizeof(style_class) - 1) ==
                   PLAINROOT_UI_RESULT_OK,
               "assigns CSS class to RTL card") ||
      !add(rtl_card, rtl_label) ||
      !require(plainroot_ui_context_set_root_v1(rtl.get(), rtl_card) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets RTL card as root") ||
      !set_stylesheet(rtl.get(), css) ||
      !check_label_x(rtl.get(), rtl_label, 390.0F, 844.0F, 8.0F,
                     "phone portrait width rule works in RTL") ||
      !check_label_x(rtl.get(), rtl_label, 844.0F, 390.0F, 4.0F,
                     "phone landscape uses current logical width in RTL") ||
      !check_label_x(rtl.get(), rtl_label, 768.0F, 1024.0F, 16.0F,
                     "tablet portrait width rule works in RTL") ||
      !check_label_x(rtl.get(), rtl_label, 1024.0F, 768.0F, 24.0F,
                     "tablet landscape width rule works in RTL") ||
      !check_label_x(rtl.get(), rtl_label, 1366.0F, 768.0F, 24.0F,
                     "laptop width rule works in RTL"))
    return 1;

  constexpr std::string_view invalid =
      "@media (width >= 600px) { .responsive { padding: invalid; } }";
  if (!require(plainroot_ui_context_set_stylesheet_v1(
                   context.get(), invalid.data(), invalid.size()) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
               "rejects an invalid stylesheet replacement") ||
      !check_label_x(context.get(), label, 840.0F, 480.0F, 24.0F,
                     "failed replacement preserves the active stylesheet"))
    return 1;

  constexpr std::string_view unsupported =
      "@media (orientation: portrait) { .responsive { padding: 2px; } }";
  if (!require(plainroot_ui_context_set_stylesheet_v1(
                   context.get(), unsupported.data(), unsupported.size()) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
               "rejects unsupported media features explicitly") ||
      !check_label_x(context.get(), label, 599.0F, 800.0F, 5.0F,
                     "unsupported replacement leaves the previous sheet active"))
    return 1;

  Context preview;
  auto* stage = plainroot_ui_scroll_area_create_v1(preview.get(), 0, 0, 1);
  auto* page = plainroot_ui_card_create_v1(preview.get(), PLAINROOT_UI_CARD_FILLED, 1);
  auto* page_label = plainroot_ui_label_create_v1(preview.get(), "Preview", 7,
      PLAINROOT_UI_COLOR_ON_SURFACE_V3, 0);
  if (!require(preview && stage && page && page_label, "creates scoped style widgets") ||
      !add(stage, page) || !add(page, page_label) ||
      plainroot_ui_widget_set_style_classes_v1(page, style_class, sizeof(style_class) - 1) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_context_set_root_v1(preview.get(), stage) != PLAINROOT_UI_RESULT_OK ||
      !set_stylesheet(preview.get(), css))
    return 1;
  const auto scoped_padding = [&](float width, float height, float expected) {
    return plainroot_ui_scroll_area_set_content_size_v1(stage, width, height) == PLAINROOT_UI_RESULT_OK &&
        layout(preview.get(), 0, 0, 1366, 768) &&
        near(bounds(page_label).x - bounds(page).x, expected);
  };
  if (!require(scoped_padding(390, 844, 8) && scoped_padding(844, 390, 4),
               "descendant media queries use the fixed viewport instead of the window"))
    return 1;

  constexpr std::string_view margins = R"CSS(
.responsive { margin: 1px 2px 3px 4px; }
@media (min-width: 600px) {
  .responsive { margin: 5px 6px 7px 8px; }
}
.responsive { padding: 3px; }
)CSS";
  const auto check_margin = [&](float width, float x, float y,
                                float horizontal, float vertical) {
    return layout(context.get(), 10.0F, 20.0F, width, 800.0F) &&
        near(bounds(card).x, 10.0F + x) && near(bounds(card).y, 20.0F + y) &&
        near(bounds(card).width, width - horizontal) &&
        near(bounds(card).height, 800.0F - vertical) &&
        near(bounds(label).x, 13.0F + x);
  };
  if (!set_stylesheet(context.get(), margins) ||
      !require(check_margin(599, 4, 1, 6, 4) &&
                   check_margin(600, 8, 5, 14, 12) &&
                   check_margin(599, 4, 1, 6, 4),
               "last matching margin sets all edges and preserves padding") ||
      !set_stylesheet(context.get(), ".responsive { padding: 3px; }") ||
      !require(check_margin(600, 0, 0, 0, 0),
               "rules without a margin leave all four edges at zero"))
    return 1;

  return 0;
}
