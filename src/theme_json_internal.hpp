#pragma once

#include <jansson.h>

#include <memory>

namespace plainroot::ui::theme_json {

struct JsonDeleter {
  void operator()(json_t* value) const noexcept {
    if (value != nullptr) json_decref(value);
  }
};

using JsonDocument = std::unique_ptr<json_t, JsonDeleter>;

inline JsonDocument parse(const char* data, size_t length,
                          json_error_t* error) {
  return JsonDocument(json_loadb(data, length, 0, error));
}

inline bool is_number(const json_t* value) {
  return json_is_integer(value) || json_is_real(value);
}

inline double number_value(const json_t* value) {
  return json_number_value(value);
}

inline json_t* theme_object(json_t* root) {
  if (!json_is_object(root)) return nullptr;
  json_t* snapshot = json_object_get(root, "ui_theme");
  if (snapshot == nullptr) return root;
  return json_is_object(snapshot) ? snapshot : nullptr;
}

inline bool out_of_memory(const json_error_t& error) {
  return json_error_code(&error) == json_error_out_of_memory;
}

}  // namespace plainroot::ui::theme_json
