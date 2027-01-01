// Windows crash report (P14.6). When the game dies from an exception nobody handled (the emulator's own
// write-watch faults are handled earlier by its vectored handler and never reach this filter), write one line to
// the game log with the exception code, module and offset, flush the log, and save a small minidump next to it.
// Also logs std::terminate (uncaught C++ exception) and, since 1.15.1 (#43), std::abort: the runtime's [FATAL]
// errors ("Call to invalid or unregistered function at guest address 0x00000000") end in abort, which skips the
// exception filter, so they left no dump and no stack. The abort report adds the guest thread's link register
// (the game code right after the call that failed). Linux: the same lines from SIGABRT/SIGILL/SIGFPE
// (SIGSEGV/SIGBUS stay the runtime's: its write watches use them).
// Off with --ufc_crash_report=false.
// Test only: environment UFC_TEST_CRASH=<seconds> makes a thread read address 0 after that time.
#include "ufc3_init.h"
#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/logging/api.h>
#include <rex/system/thread_state.h>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string>

namespace {
// The guest thread state of the crashing thread, if it is a game thread: lr is the return address the generated
// code stored before its last call, last_indirect_target the address of the last indirect (bctrl) call.
void LogGuestContext() {
  auto* ts = rex::runtime::ThreadState::Get();
  if (!ts || !ts->context()) return;
  const PPCContext& c = *ts->context();
  REXLOG_ERROR("[ufc-crash-guest] lr=0x{:08X} last_indirect_target=0x{:08X} r1=0x{:08X} r3=0x{:08X} r4=0x{:08X} "
               "r31=0x{:08X} guest_thread={}",
               uint32_t(c.lr), c.last_indirect_target, c.r1.u32, c.r3.u32, c.r4.u32, c.r31.u32,
               rex::runtime::ThreadState::GetThreadID());
}
}  // namespace

REXCVAR_DEFINE_BOOL(ufc_crash_report, true, "UFC", "Log unhandled crashes (code, module, offset) and save a minidump next to the log");
REXCVAR_DEFINE_BOOL(ufc_crash_export_downloads, true, "UFC", "Automatically copy the crash log to the user's Downloads folder and notify the launcher");

namespace {
std::filesystem::path CrashRegistryDir() {
#if defined(_WIN32)
  if (const wchar_t* p = _wgetenv(L"RECOMPLAUNCHER_DATA"); p && *p) return std::filesystem::path(p);
  if (const wchar_t* p = _wgetenv(L"UFC3_SETTINGS_ROOT"); p && *p) return std::filesystem::path(p);
  if (const wchar_t* p = _wgetenv(L"LOCALAPPDATA"); p && *p) return std::filesystem::path(p) / L"UFC3MONS-P11-Camisas";
#else
  if (const char* p = std::getenv("RECOMPLAUNCHER_DATA"); p && *p) return std::filesystem::path(p);
  if (const char* p = std::getenv("UFC3_SETTINGS_ROOT"); p && *p) return std::filesystem::path(p);
  if (const char* p = std::getenv("XDG_CONFIG_HOME"); p && *p) return std::filesystem::path(p) / "ufc3mons-p11-camisas";
  if (const char* p = std::getenv("HOME"); p && *p) return std::filesystem::path(p) / ".config/ufc3mons-p11-camisas";
#endif
  return {};
}

std::filesystem::path CrashDownloadsDir() {
  std::error_code ec;
#if defined(_WIN32)
  if (const wchar_t* p = _wgetenv(L"USERPROFILE"); p && *p) {
    auto d = std::filesystem::path(p) / L"Downloads";
    std::filesystem::create_directories(d, ec);
    if (std::filesystem::is_directory(d, ec)) return d;
  }
#else
  if (const char* p = std::getenv("HOME"); p && *p) {
    auto d = std::filesystem::path(p) / "Downloads";
    std::filesystem::create_directories(d, ec);
    if (std::filesystem::is_directory(d, ec)) return d;
  }
#endif
  return {};
}

void ExportCrashToDownloads(const std::string& summary) {
  if (!REXCVAR_GET(ufc_crash_export_downloads)) return;
  try {
    const auto downloads = CrashDownloadsDir();
    if (downloads.empty()) return;
    std::time_t now = std::time(nullptr);
    std::tm tm_now{};
#if defined(_WIN32)
    localtime_s(&tm_now, &now);
#else
    localtime_r(&now, &tm_now);
#endif
    char stamp[32];
    std::snprintf(stamp, sizeof(stamp), "%04d%02d%02d-%02d%02d%02d",
                  tm_now.tm_year + 1900, tm_now.tm_mon + 1, tm_now.tm_mday,
                  tm_now.tm_hour, tm_now.tm_min, tm_now.tm_sec);
    const auto dest = downloads / (std::string("UFC3MONS-crash-") + stamp + ".log");
    const std::string log_path = REXCVAR_GET(log_file);
    std::error_code ec;
    bool copied = false;
    if (!log_path.empty() && log_path != "NUL" && log_path != "nul" && log_path != "/dev/null") {
      const auto src = std::filesystem::u8path(log_path);
      if (std::filesystem::is_regular_file(src, ec)) {
        copied = std::filesystem::copy_file(src, dest, std::filesystem::copy_options::overwrite_existing, ec);
      }
    }
    if (!copied) {
      std::ofstream out(dest, std::ios::binary | std::ios::trunc);
      if (out) {
        out << "UFC3MONS crash report (" << stamp << ")\n" << summary << "\n";
        copied = true;
      }
    }
    if (copied) {
      const auto u8 = dest.u8string();
      const std::string dest_str(reinterpret_cast<const char*>(u8.data()), u8.size());
      REXLOG_ERROR("[ufc-crash] exported crash log to {}", dest_str);
      const auto reg = CrashRegistryDir();
      if (!reg.empty()) {
        std::filesystem::create_directories(reg / "config", ec);
        std::ofstream marker(reg / "config" / "last-crash.txt", std::ios::binary | std::ios::trunc);
        if (marker) {
          marker << "path=" << dest_str << "\n";
          marker << "summary=" << summary << "\n";
        }
      }
    }
  } catch (...) {}
}
}  // namespace

#if defined(_WIN32)
#include <windows.h>
#include <dbghelp.h>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <string>
#include <thread>

namespace {
std::atomic<bool> g_reported{false};

std::filesystem::path DumpFolder() {
  const std::string log = REXCVAR_GET(log_file);
  std::error_code error;
  if (!log.empty() && log != "NUL" && log != "nul") {
    const auto parent = std::filesystem::u8path(log).parent_path();
    if (!parent.empty() && std::filesystem::is_directory(parent, error)) return parent;
  }
  wchar_t temp[MAX_PATH];
  return GetTempPathW(MAX_PATH, temp) ? std::filesystem::path(temp) : std::filesystem::path(L".");
}

void WriteDump(EXCEPTION_POINTERS* pointers) {
  SYSTEMTIME t;
  GetLocalTime(&t);
  wchar_t name[96];
  swprintf(name, 96, L"ufc3-crash-%04d%02d%02d-%02d%02d%02d.dmp", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
  const auto path = DumpFolder() / name;
  HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) return;
  MINIDUMP_EXCEPTION_INFORMATION info{GetCurrentThreadId(), pointers, FALSE};
  const BOOL ok = MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), file,
                                    MINIDUMP_TYPE(MiniDumpWithThreadInfo | MiniDumpWithIndirectlyReferencedMemory),
                                    pointers ? &info : nullptr, nullptr, nullptr);
  CloseHandle(file);
  REXLOG_ERROR("[ufc-crash] minidump {} {}", ok ? "saved" : "failed", path.string());
}

void LogModuleAddress(uintptr_t pc, int frame, uint32_t code = 0) {
  HMODULE module = nullptr;
  char path[MAX_PATH]{};
  if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                          reinterpret_cast<LPCSTR>(pc), &module))
    return;
  const DWORD size = GetModuleFileNameA(module, path, MAX_PATH);
  if (!size || size >= MAX_PATH) return;
  const char* base = std::strrchr(path, '\\');
  const auto offset = pc - uintptr_t(module);
  if (frame == 0) {
    REXLOG_ERROR("[ufc-crash-export] code=0x{:08X} module={} offset=0x{:X}", code, base ? base + 1 : path, offset);
  } else {
    REXLOG_ERROR("[ufc-crash-export] frame={} module={} offset=0x{:X}", frame, base ? base + 1 : path, offset);
  }
}

void LogCrashStack(CONTEXT context) {
  for (int frame = 1; frame <= 24 && context.Rip; ++frame) {
    const auto old_sp = context.Rsp;
    DWORD64 image_base = 0;
    if (auto* function = RtlLookupFunctionEntry(context.Rip, &image_base, nullptr)) {
      PVOID handler_data = nullptr;
      DWORD64 establisher = 0;
      RtlVirtualUnwind(UNW_FLAG_NHANDLER, image_base, context.Rip, function, &context,
                       &handler_data, &establisher, nullptr);
    } else {
      if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(context.Rsp),
                             &context.Rip, sizeof(context.Rip), nullptr))
        break;
      context.Rsp += sizeof(context.Rip);
    }
    if (!context.Rip || context.Rsp <= old_sp) break;
    // The unwind PC is a return address. Attribute it to the calling instruction's module.
    LogModuleAddress(context.Rip - 1, frame);
  }
}

LONG WINAPI OnUnhandled(EXCEPTION_POINTERS* pointers) {
  if (!REXCVAR_GET(ufc_crash_report) || g_reported.exchange(true)) return EXCEPTION_CONTINUE_SEARCH;
  LogGuestContext();
  const EXCEPTION_RECORD* r = pointers->ExceptionRecord;
  HMODULE module = nullptr;
  char name[MAX_PATH] = "?";
  if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                         static_cast<LPCSTR>(r->ExceptionAddress), &module))
    GetModuleFileNameA(module, name, MAX_PATH);
  const char* base = std::strrchr(name, '\\');
  const uintptr_t offset = module ? uintptr_t(r->ExceptionAddress) - uintptr_t(module) : uintptr_t(r->ExceptionAddress);
  REXLOG_ERROR("[ufc-crash] code=0x{:08X} module={} offset=0x{:X} access={} target=0x{:X} thread={}",
               uint32_t(r->ExceptionCode), base ? base + 1 : name, offset,
               r->NumberParameters > 0 ? int(r->ExceptionInformation[0]) : -1,
               r->NumberParameters > 1 ? uint64_t(r->ExceptionInformation[1]) : 0, GetCurrentThreadId());
  LogModuleAddress(reinterpret_cast<uintptr_t>(r->ExceptionAddress), 0, r->ExceptionCode);
  rex::FlushLogging();
  WriteDump(pointers);
  if (pointers->ContextRecord) LogCrashStack(*pointers->ContextRecord);
  rex::FlushLogging();
  char summary[256];
  std::snprintf(summary, sizeof(summary), "code=0x%08X module=%s offset=0x%llX",
                uint32_t(r->ExceptionCode), base ? base + 1 : name, static_cast<unsigned long long>(offset));
  ExportCrashToDownloads(summary);
  return EXCEPTION_CONTINUE_SEARCH;
}

[[noreturn]] void OnTerminate() {
  if (REXCVAR_GET(ufc_crash_report) && !g_reported.exchange(true)) {
    std::string what = "unknown";
    if (auto e = std::current_exception()) {
      try { std::rethrow_exception(e); } catch (const std::exception& x) { what = x.what(); } catch (...) {}
    }
    REXLOG_ERROR("[ufc-crash] std::terminate (uncaught C++ exception: {}) thread={}", what, GetCurrentThreadId());
    WriteDump(nullptr);
    rex::FlushLogging();
    ExportCrashToDownloads("std::terminate: " + what);
  }
  std::abort();
}

void OnAbort(int) {
  if (REXCVAR_GET(ufc_crash_report) && !g_reported.exchange(true)) {
    REXLOG_ERROR("[ufc-crash] abort (the fatal error is the line above) thread={}", GetCurrentThreadId());
    LogGuestContext();
    CONTEXT context{};
    RtlCaptureContext(&context);
    EXCEPTION_RECORD record{};
    record.ExceptionCode = 0xC0000409;  // what the process ends with: STATUS_STACK_BUFFER_OVERRUN (fail fast)
    record.ExceptionAddress = reinterpret_cast<PVOID>(context.Rip);
    EXCEPTION_POINTERS pointers{&record, &context};
    rex::FlushLogging();
    WriteDump(&pointers);
    LogCrashStack(context);
    rex::FlushLogging();
    ExportCrashToDownloads("abort (fatal error)");
  }
}

struct Install {
  Install() {
    SetUnhandledExceptionFilter(OnUnhandled);
    std::set_terminate(OnTerminate);
    std::signal(SIGABRT, OnAbort);
    if (const char* s = std::getenv("UFC_TEST_CRASH")) {
      const int seconds = std::atoi(s);
      if (seconds > 0)
        std::thread([seconds] {
          std::this_thread::sleep_for(std::chrono::seconds(seconds));
          volatile int* zero = nullptr;
          *zero = 1;  // test crash
        }).detach();
    }
  }
} install;
}  // namespace
#elif defined(__linux__)
#include <dlfcn.h>
#include <execinfo.h>
#include <unistd.h>
#include <atomic>

namespace {
std::atomic<bool> g_reported{false};

void OnSignal(int sig, siginfo_t* info, void*) {
  if (REXCVAR_GET(ufc_crash_report) && !g_reported.exchange(true)) {
    REXLOG_ERROR("[ufc-crash] signal={} address=0x{:X} thread={}", sig,
                 info ? reinterpret_cast<uintptr_t>(info->si_addr) : 0, uint64_t(gettid()));
    LogGuestContext();
    void* frames[32];
    const int count = backtrace(frames, 32);
    for (int i = 1; i < count; ++i) {
      Dl_info dl{};
      const auto pc = reinterpret_cast<uintptr_t>(frames[i]);
      if (dladdr(frames[i], &dl) && dl.dli_fname) {
        const char* base = std::strrchr(dl.dli_fname, '/');
        REXLOG_ERROR("[ufc-crash-export] frame={} module={} offset=0x{:X}", i, base ? base + 1 : dl.dli_fname,
                     pc - reinterpret_cast<uintptr_t>(dl.dli_fbase) - 1);
      }
    }
    rex::FlushLogging();
    char summary[128];
    std::snprintf(summary, sizeof(summary), "signal=%d address=0x%llX", sig,
                  static_cast<unsigned long long>(info ? reinterpret_cast<uintptr_t>(info->si_addr) : 0));
    ExportCrashToDownloads(summary);
  }
  // Default action (core dump / exit code) as before.
  std::signal(sig, SIG_DFL);
  raise(sig);
}

struct Install {
  Install() {
    struct sigaction action{};
    action.sa_sigaction = OnSignal;
    action.sa_flags = SA_SIGINFO | SA_RESETHAND;
    sigemptyset(&action.sa_mask);
    for (int sig : {SIGABRT, SIGILL, SIGFPE}) sigaction(sig, &action, nullptr);
  }
} install;
}  // namespace
#endif
