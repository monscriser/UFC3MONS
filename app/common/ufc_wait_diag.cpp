// 1.11 diagnostic (UFC_WAIT_DIAG_UNIT=1 builds only, never a candidate): wall time the game spends in its
// kernel waits, per host thread, import, guest caller (LR) and first argument (object or delay). Every 2 s
// the busiest entries are logged as [ufc-wait] lines (ms per second of wall time).
#include "ufc3_init.h"
#include <rex/logging.h>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <map>
#include <mutex>
#include <tuple>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif

namespace {
using Clock = std::chrono::steady_clock;
struct Key {
  uint32_t tid, import, lr, arg;
  bool operator<(const Key& o) const { return std::tie(tid, import, lr, arg) < std::tie(o.tid, o.import, o.lr, o.arg); }
};
struct Value {
  double ms = 0;
  uint64_t calls = 0;
  int64_t delay_100ns = 0;  // KeDelayExecutionThread: requested interval (negative = relative)
};
const char* kNames[] = {"KeDelayExecutionThread", "KeWaitForMultipleObjects", "KeWaitForSingleObject",
                        "NtWaitForMultipleObjectsEx", "NtWaitForSingleObjectEx", "NtSetEvent", "KeSetEvent", "NtReleaseSemaphore"};
std::mutex g_mutex;
std::map<Key, Value> g_stats;
Clock::time_point g_window = Clock::now();

void Record(uint32_t import, uint32_t lr, uint32_t arg, double ms, int64_t delay) {
  std::lock_guard lock(g_mutex);
  auto& v = g_stats[{uint32_t(GetCurrentThreadId()), import, lr, arg}];
  v.ms += ms;
  ++v.calls;
  if (delay) v.delay_100ns = delay;
  const auto now = Clock::now();
  const double window = std::chrono::duration<double, std::milli>(now - g_window).count();
  if (window < 2000) return;
  std::vector<std::pair<Key, Value>> top(g_stats.begin(), g_stats.end());
  std::sort(top.begin(), top.end(), [](auto& a, auto& b) { return a.second.ms > b.second.ms; });
  // Signals cost nothing: list them by call count, the waits by time.
  std::vector<std::pair<Key, Value>> signals;
  for (auto& e : top)
    if (e.first.import >= 5) signals.push_back(e);
  std::sort(signals.begin(), signals.end(), [](auto& a, auto& b) { return a.second.calls > b.second.calls; });
  for (size_t i = 0; i < signals.size() && i < 10; ++i) {
    const auto& [k, val] = signals[i];
    REXLOG_INFO("[ufc-wait] signal tid={} {} lr={:08X} arg={:08X} calls_per_s={:.1f}", k.tid, kNames[k.import], k.lr,
                k.arg, val.calls * 1000.0 / window);
  }
  for (size_t i = 0, shown = 0; i < top.size() && shown < 14; ++i) {
    const auto& [k, val] = top[i];
    if (k.import >= 5) continue;
    ++shown;
    REXLOG_INFO("[ufc-wait] tid={} {} lr={:08X} arg={:08X} ms_per_s={:.1f} calls_per_s={:.1f} avg_ms={:.3f} delay={}",
                k.tid, kNames[k.import], k.lr, k.arg, val.ms * 1000.0 / window, val.calls * 1000.0 / window,
                val.ms / double(val.calls), val.delay_100ns);
  }
  REXLOG_INFO("[ufc-wait] ----");
  g_stats.clear();
  g_window = now;
}

template <uint32_t Import, void (*Real)(PPCContext&, uint8_t*)>
void Measure(PPCContext& ctx, uint8_t* base) {
  const uint32_t lr = uint32_t(ctx.lr);
  const uint32_t arg = ctx.r3.u32;
  int64_t delay = 0;
  if (Import == 0 && ctx.r5.u32) delay = int64_t(REX_LOAD_U64(ctx.r5.u32));  // (mode, alertable, interval*)
  const auto t0 = Clock::now();
  Real(ctx, base);
  Record(Import, lr, Import == 0 ? 0 : arg, std::chrono::duration<double, std::milli>(Clock::now() - t0).count(), delay);
}
}  // namespace

extern "C" {
void __real___imp__KeDelayExecutionThread(PPCContext&, uint8_t*);
void __real___imp__KeWaitForMultipleObjects(PPCContext&, uint8_t*);
void __real___imp__KeWaitForSingleObject(PPCContext&, uint8_t*);
void __real___imp__NtWaitForMultipleObjectsEx(PPCContext&, uint8_t*);
void __real___imp__NtWaitForSingleObjectEx(PPCContext&, uint8_t*);
void __wrap___imp__KeDelayExecutionThread(PPCContext& c, uint8_t* b) { Measure<0, __real___imp__KeDelayExecutionThread>(c, b); }
void __wrap___imp__KeWaitForMultipleObjects(PPCContext& c, uint8_t* b) { Measure<1, __real___imp__KeWaitForMultipleObjects>(c, b); }
void __wrap___imp__KeWaitForSingleObject(PPCContext& c, uint8_t* b) { Measure<2, __real___imp__KeWaitForSingleObject>(c, b); }
void __wrap___imp__NtWaitForMultipleObjectsEx(PPCContext& c, uint8_t* b) { Measure<3, __real___imp__NtWaitForMultipleObjectsEx>(c, b); }
void __wrap___imp__NtWaitForSingleObjectEx(PPCContext& c, uint8_t* b) { Measure<4, __real___imp__NtWaitForSingleObjectEx>(c, b); }
void __real___imp__NtSetEvent(PPCContext&, uint8_t*);
void __real___imp__KeSetEvent(PPCContext&, uint8_t*);
void __real___imp__NtCreateTimer(PPCContext&, uint8_t*);
void __real___imp__NtSetTimerEx(PPCContext&, uint8_t*);
void __wrap___imp__NtSetEvent(PPCContext& c, uint8_t* b) { Measure<5, __real___imp__NtSetEvent>(c, b); }
void __wrap___imp__KeSetEvent(PPCContext& c, uint8_t* b) { Measure<6, __real___imp__KeSetEvent>(c, b); }
void __real___imp__NtReleaseSemaphore(PPCContext&, uint8_t*);
void __real___imp__NtCreateEvent(PPCContext&, uint8_t*);
void __real___imp__NtCreateSemaphore(PPCContext&, uint8_t*);
void __wrap___imp__NtReleaseSemaphore(PPCContext& c, uint8_t* b) { Measure<7, __real___imp__NtReleaseSemaphore>(c, b); }
void __wrap___imp__NtCreateEvent(PPCContext& c, uint8_t* base) {
  const uint32_t out = c.r3.u32, type = c.r5.u32, lr = uint32_t(c.lr);
  __real___imp__NtCreateEvent(c, base);
  REXLOG_INFO("[ufc-wait] NtCreateEvent handle={:08X} type={} lr={:08X}", out ? REX_LOAD_U32(out) : 0, type, lr);
}
void __wrap___imp__NtCreateSemaphore(PPCContext& c, uint8_t* base) {
  const uint32_t out = c.r3.u32, lr = uint32_t(c.lr);
  __real___imp__NtCreateSemaphore(c, base);
  REXLOG_INFO("[ufc-wait] NtCreateSemaphore handle={:08X} lr={:08X}", out ? REX_LOAD_U32(out) : 0, lr);
}
void __wrap___imp__NtCreateTimer(PPCContext& c, uint8_t* base) {
  uint8_t* b = base;
  const uint32_t out = c.r3.u32, lr = uint32_t(c.lr);
  __real___imp__NtCreateTimer(c, b);
  REXLOG_INFO("[ufc-wait] NtCreateTimer handle={:08X} type={} lr={:08X} status={:08X}", out ? REX_LOAD_U32(out) : 0,
              c.r5.u32, lr, c.r3.u32);
}
void __wrap___imp__NtSetTimerEx(PPCContext& c, uint8_t* base) {
  uint8_t* b = base;
  const uint32_t handle = c.r3.u32, due = c.r4.u32, period = c.r9.u32, lr = uint32_t(c.lr);
  const int64_t due_100ns = due ? int64_t(REX_LOAD_U64(due)) : 0;
  __real___imp__NtSetTimerEx(c, b);
  static int logged = 0;
  if (logged++ < 40)
    REXLOG_INFO("[ufc-wait] NtSetTimerEx handle={:08X} due_100ns={} period_ms={} lr={:08X}", handle, due_100ns, period, lr);
}
}
