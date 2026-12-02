#pragma once

#include "widget_text_area_visual_paragraph_cache.hpp"

#include <plainroot/ui/widgets.h>

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

class plainroot_ui_text_area_visual_paragraph_worker final {
 public:
  plainroot_ui_text_area_visual_paragraph_worker();
  ~plainroot_ui_text_area_visual_paragraph_worker();

  plainroot_ui_text_area_visual_paragraph_worker(
      const plainroot_ui_text_area_visual_paragraph_worker&) = delete;
  plainroot_ui_text_area_visual_paragraph_worker& operator=(
      const plainroot_ui_text_area_visual_paragraph_worker&) = delete;

  bool set_wakeup(plainroot_ui_text_analysis_wakeup_fn_v1 callback,
                  void* user_data) noexcept;
  bool request(
      const plainroot_ui_text_area_visual_paragraph_key& key,
      std::shared_ptr<const std::string> source_utf8,
      std::uint64_t scratch_budget_bytes) noexcept;
  std::shared_ptr<plainroot_ui_text_area_visual_paragraph_cache> find(
      const plainroot_ui_text_area_visual_paragraph_key& key) noexcept;
#ifdef PLAINROOT_UI_TEXT_ANALYSIS_CANCEL_PROFILE
  bool active_key_matches(
      const plainroot_ui_text_area_visual_paragraph_key& key) noexcept;
  std::uint64_t active_renderer_check_count(
      const plainroot_ui_text_area_visual_paragraph_key& key) noexcept;
  std::uint64_t cancelled_jobs_completed() noexcept;
  std::uint64_t renderer_cancelled_jobs_completed() noexcept;
#endif
  bool cancel_widget(std::uint64_t widget_id) noexcept;
  void discard_stale_document_state(std::uint64_t widget_id,
                                    std::uint64_t document_id,
                                    std::uint64_t document_revision) noexcept;
  void cancel_all() noexcept;

 private:
  struct Cancellation;
  struct Job;
  struct CachedParagraph;

  static int is_cancelled(void* user_data) noexcept;
  void run() noexcept;
  void cache_result(
      const plainroot_ui_text_area_visual_paragraph_key& key,
      std::shared_ptr<plainroot_ui_text_area_visual_paragraph_cache> result);

  std::mutex mutex_;
  std::condition_variable ready_;
  std::deque<Job> queued_;
  std::deque<CachedParagraph> cached_;
  std::shared_ptr<Cancellation> active_cancellation_;
  std::shared_ptr<const plainroot_ui_text_area_visual_paragraph_key>
      active_key_;
  std::uint64_t active_widget_id_ = 0;
  std::uint64_t active_document_id_ = 0;
  std::uint64_t active_document_revision_ = 0;
  std::uint64_t active_document_byte_base_ = 0;
  plainroot_ui_text_analysis_wakeup_fn_v1 wakeup_ = nullptr;
  void* wakeup_data_ = nullptr;
  std::size_t queued_source_bytes_ = 0;
  std::uint64_t cached_bytes_ = 0;
#ifdef PLAINROOT_UI_TEXT_ANALYSIS_CANCEL_PROFILE
  std::uint64_t cancelled_jobs_completed_ = 0;
  std::uint64_t renderer_cancelled_jobs_completed_ = 0;
#endif
  bool has_active_key_ = false;
  bool stopping_ = false;
  // The worker can read this object as soon as this member is initialized.
  std::thread thread_;
};
