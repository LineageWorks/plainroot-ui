#ifndef PLAINROOT_UI_TEST_SUPPORT_HPP
#define PLAINROOT_UI_TEST_SUPPORT_HPP

#include <plainroot/ui/widgets.h>
#include <plainroot/render/render.h>

#include <cstdlib>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace ui_test {

inline bool require(bool condition, const char* message) {
  if (condition) return true;
  std::cerr << "FAIL: " << message << '\n';
  return false;
}

inline bool near(float actual, float expected, float epsilon = 0.01F) {
  return actual >= expected - epsilon && actual <= expected + epsilon;
}

inline std::vector<char> load_font() {
  std::vector<std::string> paths;
  if (const char* configured = std::getenv("PLAINROOT_UI_TEST_FONT"))
    paths.emplace_back(configured);
  paths.insert(paths.end(), {
      "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
      "/usr/share/fonts/TTF/DejaVuSans.ttf",
      "/usr/share/fonts/TTF/FiraSans-Regular.ttf",
      "/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf",
      "/usr/local/share/fonts/DejaVuSans.ttf",
  });
  for (const auto& path : paths) {
    std::ifstream input(path, std::ios::binary);
    if (!input) continue;
    std::vector<char> data{std::istreambuf_iterator<char>(input),
                           std::istreambuf_iterator<char>()};
    if (!data.empty()) return data;
  }
  for (const auto* directory : {"/usr/share/fonts", "/usr/local/share/fonts"}) {
    std::error_code error;
    for (std::filesystem::recursive_directory_iterator it(
             directory, std::filesystem::directory_options::skip_permission_denied,
             error), end;
         it != end; it.increment(error)) {
      if (error) {
        error.clear();
        continue;
      }
      if (!it->is_regular_file(error)) continue;
      auto extension = it->path().extension().string();
      for (auto& character : extension)
        character = static_cast<char>(std::tolower(character));
      if (extension != ".ttf" && extension != ".otf" && extension != ".ttc")
        continue;
      std::ifstream input(it->path(), std::ios::binary);
      if (!input) continue;
      std::vector<char> data{std::istreambuf_iterator<char>(input),
                             std::istreambuf_iterator<char>()};
      if (!data.empty()) return data;
    }
  }
  std::cerr << "No test font found. Set PLAINROOT_UI_TEST_FONT to a TTF/OTF file.\n";
  return {};
}

class Context {
 public:
  explicit Context(uint32_t text_direction = PLAINROOT_UI_TEXT_LTR,
                   const char* language = nullptr)
      : font_(load_font()) {
    if (font_.empty()) return;
    plainroot_ui_context_options_v1 options{};
    options.struct_size = sizeof(options);
    options.font_data = font_.data();
    options.font_data_size = font_.size();
    options.text_direction = text_direction;
    options.language = language != nullptr
        ? language
        : (text_direction == PLAINROOT_UI_TEXT_RTL ? "ar" : "en");
    context_ = plainroot_ui_context_create_v1(&options);
  }
  ~Context() { plainroot_ui_context_destroy(context_); }
  Context(const Context&) = delete;
  Context& operator=(const Context&) = delete;
  plainroot_ui_context* get() const { return context_; }
  explicit operator bool() const { return context_ != nullptr; }

 private:
  std::vector<char> font_;
  plainroot_ui_context* context_ = nullptr;
};

inline plainroot_ui_rect_v1 bounds(plainroot_ui_widget* widget) {
  plainroot_ui_rect_v1 result{};
  result.struct_size = sizeof(result);
  if (plainroot_ui_widget_bounds_v1(widget, &result) != PLAINROOT_UI_RESULT_OK)
    result.width = -1.0F;
  return result;
}

inline plainroot_ui_event_v1 event(uint32_t type, float x = 0.0F,
                                 float y = 0.0F, uint32_t key = 0) {
  plainroot_ui_event_v1 result{};
  result.struct_size = sizeof(result);
  result.type = type;
  result.key = key;
  result.x = x;
  result.y = y;
  return result;
}

inline bool add(plainroot_ui_widget* parent, plainroot_ui_widget* child) {
  return require(parent != nullptr && child != nullptr &&
                     plainroot_ui_widget_add_child_v1(parent, child) ==
                         PLAINROOT_UI_RESULT_OK,
                 "widget creation and child attachment");
}

inline bool layout(plainroot_ui_context* context, float x, float y, float width,
                   float height) {
  plainroot_ui_rect_v1 rect{};
  rect.struct_size = sizeof(rect);
  rect.x = x;
  rect.y = y;
  rect.width = width;
  rect.height = height;
  return require(plainroot_ui_context_layout_v1(context, &rect) ==
                     PLAINROOT_UI_RESULT_OK,
                 "context layout succeeds");
}

}  // namespace ui_test

#endif
