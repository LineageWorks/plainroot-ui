#pragma once

#include <plainroot/render/text.h>

#include <cstdint>
#include <memory>
#include <string>

struct plainroot_ui_text_area_visual_paragraph_key final {
  const plainroot_render_text_context* text_context = nullptr;
  std::uint64_t widget_id = 0;
  std::uint64_t document_id = 0;
  std::uint64_t document_revision = 0;
  std::uint64_t document_byte_base = 0;
  float font_size = 0.0F;
  std::uint32_t fallback_direction = 0;
  std::uint32_t paragraph_direction = 0;
  std::string language;

  bool operator==(const plainroot_ui_text_area_visual_paragraph_key&) const =
      default;
};

struct plainroot_ui_text_area_visual_paragraph_cache final {
  ~plainroot_ui_text_area_visual_paragraph_cache();

  std::shared_ptr<const std::string> source_utf8;
  plainroot_render_text_visual_paragraph_v1* paragraph = nullptr;
  plainroot_ui_text_area_visual_paragraph_key key;
  std::uint32_t status = 0;
  std::uint64_t retained_scratch_bytes = 0;
};

std::shared_ptr<plainroot_ui_text_area_visual_paragraph_cache>
plainroot_ui_text_area_visual_paragraph_cache_create(
    const plainroot_ui_text_area_visual_paragraph_key& key,
    std::shared_ptr<const std::string> source_utf8,
    std::uint64_t scratch_budget_bytes,
    plainroot_render_text_cancel_requested_fn_v1 cancel_requested = nullptr,
    void* cancel_user_data = nullptr);
