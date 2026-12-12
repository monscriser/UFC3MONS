#pragma once
// 1.10 phase 0 — per-frame profiler (Legacy renderer). Off by default.
// One record per completed guest swap (VdSwap), written by the swapping thread into a fixed ring buffer; a separate
// thread drains the ring to CSV in batches. No extra CPU/GPU synchronization: only steady_clock reads and the
// swapping thread's own CPU time. If the writer falls behind, records are counted as dropped instead of blocking.
// CSV columns (nanoseconds):
//   frame, t_ns (finish, since profiler start), interval_ns (finish to finish), guest_ns (previous finish to this
//   swap's start: game work outside the swap), pace_ns (frame limiter wait), swap_ns (VdSwap submission),
//   tail_ns (work after the submission: shadow capture), cpu_cycles / cpu_ns (CPU used by the swapping thread
//   since the previous swap), cap (frame limit in effect).
// Read by bancada/perf/bench_ab.py.
#include <rex/cvar.h>
#include <rex/logging.h>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#endif

REXCVAR_DEFINE_BOOL(ufc_profiler, false, "Tests", "Write one CSV line per guest swap (frametime profiler)");
REXCVAR_DEFINE_STRING(ufc_profiler_file, "", "Tests", "CSV path for ufc_profiler (empty: ufc-profiler.csv in the working folder)");

namespace ufc_profiler {
using Clock = std::chrono::steady_clock;

struct Record {
  uint64_t frame, t, interval, guest, pace, swap, tail, cpu;
  int32_t cap;
};

// Windows: thread cycle count (QueryThreadCycleTime; GetThreadTimes only advances per scheduler quantum).
// Linux: thread CPU time in nanoseconds. The CSV header names the unit (cpu_cycles or cpu_ns).
inline uint64_t ThreadCpu() {
#ifdef _WIN32
  ULONG64 cycles = 0;
  return QueryThreadCycleTime(GetCurrentThread(), &cycles) ? uint64_t(cycles) : 0;
#else
  timespec ts{};
  if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts) != 0) return 0;
  return uint64_t(ts.tv_sec) * 1000000000ull + uint64_t(ts.tv_nsec);
#endif
}
#ifdef _WIN32
inline constexpr const char* kCpuColumn = "cpu_cycles";
#else
inline constexpr const char* kCpuColumn = "cpu_ns";
#endif

class Profiler {
 public:
  static constexpr size_t kSize = 16384;  // about 4.5 minutes at 60 FPS without draining
  static Profiler& Get() { static Profiler p; return p; }

  // Called by the swapping thread only (single producer).
  void Submit(Clock::time_point start, Clock::time_point paced, Clock::time_point submitted,
              Clock::time_point finished, int cap) {
    const uint64_t cpu = ThreadCpu();
    if (!started_) {
      started_ = true; origin_ = finished; previous_finish_ = finished; previous_cpu_ = cpu;
      StartWriter();
      return;
    }
    const uint64_t w = write_.load(std::memory_order_relaxed);
    if (w - read_.load(std::memory_order_acquire) >= kSize) {
      dropped_.fetch_add(1, std::memory_order_relaxed);
    } else {
      auto ns = [](Clock::duration d) { return uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(d).count()); };
      ring_[w % kSize] = Record{++frame_, ns(finished - origin_), ns(finished - previous_finish_),
                                ns(start - previous_finish_), ns(paced - start), ns(submitted - paced),
                                ns(finished - submitted), cpu - previous_cpu_, cap};
      write_.store(w + 1, std::memory_order_release);
    }
    previous_finish_ = finished; previous_cpu_ = cpu;
  }

 private:
  void StartWriter() {
    std::string path = REXCVAR_GET(ufc_profiler_file);
    if (path.empty()) path = "ufc-profiler.csv";
    file_ = std::fopen(path.c_str(), "wb");
    if (!file_) { REXLOG_ERROR("[ufc-profiler] enabled=false reason=open_failed path={}", path); return; }
    std::fprintf(file_, "frame,t_ns,interval_ns,guest_ns,pace_ns,swap_ns,tail_ns,%s,cap\n", kCpuColumn);
    std::fflush(file_);
    REXLOG_INFO("[ufc-profiler] enabled=true path={} ring={}", path, kSize);
    std::thread([this] { Drain(); }).detach();
  }

  void Drain() {
    uint64_t reported_drops = 0;
    char line[256];
    for (;;) {
      std::this_thread::sleep_for(std::chrono::milliseconds(250));
      const uint64_t w = write_.load(std::memory_order_acquire);
      uint64_t r = read_.load(std::memory_order_relaxed);
      for (; r < w; ++r) {
        const Record& x = ring_[r % kSize];
        const int n = std::snprintf(line, sizeof line, "%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%d\n",
                                    (unsigned long long)x.frame, (unsigned long long)x.t,
                                    (unsigned long long)x.interval, (unsigned long long)x.guest,
                                    (unsigned long long)x.pace, (unsigned long long)x.swap,
                                    (unsigned long long)x.tail, (unsigned long long)x.cpu, x.cap);
        if (n > 0) std::fwrite(line, 1, size_t(n), file_);
      }
      read_.store(r, std::memory_order_release);
      std::fflush(file_);
      const uint64_t drops = dropped_.load(std::memory_order_relaxed);
      if (drops != reported_drops) { REXLOG_WARN("[ufc-profiler] dropped={}", drops); reported_drops = drops; }
    }
  }

  std::array<Record, kSize> ring_{};
  std::atomic<uint64_t> write_{0}, read_{0}, dropped_{0};
  FILE* file_ = nullptr;
  bool started_ = false;
  uint64_t frame_ = 0, previous_cpu_ = 0;
  Clock::time_point origin_{}, previous_finish_{};
};
}  // namespace ufc_profiler
