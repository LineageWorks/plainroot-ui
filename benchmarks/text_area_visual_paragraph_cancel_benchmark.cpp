#include "widget_text_area_visual_paragraph_worker.hpp"

#include "test_support.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

constexpr std::uint64_t kParagraphScratchBudgetBytes = 32u * 1024u * 1024u;
constexpr std::size_t kParagraphBytes = 256u * 1024u;

struct WakeupState final {
  std::mutex mutex;
  std::condition_variable changed;
  std::uint64_t count = 0;
};

void wakeup(void* user_data) {
  auto* state = static_cast<WakeupState*>(user_data);
  {
    std::lock_guard lock(state->mutex);
    ++state->count;
  }
  state->changed.notify_all();
}

std::uint64_t wakeup_count(WakeupState& state) {
  std::lock_guard lock(state.mutex);
  return state.count;
}

bool wait_for_wakeup(WakeupState& state, std::uint64_t count) {
  std::unique_lock lock(state.mutex);
  return state.changed.wait_for(lock, std::chrono::seconds(5),
                                [&] { return state.count >= count; });
}

bool wait_for_active(
    plainroot_ui_text_area_visual_paragraph_worker& worker,
    const plainroot_ui_text_area_visual_paragraph_key& key) {
  const auto deadline = Clock::now() + std::chrono::seconds(5);
  while (Clock::now() < deadline) {
    if (worker.active_key_matches(key)) return true;
    std::this_thread::sleep_for(std::chrono::microseconds(50));
  }
  return false;
}

bool wait_for_renderer_checkpoint(
    plainroot_ui_text_area_visual_paragraph_worker& worker,
    const plainroot_ui_text_area_visual_paragraph_key& key,
    std::uint64_t minimum_count) {
  const auto deadline = Clock::now() + std::chrono::seconds(5);
  while (Clock::now() < deadline) {
    if (!worker.active_key_matches(key)) return false;
    if (worker.active_renderer_check_count(key) >= minimum_count) return true;
    std::this_thread::sleep_for(std::chrono::microseconds(50));
  }
  return false;
}

bool wait_for_cancelled_completion(
    plainroot_ui_text_area_visual_paragraph_worker& worker,
    std::uint64_t completed_before) {
  const auto deadline = Clock::now() + std::chrono::seconds(5);
  while (Clock::now() < deadline) {
    if (worker.cancelled_jobs_completed() > completed_before) return true;
    std::this_thread::sleep_for(std::chrono::microseconds(50));
  }
  return false;
}

bool parse_uint(std::string_view text, std::uint32_t* value,
                bool allow_zero = false) {
  if (value == nullptr || text.empty()) return false;
  std::uint32_t parsed_value = 0;
  const auto parsed = std::from_chars(text.data(), text.data() + text.size(),
                                      parsed_value);
  if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size() ||
      (!allow_zero && parsed_value == 0))
    return false;
  *value = parsed_value;
  return true;
}

std::string make_paragraph(bool mixed_bidi) {
  const std::string_view seed =
      mixed_bidi ? "abc [123] אבג (45) عربي شَدّة ⁧Latin 67⁩, "
                 : "Plainroot editor paragraphs contain ordinary words, "
                   "punctuation, and numbers 12345. ";
  std::string paragraph;
  paragraph.reserve(kParagraphBytes);
  while (seed.size() <= kParagraphBytes - paragraph.size())
    paragraph.append(seed);
  return paragraph;
}

plainroot_ui_text_area_visual_paragraph_key make_key(
    const plainroot_render_text_context* text_context, std::uint64_t widget_id,
    std::uint64_t document_id, std::uint64_t revision,
    std::string language) {
  plainroot_ui_text_area_visual_paragraph_key key{};
  key.text_context = text_context;
  key.widget_id = widget_id;
  key.document_id = document_id;
  key.document_revision = revision;
  key.font_size = 16.0F;
  key.fallback_direction = PLAINROOT_RENDER_TEXT_LTR;
  key.paragraph_direction = PLAINROOT_RENDER_TEXT_PARAGRAPH_DIRECTION_AUTO;
  key.language = std::move(language);
  return key;
}

double elapsed_ms(Clock::time_point start, Clock::time_point end) {
  return std::chrono::duration<double, std::milli>(end - start).count();
}

double percentile(std::vector<double> values, std::size_t percentile_value) {
  if (values.empty()) return std::numeric_limits<double>::quiet_NaN();
  std::sort(values.begin(), values.end());
  const std::size_t rank =
      std::max<std::size_t>(1, (values.size() * percentile_value + 99) / 100);
  return values[rank - 1];
}

bool profile_workload(
    const char* workload, const plainroot_render_text_context* text_context,
    const std::string& paragraph, const char* language, std::uint32_t samples,
    std::uint32_t cancel_delay_us,
    plainroot_ui_text_area_visual_paragraph_worker& worker,
    WakeupState& wakeups) {
  std::vector<double> worker_return_ms;
  std::vector<double> owner_wakeup_ms;
  worker_return_ms.reserve(samples);
  owner_wakeup_ms.reserve(samples);
  std::uint32_t renderer_cancelled = 0;
  std::uint32_t retries = 0;
  std::uint32_t sample = 0;

  std::cout << "sample," << workload
            << ",run,source_bytes,active_cancel,renderer_cancelled,"
               "cancel_delay_us,cancel_to_worker_return_ms,"
               "cancel_to_owner_wakeup_ms\n";

  while (sample < samples && retries < samples * 5) {
    ++retries;
    const auto revision = static_cast<std::uint64_t>(retries);
    auto active_key = make_key(text_context, 1, 1, revision, language);
    std::shared_ptr<const std::string> active_source;
    try {
      active_source = std::make_shared<const std::string>(paragraph);
    } catch (...) {
      std::cerr << "unable to allocate the paragraph profile input\n";
      return false;
    }

    const auto wakeups_before = wakeup_count(wakeups);
    if (!worker.request(active_key, active_source,
                       kParagraphScratchBudgetBytes)) {
      std::cerr << "paragraph worker rejected the profile request\n";
      return false;
    }
    if (!wait_for_active(worker, active_key)) {
      if (!wait_for_wakeup(wakeups, wakeups_before + 1)) {
        std::cerr << "paragraph worker neither started nor completed the "
                     "profile request\n";
        return false;
      }
      worker.cancel_widget(active_key.widget_id);
      continue;
    }

    if (!wait_for_renderer_checkpoint(worker, active_key, 3)) {
      if (!wait_for_wakeup(wakeups, wakeups_before + 1)) {
        std::cerr << "profile request finished without a renderer checkpoint "
                     "or owner wakeup\n";
        return false;
      }
      worker.cancel_widget(active_key.widget_id);
      continue;
    }
    if (cancel_delay_us != 0)
      std::this_thread::sleep_for(
          std::chrono::microseconds(cancel_delay_us));
    if (!worker.active_key_matches(active_key)) {
      if (!wait_for_wakeup(wakeups, wakeups_before + 1)) {
        std::cerr << "profile request finished during the cancel delay without "
                     "an owner wakeup\n";
        return false;
      }
      worker.cancel_widget(active_key.widget_id);
      continue;
    }

    const auto completed_before = worker.cancelled_jobs_completed();
    const auto renderer_cancelled_before =
        worker.renderer_cancelled_jobs_completed();
    const auto cancel_requested_at = Clock::now();
    const bool active_cancel = worker.cancel_widget(active_key.widget_id);
    if (!active_cancel) {
      if (!wait_for_wakeup(wakeups, wakeups_before + 1)) {
        std::cerr << "profile request raced completion without a wakeup\n";
        return false;
      }
      worker.cancel_widget(active_key.widget_id);
      continue;
    }

    auto sentinel_key = make_key(text_context, 2, 2, revision, "en");
    std::shared_ptr<const std::string> sentinel_source;
    try {
      sentinel_source =
          std::make_shared<const std::string>("sentinel paragraph");
    } catch (...) {
      std::cerr << "unable to allocate the sentinel paragraph\n";
      return false;
    }
    if (!worker.request(sentinel_key, sentinel_source,
                       kParagraphScratchBudgetBytes)) {
      std::cerr << "paragraph worker rejected the sentinel request\n";
      return false;
    }
    if (!wait_for_cancelled_completion(worker, completed_before)) {
      std::cerr << "cancelled paragraph did not return to the worker\n";
      return false;
    }
    const auto worker_returned_at = Clock::now();
    const bool renderer_cancelled_job =
        worker.renderer_cancelled_jobs_completed() >
        renderer_cancelled_before;
    if (!wait_for_wakeup(wakeups, wakeups_before + 1)) {
      std::cerr << "sentinel analysis did not wake its owner\n";
      return false;
    }
    const auto owner_wakeup_at = Clock::now();
    const bool sentinel_ready = worker.find(sentinel_key) != nullptr;
    if (!sentinel_ready || wakeup_count(wakeups) != wakeups_before + 1) {
      std::cerr << "cancelled analysis published a result or lost the sentinel"
                << " (sentinel_ready=" << sentinel_ready
                << ", wakeups=" << wakeup_count(wakeups) - wakeups_before
                << ")\n";
      return false;
    }
    worker.cancel_widget(sentinel_key.widget_id);
    if (!renderer_cancelled_job) {
      std::cerr << "cancellation returned before renderer analysis observed "
                   "the request\n";
      return false;
    }

    const double return_latency =
        elapsed_ms(cancel_requested_at, worker_returned_at);
    const double wakeup_latency =
        elapsed_ms(cancel_requested_at, owner_wakeup_at);
    worker_return_ms.push_back(return_latency);
    owner_wakeup_ms.push_back(wakeup_latency);
    renderer_cancelled += renderer_cancelled_job ? 1U : 0U;
    ++sample;

    std::cout << "sample," << workload << ',' << sample << ','
              << paragraph.size() << ",1," << (renderer_cancelled_job ? 1 : 0)
              << ',' << cancel_delay_us << ',' << std::fixed
              << std::setprecision(3) << return_latency << ','
              << wakeup_latency << '\n';
  }

  if (sample != samples) {
    std::cerr << "only " << sample << " of " << samples
              << " active cancellations completed after " << retries
              << " attempts\n";
    return false;
  }

  std::cout << "summary," << workload << ",samples=" << samples
            << ",renderer_cancelled=" << renderer_cancelled
            << ",retries=" << (retries - samples)
            << ",cancel_delay_us=" << cancel_delay_us
            << ",cancel_to_worker_return_p50_ms="
            << percentile(worker_return_ms, 50)
            << ",cancel_to_worker_return_p95_ms="
            << percentile(worker_return_ms, 95)
            << ",cancel_to_worker_return_p99_ms="
            << percentile(worker_return_ms, 99)
            << ",cancel_to_owner_wakeup_p50_ms="
            << percentile(owner_wakeup_ms, 50)
            << ",cancel_to_owner_wakeup_p95_ms="
            << percentile(owner_wakeup_ms, 95)
            << ",cancel_to_owner_wakeup_p99_ms="
            << percentile(owner_wakeup_ms, 99) << '\n';
  return true;
}

}  // namespace

int main(int argc, char** argv) {
  const std::string_view workload = argc > 1 ? argv[1] : "ordinary";
  std::uint32_t samples = 30;
  std::uint32_t cancel_delay_us = 100;
  if ((workload != "ordinary" && workload != "mixed-bidi") ||
      (argc > 2 && !parse_uint(argv[2], &samples)) || samples > 1000 ||
      (argc > 3 && !parse_uint(argv[3], &cancel_delay_us, true)) ||
      cancel_delay_us > 1000000 || argc > 4) {
    std::cerr << "usage: " << argv[0]
              << " [ordinary|mixed-bidi] [SAMPLES=30] "
                 "[CANCEL_DELAY_US=100]\n";
    return 2;
  }

  const auto font = ui_test::load_font();
  if (font.empty()) {
    std::cerr << "could not load a test font; set PLAINROOT_UI_TEST_FONT\n";
    return 1;
  }
  plainroot_render_text_context_options_v1 context_options{};
  context_options.struct_size = sizeof(context_options);
  context_options.font_data = font.data();
  context_options.font_data_size = font.size();
  auto* text_context =
      plainroot_render_text_context_create_v1(&context_options);
  if (text_context == nullptr) {
    std::cerr << "could not create the renderer text context\n";
    return 1;
  }

  const bool mixed_bidi = workload == "mixed-bidi";
  const auto paragraph = make_paragraph(mixed_bidi);
  WakeupState wakeups;
  plainroot_ui_text_area_visual_paragraph_worker worker;
  if (!worker.set_wakeup(wakeup, &wakeups)) {
    plainroot_render_text_context_destroy(text_context);
    std::cerr << "could not initialize the paragraph worker wakeup\n";
    return 1;
  }

  const bool succeeded = profile_workload(
      mixed_bidi ? "mixed-bidi" : "ordinary", text_context, paragraph,
      mixed_bidi ? "ar" : "en", samples, cancel_delay_us, worker,
      wakeups);
  plainroot_render_text_context_destroy(text_context);
  return succeeded ? 0 : 1;
}
