#pragma once

#include <plainroot/render/text.h>

#include <cstdint>
#include <memory>
#include <string>

struct plainroot_ui_text_area_visual_paragraph_cache final {
  ~plainroot_ui_text_area_visual_paragraph_cache();

  std::shared_ptr<const std::string> source_utf8;
  plainroot_render_text_visual_paragraph_v1* paragraph = nullptr;
  const plainroot_render_text_context* text_context = nullptr;
  std::uint64_t document_id = 0;
  std::uint64_t document_revision = 0;
  std::uint64_t document_byte_base = 0;
  float font_size = 0.0F;
  std::uint32_t fallback_direction = 0;
  std::uint32_t paragraph_direction = 0;
  std::string language;
  std::uint32_t status = 0;
};
