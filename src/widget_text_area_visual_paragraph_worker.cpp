#include "widget_text_area_visual_paragraph_worker.hpp"

#include <algorithm>
#include <atomic>
#include <limits>
#include <utility>

namespace {

constexpr std::size_t kMaximumQueuedJobs = 4;
constexpr std::size_t kMaximumQueuedSourceBytes = 1024u * 1024u;
constexpr std::uint64_t kMaximumCachedBytes = 33u * 1024u * 1024u;
constexpr std::uint64_t kParagraphScratchBudgetBytes =
    32u * 1024u * 1024u;

bool same_paragraph(const plainroot_ui_text_area_visual_paragraph_key& left,
                    const plainroot_ui_text_area_visual_paragraph_key& right) {
  return left.widget_id == right.widget_id &&
         left.document_id == right.document_id &&
         left.document_byte_base == right.document_byte_base;
}

bool same_paragraph(
    const plainroot_ui_text_area_visual_paragraph_key& key,
    std::uint64_t widget_id, std::uint64_t document_id,
    std::uint64_t document_byte_base) {
  return key.widget_id == widget_id && key.document_id == document_id &&
         key.document_byte_base == document_byte_base;
}

bool same_document(const plainroot_ui_text_area_visual_paragraph_key& left,
                   const plainroot_ui_text_area_visual_paragraph_key& right) {
  return left.widget_id == right.widget_id &&
         left.document_id == right.document_id;
}

bool same_widget(const plainroot_ui_text_area_visual_paragraph_key& key,
                 std::uint64_t widget_id) {
  return key.widget_id == widget_id;
}

}  // namespace

struct plainroot_ui_text_area_visual_paragraph_worker::Cancellation {
  std::atomic_bool requested = false;
#ifdef PLAINROOT_UI_TEXT_ANALYSIS_CANCEL_PROFILE
  std::atomic<std::uint64_t> renderer_check_count = 0;
#endif
};

struct plainroot_ui_text_area_visual_paragraph_worker::Job {
  plainroot_ui_text_area_visual_paragraph_key key;
  std::shared_ptr<const std::string> source_utf8;
  std::shared_ptr<Cancellation> cancellation;
  std::uint64_t scratch_budget_bytes = 0;
};

struct plainroot_ui_text_area_visual_paragraph_worker::CachedParagraph {
  plainroot_ui_text_area_visual_paragraph_key key;
  std::shared_ptr<plainroot_ui_text_area_visual_paragraph_cache> paragraph;
  std::uint64_t cost_bytes = 0;
};

plainroot_ui_text_area_visual_paragraph_worker::
    plainroot_ui_text_area_visual_paragraph_worker()
    : thread_([this] { run(); }) {}

int plainroot_ui_text_area_visual_paragraph_worker::is_cancelled(
    void* user_data) noexcept {
  auto* cancellation = static_cast<Cancellation*>(user_data);
  if (cancellation == nullptr) return 0;
#ifdef PLAINROOT_UI_TEXT_ANALYSIS_CANCEL_PROFILE
  cancellation->renderer_check_count.fetch_add(1, std::memory_order_relaxed);
#endif
  return cancellation->requested.load(std::memory_order_relaxed);
}

plainroot_ui_text_area_visual_paragraph_worker::~
    plainroot_ui_text_area_visual_paragraph_worker() {
  {
    std::lock_guard lock(mutex_);
    stopping_ = true;
    if (active_cancellation_ != nullptr)
      active_cancellation_->requested.store(true, std::memory_order_relaxed);
    for (auto& job : queued_)
      job.cancellation->requested.store(true, std::memory_order_relaxed);
    queued_.clear();
    queued_source_bytes_ = 0;
  }
  ready_.notify_all();
  if (thread_.joinable()) thread_.join();
}

bool plainroot_ui_text_area_visual_paragraph_worker::set_wakeup(
    plainroot_ui_text_analysis_wakeup_fn_v1 callback,
    void* user_data) noexcept {
  std::lock_guard lock(mutex_);
  if (stopping_ || has_active_key_ || !queued_.empty()) return false;
  wakeup_ = callback;
  wakeup_data_ = user_data;
  return true;
}

bool plainroot_ui_text_area_visual_paragraph_worker::request(
    const plainroot_ui_text_area_visual_paragraph_key& key,
    std::shared_ptr<const std::string> source_utf8,
    std::uint64_t scratch_budget_bytes) noexcept {
  if (source_utf8 == nullptr || source_utf8->empty() ||
      source_utf8->size() >
          PLAINROOT_RENDER_TEXT_COMPLETE_PARAGRAPH_MAX_BYTES_V1 ||
      source_utf8->size() > kMaximumQueuedSourceBytes ||
      scratch_budget_bytes == 0 ||
      scratch_budget_bytes > kParagraphScratchBudgetBytes)
    return false;

  try {
    std::lock_guard lock(mutex_);
    if (stopping_) return false;
    if (std::any_of(cached_.begin(), cached_.end(),
                    [&](const CachedParagraph& item) {
                      return item.key == key;
                    }) ||
        (has_active_key_ && active_key_ != nullptr &&
         *active_key_ == key) ||
        std::any_of(queued_.begin(), queued_.end(),
                    [&](const Job& item) { return item.key == key; }))
      return true;

    const bool active_same_widget =
        has_active_key_ && active_widget_id_ == key.widget_id;
    const bool active_same_document =
        active_same_widget && active_document_id_ == key.document_id;
    const bool active_same_paragraph =
        has_active_key_ &&
        same_paragraph(key, active_widget_id_, active_document_id_,
                       active_document_byte_base_);
    const bool active_obsolete =
        (active_same_widget && active_document_id_ != key.document_id) ||
        (active_same_document &&
         active_document_revision_ != key.document_revision) ||
        (active_same_paragraph && active_key_ != nullptr &&
         !(*active_key_ == key));
    if (active_obsolete && active_cancellation_ != nullptr)
      active_cancellation_->requested.store(true, std::memory_order_relaxed);

    for (auto item = queued_.begin(); item != queued_.end();) {
      const bool obsolete_revision =
          same_document(item->key, key) &&
          item->key.document_revision != key.document_revision;
      const bool obsolete_document =
          same_widget(item->key, key.widget_id) &&
          item->key.document_id != key.document_id;
      const bool obsolete_paragraph =
          same_paragraph(item->key, key) && !(item->key == key);
      if (obsolete_document || obsolete_revision || obsolete_paragraph) {
        queued_source_bytes_ -= item->source_utf8->size();
        item->cancellation->requested.store(true, std::memory_order_relaxed);
        item = queued_.erase(item);
      } else {
        ++item;
      }
    }
    for (auto item = cached_.begin(); item != cached_.end();) {
      const bool obsolete_revision =
          same_document(item->key, key) &&
          item->key.document_revision != key.document_revision;
      const bool obsolete_document =
          same_widget(item->key, key.widget_id) &&
          item->key.document_id != key.document_id;
      const bool obsolete_paragraph =
          same_paragraph(item->key, key) && !(item->key == key);
      if (obsolete_document || obsolete_revision || obsolete_paragraph) {
        cached_bytes_ -= item->cost_bytes;
        item = cached_.erase(item);
      } else {
        ++item;
      }
    }

    if (queued_.size() >= kMaximumQueuedJobs ||
        source_utf8->size() >
            kMaximumQueuedSourceBytes - queued_source_bytes_)
      return false;

    auto cancellation = std::make_shared<Cancellation>();
    queued_source_bytes_ += source_utf8->size();
    queued_.push_back(
        {key, std::move(source_utf8), std::move(cancellation),
         scratch_budget_bytes});
    ready_.notify_one();
    return true;
  } catch (...) {
    return false;
  }
}

std::shared_ptr<plainroot_ui_text_area_visual_paragraph_cache>
plainroot_ui_text_area_visual_paragraph_worker::find(
    const plainroot_ui_text_area_visual_paragraph_key& key) noexcept {
  try {
    std::lock_guard lock(mutex_);
    const auto found = std::find_if(
        cached_.begin(), cached_.end(),
        [&](const CachedParagraph& item) { return item.key == key; });
    if (found == cached_.end()) return {};
    auto result = found->paragraph;
    if (found != cached_.begin()) {
      auto promoted = std::move(*found);
      cached_.erase(found);
      cached_.push_front(std::move(promoted));
    }
    return result;
  } catch (...) {
    return {};
  }
}

#ifdef PLAINROOT_UI_TEXT_ANALYSIS_CANCEL_PROFILE
bool plainroot_ui_text_area_visual_paragraph_worker::active_key_matches(
    const plainroot_ui_text_area_visual_paragraph_key& key) noexcept {
  std::lock_guard lock(mutex_);
  return has_active_key_ && active_key_ != nullptr && *active_key_ == key;
}

std::uint64_t
plainroot_ui_text_area_visual_paragraph_worker::active_renderer_check_count(
    const plainroot_ui_text_area_visual_paragraph_key& key) noexcept {
  std::lock_guard lock(mutex_);
  if (!has_active_key_ || active_key_ == nullptr || *active_key_ != key ||
      active_cancellation_ == nullptr)
    return 0;
  return active_cancellation_->renderer_check_count.load(
      std::memory_order_relaxed);
}

std::uint64_t
plainroot_ui_text_area_visual_paragraph_worker::cancelled_jobs_completed()
    noexcept {
  std::lock_guard lock(mutex_);
  return cancelled_jobs_completed_;
}

std::uint64_t plainroot_ui_text_area_visual_paragraph_worker::
    renderer_cancelled_jobs_completed() noexcept {
  std::lock_guard lock(mutex_);
  return renderer_cancelled_jobs_completed_;
}
#endif

bool plainroot_ui_text_area_visual_paragraph_worker::cancel_widget(
    std::uint64_t widget_id) noexcept {
  std::lock_guard lock(mutex_);
  bool cancelled_active = false;
  if (has_active_key_ && active_widget_id_ == widget_id &&
      active_cancellation_ != nullptr) {
    active_cancellation_->requested.store(true, std::memory_order_relaxed);
    cancelled_active = true;
  }
  for (auto item = queued_.begin(); item != queued_.end();) {
    if (item->key.widget_id == widget_id) {
      queued_source_bytes_ -= item->source_utf8->size();
      item->cancellation->requested.store(true, std::memory_order_relaxed);
      item = queued_.erase(item);
    } else {
      ++item;
    }
  }
  for (auto item = cached_.begin(); item != cached_.end();) {
    if (item->key.widget_id == widget_id) {
      cached_bytes_ -= item->cost_bytes;
      item = cached_.erase(item);
    } else {
      ++item;
    }
  }
  return cancelled_active;
}

void plainroot_ui_text_area_visual_paragraph_worker::
    discard_stale_document_state(std::uint64_t widget_id,
                                 std::uint64_t document_id,
                                 std::uint64_t document_revision) noexcept {
  std::lock_guard lock(mutex_);
  if (has_active_key_ && active_widget_id_ == widget_id &&
      (active_document_id_ != document_id ||
       active_document_revision_ != document_revision) &&
      active_cancellation_ != nullptr)
    active_cancellation_->requested.store(true, std::memory_order_relaxed);
  for (auto item = queued_.begin(); item != queued_.end();) {
    if (item->key.widget_id == widget_id &&
        (item->key.document_id != document_id ||
         item->key.document_revision != document_revision)) {
      queued_source_bytes_ -= item->source_utf8->size();
      item->cancellation->requested.store(true, std::memory_order_relaxed);
      item = queued_.erase(item);
    } else {
      ++item;
    }
  }
  for (auto item = cached_.begin(); item != cached_.end();) {
    if (item->key.widget_id == widget_id &&
        (item->key.document_id != document_id ||
         item->key.document_revision != document_revision)) {
      cached_bytes_ -= item->cost_bytes;
      item = cached_.erase(item);
    } else {
      ++item;
    }
  }
}

void plainroot_ui_text_area_visual_paragraph_worker::cancel_all() noexcept {
  std::lock_guard lock(mutex_);
  if (active_cancellation_ != nullptr)
    active_cancellation_->requested.store(true, std::memory_order_relaxed);
  for (auto& job : queued_)
    job.cancellation->requested.store(true, std::memory_order_relaxed);
  queued_.clear();
  queued_source_bytes_ = 0;
  cached_.clear();
  cached_bytes_ = 0;
}

void plainroot_ui_text_area_visual_paragraph_worker::cache_result(
    const plainroot_ui_text_area_visual_paragraph_key& key,
    std::shared_ptr<plainroot_ui_text_area_visual_paragraph_cache> result) {
  if (result == nullptr || result->status !=
                               PLAINROOT_RENDER_TEXT_VISUAL_WINDOW_OK)
    return;
  const std::uint64_t source_bytes = result->source_utf8 == nullptr
                                         ? 0
                                         : result->source_utf8->size();
  if (result->retained_scratch_bytes >
      std::numeric_limits<std::uint64_t>::max() - source_bytes)
    return;
  const std::uint64_t cost = result->retained_scratch_bytes + source_bytes;
  if (cost > kMaximumCachedBytes) return;

  for (auto item = cached_.begin(); item != cached_.end();) {
    if (same_paragraph(item->key, key) && !(item->key == key)) {
      cached_bytes_ -= item->cost_bytes;
      item = cached_.erase(item);
    } else if (item->key == key) {
      cached_bytes_ -= item->cost_bytes;
      item = cached_.erase(item);
    } else {
      ++item;
    }
  }
  while (!cached_.empty() &&
         cost > kMaximumCachedBytes - cached_bytes_) {
    cached_bytes_ -= cached_.back().cost_bytes;
    cached_.pop_back();
  }
  cached_.push_front({key, std::move(result), cost});
  cached_bytes_ += cost;
}

void plainroot_ui_text_area_visual_paragraph_worker::run() noexcept {
  for (;;) {
    Job job;
    {
      std::unique_lock lock(mutex_);
      ready_.wait(lock, [&] { return stopping_ || !queued_.empty(); });
      if (stopping_) return;
      job = std::move(queued_.front());
      queued_.pop_front();
      queued_source_bytes_ -= job.source_utf8->size();
      try {
        active_key_ =
            std::make_shared<const plainroot_ui_text_area_visual_paragraph_key>(
                job.key);
      } catch (...) {
        active_key_.reset();
      }
      active_widget_id_ = job.key.widget_id;
      active_document_id_ = job.key.document_id;
      active_document_revision_ = job.key.document_revision;
      active_document_byte_base_ = job.key.document_byte_base;
      active_cancellation_ = job.cancellation;
      has_active_key_ = true;
    }

    auto result = plainroot_ui_text_area_visual_paragraph_cache_create(
        job.key, job.source_utf8, job.scratch_budget_bytes,
        plainroot_ui_text_area_visual_paragraph_worker::is_cancelled,
        job.cancellation.get());
    plainroot_ui_text_analysis_wakeup_fn_v1 wakeup = nullptr;
    void* wakeup_data = nullptr;
    bool ready = false;
    {
      std::lock_guard lock(mutex_);
      const bool cancelled =
          job.cancellation->requested.load(std::memory_order_relaxed);
#ifdef PLAINROOT_UI_TEXT_ANALYSIS_CANCEL_PROFILE
      if (cancelled) {
        ++cancelled_jobs_completed_;
        if (result != nullptr &&
            result->status == PLAINROOT_RENDER_TEXT_VISUAL_WINDOW_CANCELLED)
          ++renderer_cancelled_jobs_completed_;
      }
#endif
      has_active_key_ = false;
      active_key_.reset();
      active_widget_id_ = 0;
      active_document_id_ = 0;
      active_document_revision_ = 0;
      active_document_byte_base_ = 0;
      active_cancellation_.reset();
      if (!stopping_ && !cancelled && result != nullptr &&
          result->status == PLAINROOT_RENDER_TEXT_VISUAL_WINDOW_OK) {
        try {
          cache_result(job.key, std::move(result));
        } catch (...) {
        }
        const auto found = std::find_if(
            cached_.begin(), cached_.end(),
            [&](const CachedParagraph& item) { return item.key == job.key; });
        ready = found != cached_.end();
        if (ready) {
          wakeup = wakeup_;
          wakeup_data = wakeup_data_;
        }
      }
    }
    if (ready && wakeup != nullptr) {
      try {
        wakeup(wakeup_data);
      } catch (...) {
      }
    }
  }
}
