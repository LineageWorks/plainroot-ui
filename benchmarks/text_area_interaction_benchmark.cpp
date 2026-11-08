#include <plainroot/ui/widgets.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
constexpr char kMixedPattern[] = "a\xd8\xb4"
                                 "a\xd7\xa9"
                                 "a ";

std::vector<char> load_font() {
  for (const char *path : {"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
                           "/usr/share/fonts/TTF/DejaVuSans.ttf"}) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
      continue;
    std::vector<char> bytes{std::istreambuf_iterator<char>(input),
                            std::istreambuf_iterator<char>()};
    if (!bytes.empty())
      return bytes;
  }
  return {};
}

struct ContextDeleter {
  void operator()(plainroot_ui_context *context) const {
    plainroot_ui_context_destroy(context);
  }
};

struct Samples {
  std::vector<double> microseconds;
  double median() {
    std::sort(microseconds.begin(), microseconds.end());
    return microseconds[microseconds.size() / 2];
  }
  double p95() {
    std::sort(microseconds.begin(), microseconds.end());
    const auto index = (microseconds.size() * 95 + 99) / 100 - 1;
    return microseconds[std::min(index, microseconds.size() - 1)];
  }
};

std::string repeated(std::size_t byte_count) {
  std::string value;
  value.reserve(byte_count);
  while (value.size() < byte_count)
    value.append(kMixedPattern, sizeof(kMixedPattern) - 1);
  return value;
}

std::string make_lines(std::size_t count, std::size_t bytes_per_line) {
  std::string line = repeated(bytes_per_line);
  std::string text;
  text.reserve((line.size() + 1) * count);
  for (std::size_t row = 0; row < count; ++row) {
    text.append(line);
    if (row + 1 < count)
      text.push_back('\n');
  }
  return text;
}

std::string make_mixed_lines(std::size_t count, std::size_t long_line_bytes,
                             std::size_t short_line_bytes) {
  std::string text;
  const std::string long_line = repeated(long_line_bytes);
  const std::string short_line = repeated(short_line_bytes);
  text.reserve((long_line.size() + short_line.size() * (count - 1)) + count - 1);
  for (std::size_t row = 0; row < count; ++row) {
    text.append(row == 0 ? long_line : short_line);
    if (row + 1 < count) text.push_back('\n');
  }
  return text;
}

Samples measure_document_copy_insert(const std::string &text) {
  Samples samples;
  constexpr std::size_t sample_count = 5;
  samples.microseconds.reserve(sample_count);
  for (std::size_t index = 0; index < sample_count; ++index) {
    const auto started = Clock::now();
    std::string candidate = text;
    candidate.insert(candidate.size() / 2, 1, 'x');
    const double elapsed =
        std::chrono::duration<double, std::micro>(Clock::now() - started)
            .count();
    if (candidate.size() != text.size() + 1)
      return {};
    samples.microseconds.push_back(elapsed);
  }
  return samples;
}

bool send(plainroot_ui_context *context, uint32_t type, uint32_t key, float x,
          float y) {
  plainroot_ui_event_v1 event{};
  event.struct_size = sizeof(event);
  event.type = type;
  event.key = key;
  event.x = x;
  event.y = y;
  return plainroot_ui_context_handle_event_v1(context, &event) ==
         PLAINROOT_UI_RESULT_OK;
}

bool measure_case(const char *name, const std::string &text,
                  std::size_t pointer_samples, std::size_t keyboard_samples,
                  std::size_t cursor_offset) {
  std::cerr << name << ": measuring document copy/insertion\n";
  Samples document_copy = measure_document_copy_insert(text);
  if (document_copy.microseconds.empty()) {
    std::cerr << name << ": document copy measurement failed\n";
    return false;
  }
  const auto font = load_font();
  if (font.empty()) {
    std::cerr << "DejaVu Sans is unavailable\n";
    return false;
  }
  plainroot_ui_context_options_v1 options{};
  options.struct_size = sizeof(options);
  options.font_data = font.data();
  options.font_data_size = font.size();
  options.text_direction = PLAINROOT_UI_TEXT_LTR;
  options.language = "en";
  std::unique_ptr<plainroot_ui_context, ContextDeleter> context(
      plainroot_ui_context_create_v1(&options));
  if (!context) {
    std::cerr << name << ": context creation failed\n";
    return false;
  }

  std::cerr << name << ": creating and shaping text area\n";
  const auto area_create_started = Clock::now();
  auto *area = plainroot_ui_text_area_create_v1(
      context.get(), text.data(), static_cast<uint32_t>(text.size()), nullptr,
      0, 0, 32, 1.0F, nullptr, nullptr);
  const double area_create_us =
      std::chrono::duration<double, std::micro>(Clock::now() -
                                                area_create_started)
          .count();
  auto *root = plainroot_ui_box_create_v1(
      context.get(), PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 0.0F);
  plainroot_ui_rect_v1 bounds{};
  bounds.struct_size = sizeof(bounds);
  plainroot_ui_rect_v1 window{sizeof(window), 0.0F, 0.0F, 1280.0F, 800.0F};
  if (area == nullptr || root == nullptr) {
    std::cerr << name << ": root or text area creation failed\n";
    return false;
  }
  if (plainroot_ui_widget_add_child_v1(root, area) != PLAINROOT_UI_RESULT_OK) {
    std::cerr << name << ": attaching text area failed\n";
    return false;
  }
  if (plainroot_ui_context_set_root_v1(context.get(), root) !=
      PLAINROOT_UI_RESULT_OK) {
    std::cerr << name << ": setting UI root failed\n";
    return false;
  }
  if (plainroot_ui_context_layout_v1(context.get(), &window) !=
      PLAINROOT_UI_RESULT_OK) {
    std::cerr << name << ": UI layout failed\n";
    return false;
  }
  if (plainroot_ui_widget_bounds_v1(area, &bounds) != PLAINROOT_UI_RESULT_OK) {
    std::cerr << name << ": text area bounds unavailable\n";
    return false;
  }

  const float x = bounds.x + bounds.width * 0.5F;
  const float y = bounds.y + 16.0F;
  std::cerr << name << ": building initial renderer caret map\n";
  const auto renderer_cache_started = Clock::now();
  const bool initial_pointer_down =
      send(context.get(), PLAINROOT_UI_EVENT_POINTER_DOWN, 0, x, y);
  const double renderer_cache_build_us =
      std::chrono::duration<double, std::micro>(Clock::now() -
                                                renderer_cache_started)
          .count();
  if (!initial_pointer_down) {
    std::cerr << name << ": initial pointer down failed\n";
    return false;
  }
  if (plainroot_ui_text_area_set_selection_v1(
          area, cursor_offset, cursor_offset) != PLAINROOT_UI_RESULT_OK) {
    std::cerr << name << ": selection positioning failed\n";
    return false;
  }
  if (!send(context.get(), PLAINROOT_UI_EVENT_POINTER_UP, 0, x, y)) {
    std::cerr << name << ": initial pointer up failed\n";
    return false;
  }
  const uint32_t first_key = text.find('\n') == std::string::npos
                                 ? PLAINROOT_UI_KEY_RIGHT
                                 : PLAINROOT_UI_KEY_DOWN;
  std::cerr << name << ": building initial UI caret cache\n";
  const auto caret_cache_started = Clock::now();
  const bool cache_key_ok =
      send(context.get(), PLAINROOT_UI_EVENT_KEY_DOWN, first_key, 0, 0) &&
      send(context.get(), PLAINROOT_UI_EVENT_KEY_UP, first_key, 0, 0);
  const double caret_cache_us = std::chrono::duration<double, std::micro>(
                                    Clock::now() - caret_cache_started)
                                    .count();
  if (!cache_key_ok ||
      plainroot_ui_text_area_set_selection_v1(
          area, cursor_offset, cursor_offset) != PLAINROOT_UI_RESULT_OK)
    return false;

  Samples pointer;
  pointer.microseconds.reserve(pointer_samples);
  for (std::size_t index = 0; index < pointer_samples; ++index) {
    const float sample_x =
        bounds.x + 24.0F + static_cast<float>((index * 37) % 1000);
    const auto started = Clock::now();
    const bool ok =
        send(context.get(), PLAINROOT_UI_EVENT_POINTER_DOWN, 0, sample_x, y);
    const auto elapsed =
        std::chrono::duration<double, std::micro>(Clock::now() - started)
            .count();
    if (!ok)
      return false;
    pointer.microseconds.push_back(elapsed);
    if (!send(context.get(), PLAINROOT_UI_EVENT_POINTER_UP, 0, sample_x, y))
      return false;
  }
  if (plainroot_ui_text_area_set_selection_v1(
          area, cursor_offset, cursor_offset) != PLAINROOT_UI_RESULT_OK)
    return false;
  Samples navigation;
  navigation.microseconds.reserve(keyboard_samples);
  const bool single_line = text.find('\n') == std::string::npos;
  for (std::size_t index = 0; index < keyboard_samples; ++index) {
    const uint32_t key = single_line ? PLAINROOT_UI_KEY_RIGHT
                                     : (index % 2 == 0 ? PLAINROOT_UI_KEY_DOWN
                                                       : PLAINROOT_UI_KEY_UP);
    const auto started = Clock::now();
    const bool ok = send(context.get(), PLAINROOT_UI_EVENT_KEY_DOWN, key, 0, 0);
    const auto elapsed =
        std::chrono::duration<double, std::micro>(Clock::now() - started)
            .count();
    if (!ok || !send(context.get(), PLAINROOT_UI_EVENT_KEY_UP, key, 0, 0))
      return false;
    navigation.microseconds.push_back(elapsed);
  }

  std::size_t anchor = 0;
  std::size_t cursor = 0;
  if (plainroot_ui_text_area_get_selection_v1(area, &anchor, &cursor) !=
      PLAINROOT_UI_RESULT_OK)
    return false;

  constexpr char edit[] = "x";
  std::cerr << name << ": measuring insertion and affected-line reshape\n";
  const auto edit_started = Clock::now();
  if (plainroot_ui_context_insert_text_v1(context.get(), edit, 1) !=
      PLAINROOT_UI_RESULT_OK)
    return false;
  const double edit_rebuild_us =
      std::chrono::duration<double, std::micro>(Clock::now() - edit_started)
          .count();
  if (plainroot_ui_text_area_get_selection_v1(area, &anchor, &cursor) !=
      PLAINROOT_UI_RESULT_OK)
    return false;
  const float bottom_y = bounds.y + bounds.height - 1.0F;
  std::cerr << name << ": rebuilding renderer caret map after edit\n";
  const auto post_edit_renderer_cache_started = Clock::now();
  const bool post_edit_pointer_down =
      send(context.get(), PLAINROOT_UI_EVENT_POINTER_DOWN, 0, x, bottom_y);
  const double post_edit_renderer_cache_us =
      std::chrono::duration<double, std::micro>(
          Clock::now() - post_edit_renderer_cache_started)
          .count();
  if (!post_edit_pointer_down ||
      !send(context.get(), PLAINROOT_UI_EVENT_POINTER_UP, 0, x, bottom_y))
    return false;
  if (plainroot_ui_text_area_set_selection_v1(area, anchor, cursor) !=
      PLAINROOT_UI_RESULT_OK)
    return false;
  std::cerr << name << ": rebuilding UI caret cache after edit\n";
  const auto post_edit_cache_started = Clock::now();
  const bool post_edit_key_ok =
      send(context.get(), PLAINROOT_UI_EVENT_KEY_DOWN, first_key, 0, 0) &&
      send(context.get(), PLAINROOT_UI_EVENT_KEY_UP, first_key, 0, 0);
  const double post_edit_cache_us = std::chrono::duration<double, std::micro>(
                                        Clock::now() - post_edit_cache_started)
                                        .count();
  if (!post_edit_key_ok)
    return false;
  if (plainroot_ui_text_area_get_selection_v1(area, &anchor, &cursor) !=
      PLAINROOT_UI_RESULT_OK)
    return false;
  std::cout << "case=" << name << " text_bytes=" << text.size()
            << " pointer_events=" << pointer_samples;
  if (!pointer.microseconds.empty())
    std::cout << " pointer_median_us=" << pointer.median()
              << " pointer_p95_us=" << pointer.p95();
  std::cout << " navigation_events=" << keyboard_samples;
  if (!navigation.microseconds.empty())
    std::cout << " navigation_median_us=" << navigation.median()
              << " navigation_p95_us=" << navigation.p95();
  std::cout << " text_area_create_us=" << area_create_us
            << " document_copy_insert_median_us=" << document_copy.median()
            << " document_copy_insert_p95_us=" << document_copy.p95()
            << " renderer_caret_map_build_us=" << renderer_cache_build_us
            << " caret_cache_build_us=" << caret_cache_us
            << " edit_rebuild_us=" << edit_rebuild_us
            << " post_edit_renderer_cache_us=" << post_edit_renderer_cache_us
            << " post_edit_caret_cache_build_us=" << post_edit_cache_us
            << " final_anchor=" << anchor << " final_cursor=" << cursor
            << '\n' << std::flush;
  return true;
}

} // namespace

int main(int argc, char **argv) {
  if (argc > 1) {
    const std::string mode = argv[1];
    const bool ascii_line = mode == "--ascii-line";
    const bool reduced_interactions = mode == "--line" || ascii_line;
    if (mode == "--lines") {
      if (argc != 4) {
        std::cerr << "usage: " << argv[0]
                  << " --lines row-count bytes-per-line\n";
        return 2;
      }
      char *count_end = nullptr;
      char *size_end = nullptr;
      const auto row_count = std::strtoull(argv[2], &count_end, 10);
      const auto bytes_per_line = std::strtoull(argv[3], &size_end, 10);
      if (count_end == argv[2] || *count_end != '\0' || row_count == 0 ||
          row_count > 64 || size_end == argv[3] || *size_end != '\0' ||
          bytes_per_line == 0 || bytes_per_line > UINT32_MAX) {
        std::cerr << "usage: " << argv[0]
                  << " --lines row-count bytes-per-line (1..64 rows)\n";
        return 2;
      }
      constexpr std::uint64_t pattern_bytes = sizeof(kMixedPattern) - 1;
      const std::uint64_t rounded_line_bytes =
          ((bytes_per_line + pattern_bytes - 1) / pattern_bytes) *
          pattern_bytes;
      if (rounded_line_bytes * row_count + row_count - 1 > UINT32_MAX) {
        std::cerr << "requested text area exceeds its 32-bit byte limit\n";
        return 2;
      }
      const std::string text =
          make_lines(static_cast<std::size_t>(row_count),
                     static_cast<std::size_t>(bytes_per_line));
      const std::string name = "lines-" + std::to_string(row_count) + "x" +
                               std::to_string(bytes_per_line);
      return measure_case(name.c_str(), text, 0, 0, text.size() / 2) ? 0 : 1;
    }
    if (mode == "--mixed-lines") {
      if (argc != 5) {
        std::cerr << "usage: " << argv[0]
                  << " --mixed-lines row-count long-row-bytes "
                     "short-row-bytes\n";
        return 2;
      }
      char *count_end = nullptr;
      char *long_end = nullptr;
      char *short_end = nullptr;
      const auto row_count = std::strtoull(argv[2], &count_end, 10);
      const auto long_bytes = std::strtoull(argv[3], &long_end, 10);
      const auto short_bytes = std::strtoull(argv[4], &short_end, 10);
      if (count_end == argv[2] || *count_end != '\0' || row_count < 2 ||
          row_count > 64 || long_end == argv[3] || *long_end != '\0' ||
          long_bytes == 0 || short_end == argv[4] || *short_end != '\0' ||
          short_bytes == 0 || short_bytes > long_bytes ||
          long_bytes > UINT32_MAX || short_bytes > UINT32_MAX) {
        std::cerr << "usage: " << argv[0]
                  << " --mixed-lines row-count long-row-bytes "
                     "short-row-bytes (2..64 rows)\n";
        return 2;
      }
      const std::uint64_t pattern_bytes = sizeof(kMixedPattern) - 1;
      const std::uint64_t long_size =
          ((long_bytes + pattern_bytes - 1) / pattern_bytes) * pattern_bytes;
      const std::uint64_t short_size =
          ((short_bytes + pattern_bytes - 1) / pattern_bytes) * pattern_bytes;
      if (long_size + (short_size + 1) * (row_count - 1) > UINT32_MAX) {
        std::cerr << "requested text area exceeds its 32-bit byte limit\n";
        return 2;
      }
      const std::string text = make_mixed_lines(
          static_cast<std::size_t>(row_count),
          static_cast<std::size_t>(long_bytes),
          static_cast<std::size_t>(short_bytes));
      const std::string name = "mixed-lines-" + std::to_string(row_count) +
                               "x" + std::to_string(long_bytes) + "+" +
                               std::to_string(row_count - 1) + "x" +
                               std::to_string(short_bytes);
      return measure_case(name.c_str(), text, 0, 0, text.size() / 2) ? 0 : 1;
    }
    const int first_size_argument = reduced_interactions ? 2 : 1;
    if (first_size_argument == argc) {
      std::cerr << "usage: " << argv[0]
                << " [single-line-byte-count ... | --line byte-count ... |"
                   " --ascii-line byte-count ...]\n";
      return 2;
    }
    for (int index = first_size_argument; index < argc; ++index) {
      char *end = nullptr;
      const auto byte_count = std::strtoull(argv[index], &end, 10);
      if (end == argv[index] || *end != '\0' || byte_count == 0 ||
          byte_count > UINT32_MAX) {
        std::cerr << "usage: " << argv[0]
                  << " [single-line-byte-count ...]\n";
        return 2;
      }
      const auto single_line = ascii_line
                                   ? std::string(byte_count, 'a')
                                   : repeated(byte_count);
      const std::string name =
          (ascii_line ? "ascii-line-" : "single-line-") +
          std::to_string(byte_count);
      if (!measure_case(name.c_str(), single_line,
                        reduced_interactions ? 0 : 20,
                        reduced_interactions ? 0 : 1000,
                        single_line.size() / 2))
        return 1;
    }
    return 0;
  }

  const auto single_line = repeated(64 * 1024);
  if (!measure_case("single-long-line", single_line, 20, 1000,
                    single_line.size() / 2))
    return 1;

  const auto many_lines = make_lines(1024, 64);
  if (!measure_case("many-short-lines", many_lines, 100, 1000, (512 * 65) + 32))
    return 1;
  return 0;
}
