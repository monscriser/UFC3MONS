// 1.12: the game freezes for about 410 ms twice before a fight. Its main thread bakes a 64x64 texture on the CPU
// (sub_82C4D068), one texel at a time: sub_82C4C0F0 evaluates curves for up to 100 layers per texel. The texel depends
// only on its arguments and on the 15 curve parameters in the object, and the same bake is repeated for every presentation.
//
// The values the game's own code returned are kept and reused for equal arguments. The first bake is spread over the
// CPU: the texels of a row differ only in f4, and the f4 values are the same in every row, so after the first row the
// others are computed in parallel by the game's own code, each worker with its own register context and guest stack.
// A value is therefore always what the game's code computed. Arguments not foreseen run the game's code as before.
// The Original has the same code at the same addresses.
#include "ufc3_init.h"
#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>

REXCVAR_DEFINE_BOOL(ufc_fast_table_bake, true, "UFC", "Reuse and parallelize the texture the game computes on the CPU before a fight");
REXCVAR_DEFINE_BOOL(ufc_table_bake_verify, false, "Tests", "Compare every reused texel with the game's own code");

extern "C" void __imp__sub_82C4C0F0(PPCContext& ctx, uint8_t* base);
extern "C" void __imp__sub_82C4D068(PPCContext& ctx, uint8_t* base);

namespace {
// What a texel depends on: the curve parameters (+32..+92 of the object) and the size argument, then f1..f4.
using Parameters = std::array<uint32_t, 16>;
using Arguments = std::array<uint64_t, 4>;
using Texel = std::array<uint32_t, 4>;
struct Hash {
  size_t operator()(const Arguments& a) const {
    uint64_t h = 0x9E3779B97F4A7C15ull;
    for (uint64_t v : a) h = (h ^ (v >> 29) ^ v) * 0xBF58476D1CE4E5B9ull;
    return size_t(h ^ (h >> 32));
  }
};
struct Table {
  Parameters parameters;
  std::unordered_map<Arguments, Texel, Hash> texels;
};

constexpr uint32_t kMaxWorkers = 7;        // besides the game's thread
constexpr uint32_t kStackSize = 0x4000;    // guest stack of a worker; the code uses under 2 KB
constexpr uint32_t kOutOffset = 0x3F00;    // the texel it returns
constexpr uint32_t kStackTop = 0x3E00;     // it also writes 60 bytes above its stack pointer
constexpr size_t kMaxTables = 16, kMaxTexels = 32768;

std::mutex g_mutex;  // one bake at a time; a second thread runs the game's code
std::deque<Table> g_tables;
std::vector<uint64_t> g_row, g_next_row;  // f4 of the texels of a row: complete, and of the row in progress
std::array<uint64_t, 2> g_row_start{};    // f1, f2 of the row in progress
uint32_t g_stacks = 0;
uint64_t g_reused = 0, g_computed = 0, g_parallel = 0, g_different = 0;

// The worker threads live as long as the process and are never destroyed (the game exits without unwinding).
class Workers {
 public:
  static Workers& Get() { static Workers* workers = new Workers; return *workers; }
  uint32_t count() const { return count_; }
  // Runs job(worker) on every worker and on the calling thread (the last index), and waits for all.
  template <typename Job> void Run(Job&& job) {
    {
      std::lock_guard lock(mutex_);
      job_ = [](void* p, uint32_t i) { (*static_cast<std::remove_reference_t<Job>*>(p))(i); };
      data_ = &job;
      pending_ = count_;
      ++generation_;
    }
    wake_.notify_all();
    job(count_);
    std::unique_lock lock(mutex_);
    done_.wait(lock, [this] { return pending_ == 0; });
  }

 private:
  Workers() {
    count_ = std::clamp(std::thread::hardware_concurrency() / 2, 1u, kMaxWorkers + 1) - 1;
    for (uint32_t i = 0; i < count_; ++i) std::thread([this, i] { Work(i); }).detach();
  }
  void Work(uint32_t index) {
    uint64_t seen = 0;
    for (;;) {
      void (*job)(void*, uint32_t);
      void* data;
      {
        std::unique_lock lock(mutex_);
        wake_.wait(lock, [&] { return generation_ != seen; });
        seen = generation_;
        job = job_;
        data = data_;
      }
      job(data, index);
      std::lock_guard lock(mutex_);
      if (--pending_ == 0) done_.notify_one();
    }
  }
  std::mutex mutex_;
  std::condition_variable wake_, done_;
  void (*job_)(void*, uint32_t) = nullptr;
  void* data_ = nullptr;
  uint64_t generation_ = 0;
  uint32_t pending_ = 0, count_ = 0;
};

uint64_t Bits(double value) { uint64_t bits; std::memcpy(&bits, &value, 8); return bits; }
double Value(uint64_t bits) { double value; std::memcpy(&value, &bits, 8); return value; }

Texel ReadTexel(uint8_t* base, uint32_t address) {
  Texel texel;
  for (uint32_t i = 0; i < 4; ++i) texel[i] = REX_LOAD_U32(address + i * 4);
  return texel;
}

Table& FindTable(uint8_t* base, uint32_t object, uint32_t size) {
  Parameters parameters;
  for (uint32_t i = 0; i < 15; ++i) parameters[i] = REX_LOAD_U32(object + 32 + i * 4);
  parameters[15] = size;
  for (Table& table : g_tables)
    if (table.parameters == parameters) return table;
  if (g_tables.size() == kMaxTables) g_tables.pop_front();
  g_tables.push_back({parameters, {}});
  return g_tables.back();
}

// Computes the texels of the row of `arguments` that are not in the table, with the game's code.
void ComputeRow(PPCContext& ctx, uint8_t* base, Table& table, const Arguments& arguments) {
  std::vector<Arguments> work;
  for (uint64_t f4 : g_row) {
    const Arguments a{arguments[0], arguments[1], arguments[2], f4};
    if (!table.texels.count(a)) work.push_back(a);
  }
  std::vector<Texel> results(work.size());
  std::atomic<uint32_t> next{0};
  const uint32_t csr = ctx.fpscr.getcsr();  // rounding and flush mode of the game's thread
  Workers::Get().Run([&](uint32_t worker) {
    PPCContext local = ctx;
    const uint32_t host_csr = local.fpscr.getcsr();
    local.fpscr.setcsr(csr);
    const uint32_t stack = g_stacks + worker * kStackSize;
    for (uint32_t i; (i = next++) < work.size();) {
      PPCContext call = local;
      call.r1.u64 = stack + kStackTop;
      call.r3.u64 = stack + kOutOffset;
      call.f1.f64 = Value(work[i][0]);
      call.f2.f64 = Value(work[i][1]);
      call.f3.f64 = Value(work[i][2]);
      call.f4.f64 = Value(work[i][3]);
      __imp__sub_82C4C0F0(call, base);
      results[i] = ReadTexel(base, stack + kOutOffset);
    }
    local.fpscr.setcsr(host_csr);
  });
  for (size_t i = 0; i < work.size(); ++i) table.texels.emplace(work[i], results[i]);
  g_parallel += work.size();
}
}  // namespace

REX_HOOK_RAW(sub_82C4C0F0) {
  static const bool on = REXCVAR_GET(ufc_fast_table_bake), verify = REXCVAR_GET(ufc_table_bake_verify);
  std::unique_lock lock(g_mutex, std::defer_lock);
  if (!on || !lock.try_lock()) return __imp__sub_82C4C0F0(ctx, base);
  const uint32_t out = ctx.r3.u32;
  const Arguments arguments{Bits(ctx.f1.f64), Bits(ctx.f2.f64), Bits(ctx.f3.f64), Bits(ctx.f4.f64)};
  Table& table = FindTable(base, ctx.r4.u32, ctx.r9.u32);
  if (table.texels.size() > kMaxTexels) table.texels.clear();

  // Learn the f4 values of a row.
  if (g_row_start != std::array<uint64_t, 2>{arguments[0], arguments[1]}) {
    if (g_next_row.size() > 1) g_row = g_next_row;
    g_next_row.clear();
    g_row_start = {arguments[0], arguments[1]};
  }
  if (g_next_row.size() < 1024) g_next_row.push_back(arguments[3]);

  auto found = table.texels.find(arguments);
  if (found == table.texels.end() && g_row.size() > 1 && g_row[0] == arguments[3]) {
    if (!g_stacks) g_stacks = REX_KERNEL_MEMORY()->SystemHeapAlloc((kMaxWorkers + 1) * kStackSize, 0x1000);
    if (g_stacks) ComputeRow(ctx, base, table, arguments);
    found = table.texels.find(arguments);
  }
  if (found == table.texels.end()) {
    __imp__sub_82C4C0F0(ctx, base);
    table.texels.emplace(arguments, ReadTexel(base, out));
    ++g_computed;
    return;
  }
  ++g_reused;
  const Texel texel = found->second;
  if (verify) {
    __imp__sub_82C4C0F0(ctx, base);
    if (ReadTexel(base, out) != texel && ++g_different <= 20)
      REXLOG_WARN("[ufc-table-bake] DIFFERENT texel reused={:08X} game={:08X}", texel[0], REX_LOAD_U32(out));
    return;
  }
  for (uint32_t i = 0; i < 4; ++i) REX_STORE_U32(out + i * 4, texel[i]);
}

// The whole bake: one log line with its time.
REX_HOOK_RAW(sub_82C4D068) {
  const auto start = std::chrono::steady_clock::now();
  __imp__sub_82C4D068(ctx, base);
  const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
  std::lock_guard lock(g_mutex);
  REXLOG_INFO("[ufc-table-bake] ms={:.1f} total texels: reused={} (parallel={}) serial={} different={} tables={}", ms,
              g_reused, g_parallel, g_computed, g_different, g_tables.size());
}
