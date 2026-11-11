#include "widget_text_area_visual_paragraph_cache.hpp"
#include "widget_text_area_visual_paragraph_worker.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace {

struct AnalysisGate final {
  std::mutex mutex;
  std::condition_variable changed;
  std::uint32_t started = 0;
  std::uint32_t cancellations_observed = 0;
  std::uint32_t calls_to_block = 0;
  bool hold_after_cancellation = false;
  bool release_after_cancellation = false;
};

struct Wakeups final {
  std::mutex mutex;
  std::condition_variable changed;
  std::uint32_t calls = 0;
};

struct DestroyState final {
  std::mutex mutex;
  std::condition_variable changed;
  bool finished = false;
};

std::atomic<AnalysisGate*> active_gate = nullptr;

bool wait_for_count(AnalysisGate& gate, std::uint32_t AnalysisGate::*member,
                    std::uint32_t count) {
  std::unique_lock lock(gate.mutex);
  return gate.changed.wait_for(lock, std::chrono::seconds(3),
                               [&] { return gate.*member >= count; });
}

void wakeup(void* user_data) {
  auto* state = static_cast<Wakeups*>(user_data);
  {
    std::lock_guard lock(state->mutex);
    ++state->calls;
  }
  state->changed.notify_all();
}

bool wait_for_wakeups(Wakeups& state, std::uint32_t count) {
  std::unique_lock lock(state.mutex);
  return state.changed.wait_for(lock, std::chrono::seconds(3),
                                [&] { return state.calls >= count; });
}

void check(bool condition, const char* message, bool* success) {
  if (condition) return;
  std::cerr << "FAIL: " << message << '\n';
  *success = false;
}

bool cancel_active_job_without_publishing_stale_result() {
  AnalysisGate gate;
  gate.calls_to_block = 1;
  active_gate.store(&gate, std::memory_order_release);
  Wakeups wakeups;
  bool success = true;
  {
    plainroot_ui_text_area_visual_paragraph_worker worker;
    check(worker.set_wakeup(wakeup, &wakeups),
          "sets the worker wakeup", &success);

    const plainroot_ui_text_area_visual_paragraph_key active_key{
        nullptr, 10, 20, 1, 0, 16.0F, 0, 0, "en"};
    check(worker.request(active_key, std::make_shared<const std::string>("a"),
                         1024),
          "queues analysis for the first widget", &success);
    check(wait_for_count(gate, &AnalysisGate::started, 1),
          "the first analysis has entered the worker", &success);

    worker.cancel_widget(active_key.widget_id);
    check(wait_for_count(gate, &AnalysisGate::cancellations_observed, 1),
          "active analysis observes widget cancellation", &success);

    const plainroot_ui_text_area_visual_paragraph_key sentinel_key{
        nullptr, 11, 21, 1, 0, 16.0F, 0, 0, "en"};
    check(worker.request(sentinel_key,
                         std::make_shared<const std::string>("b"), 1024),
          "queues a sentinel behind the cancelled analysis", &success);
    check(wait_for_count(gate, &AnalysisGate::started, 2),
          "worker proceeds after cancelled analysis completes", &success);
    check(wait_for_wakeups(wakeups, 1),
          "sentinel analysis wakes the owner", &success);
    {
      std::lock_guard lock(wakeups.mutex);
      check(wakeups.calls == 1,
            "only the sentinel result wakes the owner", &success);
    }
  }
  active_gate.store(nullptr, std::memory_order_release);
  return success;
}

bool destroy_joins_cancelled_in_flight_analysis() {
  AnalysisGate gate;
  gate.calls_to_block = 1;
  gate.hold_after_cancellation = true;
  active_gate.store(&gate, std::memory_order_release);
  Wakeups wakeups;
  bool success = true;
  auto worker = std::make_unique<
      plainroot_ui_text_area_visual_paragraph_worker>();
  check(worker->set_wakeup(wakeup, &wakeups),
        "sets the teardown test wakeup", &success);
  const plainroot_ui_text_area_visual_paragraph_key key{
      nullptr, 30, 40, 1, 0, 16.0F, 0, 0, "en"};
  check(worker->request(key, std::make_shared<const std::string>("c"), 1024),
        "queues analysis before context teardown", &success);
  check(wait_for_count(gate, &AnalysisGate::started, 1),
        "analysis is in flight before teardown", &success);

  DestroyState destroyed;
  std::thread destroyer(
      [worker = std::move(worker), &destroyed]() mutable {
        worker.reset();
        {
          std::lock_guard lock(destroyed.mutex);
          destroyed.finished = true;
        }
        destroyed.changed.notify_all();
      });
  check(wait_for_count(gate, &AnalysisGate::cancellations_observed, 1),
        "worker destruction signals cancellation to active analysis",
        &success);
  {
    std::lock_guard lock(destroyed.mutex);
    check(!destroyed.finished,
          "destruction waits while the active analysis is still running",
          &success);
  }
  {
    std::lock_guard lock(gate.mutex);
    gate.release_after_cancellation = true;
  }
  gate.changed.notify_all();
  {
    std::unique_lock lock(destroyed.mutex);
    check(destroyed.changed.wait_for(lock, std::chrono::seconds(3),
                                     [&] { return destroyed.finished; }),
          "worker destruction joins the cancelled in-flight job", &success);
  }
  destroyer.join();
  {
    std::lock_guard lock(wakeups.mutex);
    check(wakeups.calls == 0,
          "destroyed worker does not publish a completion wakeup", &success);
  }
  active_gate.store(nullptr, std::memory_order_release);
  return success;
}

}  // namespace

plainroot_ui_text_area_visual_paragraph_cache::~
    plainroot_ui_text_area_visual_paragraph_cache() = default;

std::shared_ptr<plainroot_ui_text_area_visual_paragraph_cache>
plainroot_ui_text_area_visual_paragraph_cache_create(
    const plainroot_ui_text_area_visual_paragraph_key& key,
    std::shared_ptr<const std::string> source_utf8,
    std::uint64_t,
    plainroot_render_text_cancel_requested_fn_v1 cancel_requested,
    void* cancel_user_data) {
  auto* gate = active_gate.load(std::memory_order_acquire);
  if (gate == nullptr || source_utf8 == nullptr) return {};

  std::uint32_t call = 0;
  {
    std::lock_guard lock(gate->mutex);
    call = ++gate->started;
  }
  gate->changed.notify_all();

  if (call <= gate->calls_to_block) {
    std::unique_lock lock(gate->mutex);
    const auto deadline =
        std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while ((cancel_requested == nullptr ||
            cancel_requested(cancel_user_data) == 0) &&
           std::chrono::steady_clock::now() < deadline)
      gate->changed.wait_for(lock, std::chrono::milliseconds(1));
    const bool cancelled = cancel_requested != nullptr &&
                           cancel_requested(cancel_user_data) != 0;
    if (cancelled)
      ++gate->cancellations_observed;
    gate->changed.notify_all();
    if (cancelled && gate->hold_after_cancellation)
      while (!gate->release_after_cancellation &&
             std::chrono::steady_clock::now() < deadline)
        gate->changed.wait_for(lock, std::chrono::milliseconds(1));
    lock.unlock();
  }

  // Deliberately return success even after cancellation to model a renderer
  // stage such as ICU that cannot be interrupted once it has started. The
  // worker must still discard this stale result and suppress its wakeup.
  auto result = std::make_shared<
      plainroot_ui_text_area_visual_paragraph_cache>();
  result->source_utf8 = std::move(source_utf8);
  result->key = key;
  result->status = PLAINROOT_RENDER_TEXT_VISUAL_WINDOW_OK;
  return result;
}

int main() {
  bool success = true;
  check(cancel_active_job_without_publishing_stale_result(),
        "active cancellation scenario", &success);
  check(destroy_joins_cancelled_in_flight_analysis(),
        "in-flight teardown scenario", &success);
  return success ? 0 : 1;
}
