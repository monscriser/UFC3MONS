// 1.11: in-process CPU sampler for the QA bench (Windows). Off by default (--ufc_cpu_sampler=true turns it on).
//
// Every tick it checks each thread of the process with QueryThreadCycleTime. A thread that used cycles since the
// previous tick (more than ufc_cpu_sampler_min_cycles: suspending a thread makes it run a kernel APC, which
// costs it some cycles of its own) is "running" and is sampled every tick; an idle thread is sampled every Nth tick as "waiting". A
// sample suspends the thread, reads its instruction pointer and copies the top of its stack, then resumes it at once.
// Nothing is allocated and no lock is taken while a thread is suspended. The stack copy is scanned afterwards for the
// first return address inside the game executable, which names the caller of a wait or of a runtime routine.
//
// Samples are aggregated per time window and written as CSV next to the log:
//   ufc3-cpu-samples-<pid>.csv  window,ms,tid,state,module,rva,caller_rva,count
//   ufc3-cpu-threads-<pid>.csv  tid,name (written when a thread is first seen)
// (per process: a bench run can relaunch the game into the same folder).
// RVAs are relative to the module base; module 0 is the game executable, others are listed in the header comment
// lines ("#module,<index>,<name>"). Symbols are resolved offline (bancada/perf/cpu_samples_111.py with llvm-nm).
// The sampler logs its own CPU time ([ufc-cpu-sampler] lines) so its overhead is part of the record.
#include <rex/cvar.h>
#include <rex/logging.h>

REXCVAR_DEFINE_BOOL(ufc_cpu_sampler, false, "Tests", "Sample thread instruction pointers for the CPU profile (QA bench)");
REXCVAR_DEFINE_INT32(ufc_cpu_sampler_hz, 250, "Tests", "CPU sampler ticks per second");
REXCVAR_DEFINE_INT32(ufc_cpu_sampler_idle_every, 25, "Tests", "Sample idle threads every Nth tick");
REXCVAR_DEFINE_INT32(ufc_cpu_sampler_window_ms, 2000, "Tests", "CPU sampler aggregation window");
REXCVAR_DEFINE_INT32(ufc_cpu_sampler_min_cycles, 1000000, "Tests",
                     "Cycles a thread must use between ticks to count as running (a suspend/resume alone costs some)");

#if defined(_WIN32)
#include <windows.h>
#include <tlhelp32.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

REXCVAR_DECLARE(std::string, log_file);

namespace {
constexpr size_t kStackCopy = 1024;

struct Key {
  uint32_t tid;
  uint8_t state;  // 0 running, 1 waiting
  uint16_t module;
  uint32_t rva;
  uint32_t caller;
  bool operator==(const Key& o) const {
    return tid == o.tid && state == o.state && module == o.module && rva == o.rva && caller == o.caller;
  }
};
struct KeyHash {
  size_t operator()(const Key& k) const {
    uint64_t h = (uint64_t(k.tid) << 32) ^ (uint64_t(k.rva) * 0x9E3779B97F4A7C15ull) ^ (uint64_t(k.caller) << 7) ^
                 (uint64_t(k.module) << 48) ^ k.state;
    return size_t(h ^ (h >> 29));
  }
};

struct Tracked {
  HANDLE handle = nullptr;
  ULONG64 cycles = 0;
  bool seen = false;
};

struct Module {
  uintptr_t base, end;
  std::string name;
};

std::filesystem::path OutputFolder() {
  const std::string log = REXCVAR_GET(log_file);
  std::error_code error;
  if (!log.empty() && log != "NUL" && log != "nul") {
    const auto parent = std::filesystem::u8path(log).parent_path();
    if (!parent.empty() && std::filesystem::is_directory(parent, error)) return parent;
  }
  return std::filesystem::current_path(error);
}

std::vector<Module> Modules() {
  std::vector<Module> list;
  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
  if (snap == INVALID_HANDLE_VALUE) return list;
  MODULEENTRY32W entry{sizeof(entry)};
  for (BOOL ok = Module32FirstW(snap, &entry); ok; ok = Module32NextW(snap, &entry)) {
    char name[MAX_PATH];
    WideCharToMultiByte(CP_UTF8, 0, entry.szModule, -1, name, sizeof(name), nullptr, nullptr);
    list.push_back({uintptr_t(entry.modBaseAddr), uintptr_t(entry.modBaseAddr) + entry.modBaseSize, name});
  }
  CloseHandle(snap);
  return list;
}

void Run() {
  const int hz = REXCVAR_GET(ufc_cpu_sampler_hz) > 0 ? REXCVAR_GET(ufc_cpu_sampler_hz) : 250;
  const int idle_every = REXCVAR_GET(ufc_cpu_sampler_idle_every) > 0 ? REXCVAR_GET(ufc_cpu_sampler_idle_every) : 25;
  const int window_ms = REXCVAR_GET(ufc_cpu_sampler_window_ms) > 0 ? REXCVAR_GET(ufc_cpu_sampler_window_ms) : 2000;
  const ULONG64 min_cycles = REXCVAR_GET(ufc_cpu_sampler_min_cycles) > 0 ? ULONG64(REXCVAR_GET(ufc_cpu_sampler_min_cycles)) : 0;
  const auto folder = OutputFolder();
  const std::wstring pid = std::to_wstring(GetCurrentProcessId());
  FILE* samples = _wfopen((folder / (L"ufc3-cpu-samples-" + pid + L".csv")).c_str(), L"w");
  FILE* threads = _wfopen((folder / (L"ufc3-cpu-threads-" + pid + L".csv")).c_str(), L"w");
  if (!samples || !threads) {
    REXLOG_WARN("[ufc-cpu-sampler] could not open output files in {}", folder.string());
    if (samples) fclose(samples);
    if (threads) fclose(threads);
    return;
  }
  const DWORD self = GetCurrentThreadId();
  using GetThreadDescriptionFn = HRESULT(WINAPI*)(HANDLE, PWSTR*);
  const auto get_description = reinterpret_cast<GetThreadDescriptionFn>(
      reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetThreadDescription")));
  const uintptr_t exe = uintptr_t(GetModuleHandleW(nullptr));
  std::vector<Module> modules = Modules();
  uintptr_t exe_end = exe;
  for (const auto& m : modules)
    if (m.base == exe) exe_end = m.end;
  fprintf(samples, "#ufc-cpu-sampler hz=%d idle_every=%d window_ms=%d exe_base=0x%llx\n", hz, idle_every, window_ms,
          (unsigned long long)exe);
  for (size_t i = 0; i < modules.size(); ++i)
    fprintf(samples, "#module,%zu,%s,0x%llx\n", modules[i].base == exe ? size_t(0) : i + 1, modules[i].name.c_str(),
            (unsigned long long)modules[i].base);
  fputs("window,ms,tid,state,module,rva,caller_rva,count\n", samples);
  fputs("tid,name\n", threads);
  REXLOG_INFO("[ufc-cpu-sampler] started pid={} hz={} idle_every={} window_ms={} min_cycles={} folder={}",
              GetCurrentProcessId(), hz, idle_every, window_ms, min_cycles, folder.string());

  auto module_of = [&](uintptr_t address, uint32_t& rva) -> uint16_t {
    if (address >= exe && address < exe_end) {
      rva = uint32_t(address - exe);
      return 0;
    }
    for (size_t i = 0; i < modules.size(); ++i)
      if (address >= modules[i].base && address < modules[i].end) {
        rva = uint32_t(address - modules[i].base);
        return uint16_t(i + 1);
      }
    rva = uint32_t(address);
    return 0xFFFF;
  };

  std::unordered_map<DWORD, Tracked> tracked;
  std::unordered_map<Key, uint32_t, KeyHash> counts;
  alignas(16) uint8_t stack[kStackCopy];
  const auto start = std::chrono::steady_clock::now();
  const auto period = std::chrono::microseconds(1000000 / hz);
  auto next = start;
  uint64_t tick = 0, window = 0, total_samples = 0;
  auto window_start = start;
  auto last_refresh = start - std::chrono::seconds(2);
  auto last_report = start;

  auto flush = [&](uint64_t w, int64_t ms) {
    for (const auto& [k, n] : counts)
      fprintf(samples, "%llu,%lld,%u,%u,%u,0x%x,0x%x,%u\n", (unsigned long long)w, (long long)ms, k.tid, k.state,
              k.module, k.rva, k.caller, n);
    fflush(samples);
    counts.clear();
  };

  for (;;) {
    next += period;
    std::this_thread::sleep_until(next);
    const auto now = std::chrono::steady_clock::now();
    if (now - last_refresh >= std::chrono::seconds(1)) {
      last_refresh = now;
      HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
      if (snap != INVALID_HANDLE_VALUE) {
        for (auto& [tid, t] : tracked) t.seen = false;
        THREADENTRY32 entry{sizeof(entry)};
        for (BOOL ok = Thread32First(snap, &entry); ok; ok = Thread32Next(snap, &entry)) {
          if (entry.th32OwnerProcessID != GetCurrentProcessId() || entry.th32ThreadID == self) continue;
          auto& t = tracked[entry.th32ThreadID];
          t.seen = true;
          if (!t.handle) {
            t.handle = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE,
                                  entry.th32ThreadID);
            if (t.handle) {
              QueryThreadCycleTime(t.handle, &t.cycles);
              PWSTR description = nullptr;
              char name[256] = "";
              if (get_description && SUCCEEDED(get_description(t.handle, &description)) && description) {
                WideCharToMultiByte(CP_UTF8, 0, description, -1, name, sizeof(name), nullptr, nullptr);
                LocalFree(description);
              }
              for (char* c = name; *c; ++c)
                if (*c == ',' || *c == '\n') *c = ' ';
              fprintf(threads, "%lu,%s\n", entry.th32ThreadID, name);
              fflush(threads);
            }
          }
        }
        CloseHandle(snap);
        for (auto it = tracked.begin(); it != tracked.end();) {
          if (!it->second.seen) {
            if (it->second.handle) CloseHandle(it->second.handle);
            it = tracked.erase(it);
          } else {
            ++it;
          }
        }
        modules = Modules();
      }
    }
    const bool idle_tick = (tick++ % idle_every) == 0;
    for (auto& [tid, t] : tracked) {
      if (!t.handle) continue;
      ULONG64 cycles = 0;
      if (!QueryThreadCycleTime(t.handle, &cycles)) continue;
      const bool running = cycles - t.cycles > min_cycles;
      t.cycles = cycles;
      if (!running && !idle_tick) continue;
      CONTEXT context{};
      context.ContextFlags = CONTEXT_CONTROL;
      size_t copied = 0;
      if (SuspendThread(t.handle) == DWORD(-1)) continue;
      const bool ok = GetThreadContext(t.handle, &context) != 0;
      if (ok) {
        // The stack belongs to this process; reading it needs no lock and does not allocate.
        MEMORY_BASIC_INFORMATION info{};
        if (VirtualQuery(reinterpret_cast<void*>(context.Rsp), &info, sizeof(info)) && info.State == MEM_COMMIT) {
          const uintptr_t region_end = uintptr_t(info.BaseAddress) + info.RegionSize;
          copied = std::min<size_t>(kStackCopy, region_end - context.Rsp) & ~size_t(7);
          std::memcpy(stack, reinterpret_cast<const void*>(context.Rsp), copied);
        }
      }
      ResumeThread(t.handle);
      if (!ok) continue;
      Key key{tid, uint8_t(running ? 0 : 1), 0, 0, 0};
      key.module = module_of(context.Rip, key.rva);
      // First return address inside the executable (skipping the sampled address itself when it is already there).
      for (size_t at = 0; at + 8 <= copied; at += 8) {
        uintptr_t value;
        std::memcpy(&value, stack + at, 8);
        if (value > exe && value < exe_end && value != context.Rip) {
          key.caller = uint32_t(value - exe);
          break;
        }
      }
      ++counts[key];
      ++total_samples;
    }
    if (now - window_start >= std::chrono::milliseconds(window_ms)) {
      flush(window++, std::chrono::duration_cast<std::chrono::milliseconds>(window_start - start).count());
      window_start = now;
    }
    if (now - last_report >= std::chrono::seconds(30)) {
      last_report = now;
      FILETIME c, e, k, u;
      GetThreadTimes(GetCurrentThread(), &c, &e, &k, &u);
      const double cpu = ((uint64_t(k.dwHighDateTime) << 32 | k.dwLowDateTime) +
                          (uint64_t(u.dwHighDateTime) << 32 | u.dwLowDateTime)) / 1e7;
      const double wall = std::chrono::duration<double>(now - start).count();
      REXLOG_INFO("[ufc-cpu-sampler] wall={:.0f}s sampler_cpu={:.2f}s ({:.2f}% of one core) samples={} threads={}",
                  wall, cpu, wall > 0 ? 100.0 * cpu / wall : 0.0, total_samples, tracked.size());
    }
  }
}

struct Install {
  Install() {
    std::thread([] {
      // Command-line cvars are parsed after static initialization.
      std::this_thread::sleep_for(std::chrono::seconds(3));
      if (REXCVAR_GET(ufc_cpu_sampler)) Run();
    }).detach();
  }
} install;
}  // namespace
#endif
