#include "ufc_wait_diag.h"
#include "ufc3_init.h"
#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include "ufc_round_card.h"
#include <cstring>
#include <stdexcept>
#include <atomic>
#include <condition_variable>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <chrono>
#ifdef _WIN32
#include <windows.h>
#include <dbghelp.h>
#else
#include "ufc_linux_crash.h"
#endif
REXCVAR_DEFINE_BOOL(ufc_caf_diagnostics,false,"Tests","Trace isolated CAF-save reproduction");
REXCVAR_DEFINE_STRING(ufc_crash_capture,"","Tests","Explicit isolated crash dump path");
REXCVAR_DEFINE_BOOL(ufc_caf_queue_submit,true,"UFC","Run the Reborn CAF serial capture and command submission on the render queue");
REXCVAR_DEFINE_BOOL(ufc_caf_queue_fence,true,"UFC","Run the Reborn CAF device fence wait on the existing render queue");
REXCVAR_DEFINE_BOOL(ufc_caf_render_queue,true,"UFC","Run Reborn CAF texture copies on the existing render queue");
namespace {
struct CafJob{std::mutex mutex;std::condition_variable completed;bool done=false;bool fence=false;bool submit=false;uint32_t arguments[5]{};uint64_t result=0;};
std::mutex jobs_mutex;std::map<uint32_t,std::shared_ptr<CafJob>> jobs;
std::shared_ptr<CafJob> FindJob(uint32_t self){std::lock_guard lock(jobs_mutex);auto it=jobs.find(self);return it==jobs.end()?nullptr:it->second;}
thread_local bool in_caf_save=false;
uint32_t Word(uint8_t* base,uint32_t address){
 if(address<0x10000||address>0xfffffffbu)return 0xdeadbeef;
#ifdef _WIN32
 MEMORY_BASIC_INFORMATION m{};if(!VirtualQuery(base+address,&m,sizeof(m))||m.State!=MEM_COMMIT||(m.Protect&(PAGE_NOACCESS|PAGE_GUARD)))return 0xdeadbeef;
#endif
 uint32_t value;std::memcpy(&value,base+address,4);return __builtin_bswap32(value);
}
#ifdef _WIN32
LONG CALLBACK Capture(EXCEPTION_POINTERS* p){
 if(!in_caf_save||p->ExceptionRecord->ExceptionCode!=EXCEPTION_ACCESS_VIOLATION||p->ExceptionRecord->NumberParameters<2||p->ExceptionRecord->ExceptionInformation[1]!=0x100000018ULL)return EXCEPTION_CONTINUE_SEARCH;
 auto path=REXCVAR_GET(ufc_crash_capture);if(path.empty())return EXCEPTION_CONTINUE_SEARCH;
 auto file=CreateFileA(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);if(file==INVALID_HANDLE_VALUE)return EXCEPTION_CONTINUE_SEARCH;
 MINIDUMP_EXCEPTION_INFORMATION info{GetCurrentThreadId(),p,FALSE};MiniDumpWriteDump(GetCurrentProcess(),GetCurrentProcessId(),file,MiniDumpNormal,&info,nullptr,nullptr);CloseHandle(file);return EXCEPTION_CONTINUE_SEARCH;
}
#endif
}
#ifndef _WIN32
namespace {
std::string linux_crash_path;
bool CaptureLinux(const ufc_linux::Fault& fault){
 if(in_caf_save&&uintptr_t(fault.address)==0x100000018ULL&&!linux_crash_path.empty())ufc_linux_crash::Capture(linux_crash_path.c_str(),fault);
 return false;
}
}
#endif
void InstallUfcCafDiagnostics(){
#ifdef _WIN32
 if(REXCVAR_GET(ufc_caf_diagnostics)&&!REXCVAR_GET(ufc_crash_capture).empty())AddVectoredExceptionHandler(1,Capture);
#else
 if(REXCVAR_GET(ufc_caf_diagnostics)&&!REXCVAR_GET(ufc_crash_capture).empty()){linux_crash_path=REXCVAR_GET(ufc_crash_capture);if(!ufc_linux::AddFaultHandler(CaptureLinux))REXLOG_WARN("[ufc-caf] Linux crash capture could not be installed");}
#endif
}
extern "C" void __imp__sub_82794700(PPCContext&,uint8_t*);
extern "C" void __imp__sub_82794378(PPCContext&,uint8_t*);
extern "C" void __imp__sub_82384100(PPCContext&,uint8_t*);
void UfcNativeCall(uint8_t call,void(*original)(PPCContext&,uint8_t*),PPCContext& ctx,uint8_t* base);  // ufc_native_hooks.cpp
extern "C" void __imp__sub_8236F328(PPCContext&,uint8_t*);
extern "C" void __imp__sub_82370568(PPCContext&,uint8_t*);
extern "C" void __imp__sub_8274A0D8(PPCContext&,uint8_t*);
REX_HOOK_RAW(sub_82794700){
 if(uint32_t(ctx.lr)!=0x8325f094){__imp__sub_82794700(ctx,base);return;}
 in_caf_save=true;auto self=ctx.r3.u32;auto desc=Word(base,self+4);auto global=Word(base,0x833c8100);
 if(REXCVAR_GET(ufc_caf_diagnostics))REXLOG_WARN("[caf-save] enter lr={:08X} sp={:08X} self={:08X} desc={:08X} global={:08X} descriptor={:08X},{:08X},{:08X},{:08X},{:08X} state={:08X}",uint32_t(ctx.lr),ctx.r1.u32,self,desc,global,Word(base,desc),Word(base,desc+4),Word(base,desc+8),Word(base,desc+12),Word(base,desc+68),Word(base,self+480));rex::FlushLogging();
 if(REXCVAR_GET(ufc_caf_render_queue)&&desc>=0x10000&&desc<=0xffffff9fu&&Word(base,desc+68)==0){
  // Native game queue already dispatches this exact callback. Keep its stack
  // descriptor alive until the existing completion word is set by the callback.
  auto job=std::make_shared<CafJob>();{
   std::lock_guard lock(jobs_mutex);if(!jobs.emplace(self,job).second)throw std::runtime_error("Duplicate CAF texture-copy request");
  }
  REX_STORE_U32(desc+68,1);
  __imp__sub_82794700(ctx,base);
  {std::unique_lock lock(job->mutex);job->completed.wait(lock,[&]{return job->done;});}
  REX_STORE_U32(desc+68,0);{std::lock_guard lock(jobs_mutex);jobs.erase(self);}
  REXLOG_INFO("[ufc-caf] render-queue copy completed self={:08X}",self);
 }else __imp__sub_82794700(ctx,base);if(REXCVAR_GET(ufc_caf_diagnostics))REXLOG_WARN("[caf-save] leave r3={:08X} sp={:08X}",ctx.r3.u32,ctx.r1.u32);in_caf_save=false;
}
REX_HOOK_RAW(sub_82794378){
 auto job=FindJob(ctx.r3.u32);bool queued=bool(job);
 if(job&&(job->fence||job->submit)){
  // Preserve the dispatcher's context and stack. Execute the unmodified D3D
  // wait on the render thread, using its own guest stack and thread-local state.
  PPCContext call=ctx;
  call.r3.u64=job->arguments[0];call.r4.u64=job->arguments[1];
  call.r5.u64=job->arguments[2];call.r6.u64=job->arguments[3];call.r7.u64=job->arguments[4];
  if(job->submit)__imp__sub_82370568(call,base);
  else __imp__sub_8236F328(call,base);
  {std::lock_guard lock(job->mutex);job->result=call.r3.u64;job->done=true;}
  job->completed.notify_one();return;
 }

 if(queued){in_caf_save=true;if(REXCVAR_GET(ufc_caf_diagnostics))REXLOG_WARN("[caf-queue] callback self={:08X}",ctx.r3.u32);}
 if(in_caf_save&&REXCVAR_GET(ufc_caf_diagnostics)){auto desc=Word(base,ctx.r3.u32+4);REXLOG_WARN("[caf-save] immediate desc={:08X} source={:08X} destination={:08X}",desc,Word(base,desc+4),Word(base,desc+8));rex::FlushLogging();}
 __imp__sub_82794378(ctx,base);if(job){
  // Publish host completion only after the guest callback has fully returned;
  // the caller may now reuse its stack and release texture resources safely.
  {std::lock_guard lock(job->mutex);job->done=true;}job->completed.notify_one();in_caf_save=false;
 }
}
REX_HOOK_RAW(sub_82384100){
 if(in_caf_save&&REXCVAR_GET(ufc_caf_diagnostics)){REXLOG_WARN("[caf-save] draw-indexed lr={:08X} device={:08X} index-buffer={:08X} primitive={} start={} count={} r7={:08X}",uint32_t(ctx.lr),ctx.r3.u32,Word(base,ctx.r3.u32+12684),ctx.r4.u32,ctx.r5.u32,ctx.r6.u32,ctx.r7.u32);rex::FlushLogging();}
 // 1.10: DrawIndexedVertices is also a Vulkan Native entry point; the dispatch is a no-op without rexgpu-native.
 UfcNativeCall(/*native_x_renderer::Call::kDrawIndexedVertices*/0,&__imp__sub_82384100,ctx,base);
}

// The mod's copy was queued, but its following fence/flush still accessed the
// shared D3D device from the save worker. Queue that exact call as well.
REX_HOOK_RAW(sub_8236F328){
 if(!REXCVAR_GET(ufc_caf_queue_fence)||uint32_t(ctx.lr)!=0x8325f0dc){
  if(!ufc_wait_diag::Enabled()){__imp__sub_8236F328(ctx,base);return;}
  const uint32_t device=ctx.r3.u32,target=ctx.r4.u32,lr=uint32_t(ctx.lr);
  const uint32_t ptr=target?REX_LOAD_U32(device+11024):0,before=target?REX_LOAD_U32(ptr):0,issued=target?REX_LOAD_U32(device+11036):0;
  const auto begin=ufc_wait_diag::Now();
  __imp__sub_8236F328(ctx,base);
  const auto end=ufc_wait_diag::Now();
  struct Sample{uint32_t lr=0,device=0,target=0,before=0,after=0,issued=0;uint64_t n=0,ns=0,max=0;};
  static thread_local std::array<Sample,32> samples{};
  static thread_local uint64_t last=begin;
  for(auto& sample:samples)if(!sample.n||sample.lr==lr){sample.lr=lr;sample.device=device;sample.target=target;sample.before=before;sample.after=target?REX_LOAD_U32(ptr):0;sample.issued=issued;++sample.n;sample.ns+=end-begin;if(end-begin>sample.max)sample.max=end-begin;break;}
  if(end-last>=1000000000ULL){
   for(const auto& sample:samples)if(sample.n)REXLOG_INFO("[ufc-guest-fence] qpc_ns={} span_ms={:.3f} lr={:08X} device={:08X} target={:08X} before={:08X} after={:08X} issued={:08X} count={} total_ms={:.3f} max_ms={:.3f}",end,double(end-last)/1e6,sample.lr,sample.device,sample.target,sample.before,sample.after,sample.issued,sample.n,double(sample.ns)/1e6,double(sample.max)/1e6);
   samples={};last=end;
  }
  return;
 }
 auto job=std::make_shared<CafJob>();job->fence=true;
 job->arguments[0]=ctx.r3.u32;job->arguments[1]=ctx.r4.u32;job->arguments[2]=ctx.r5.u32;job->arguments[3]=ctx.r6.u32;job->arguments[4]=ctx.r7.u32;
 const auto key=ctx.r1.u32; // Opaque live request token; never dereferenced as an object.
 {std::lock_guard lock(jobs_mutex);if(!jobs.emplace(key,job).second)throw std::runtime_error("Duplicate CAF fence request");}
 ctx.r3.u64=Word(base,0x833c8100);ctx.r4.u64=0x82794378;ctx.r5.u64=key;
 __imp__sub_8274A0D8(ctx,base);
 {std::unique_lock lock(job->mutex);job->completed.wait(lock,[&]{return job->done;});ctx.r3.u64=job->result;}
 {std::lock_guard lock(jobs_mutex);jobs.erase(key);}
 REXLOG_INFO("[ufc-caf] render-queue fence completed device={:08X} serial={:08X}",job->arguments[0],job->arguments[1]);
}

// Static audit EXP-043: 82370568 is NOT a read-only serial getter. It reads
// device+11036, writes device+11056 and calls 82370460 -> 823702D8, which
// submits and advances shared command-buffer pointers. v41 queued only the
// following wait; this intervening flush still raced the render producer.
// Preserve the original serial capture, flush and result on the render queue.
REX_HOOK_RAW(sub_82370568){
 if(!REXCVAR_GET(ufc_caf_queue_submit)||uint32_t(ctx.lr)!=0x8325f0c4){__imp__sub_82370568(ctx,base);return;}
 auto job=std::make_shared<CafJob>();job->submit=true;
 job->arguments[0]=ctx.r3.u32;job->arguments[1]=ctx.r4.u32;job->arguments[2]=ctx.r5.u32;job->arguments[3]=ctx.r6.u32;job->arguments[4]=ctx.r7.u32;
 const auto key=ctx.r1.u32;
 {std::lock_guard lock(jobs_mutex);if(!jobs.emplace(key,job).second)throw std::runtime_error("Duplicate CAF submit request");}
 ctx.r3.u64=Word(base,0x833c8100);ctx.r4.u64=0x82794378;ctx.r5.u64=key;
 __imp__sub_8274A0D8(ctx,base);
 {std::unique_lock lock(job->mutex);job->completed.wait(lock,[&]{return job->done;});ctx.r3.u64=job->result;}
 {std::lock_guard lock(jobs_mutex);jobs.erase(key);}
 REXLOG_INFO("[ufc-caf] render-queue submit completed device={:08X} serial={:08X}",job->arguments[0],uint32_t(job->result));
}

#include <immintrin.h>
REXCVAR_DEFINE_BOOL(ufc_spin_backoff,false,"UFC","Bounded pause/yield between original guest GPU wait checks");
extern "C" void __imp__sub_82374768(PPCContext&,uint8_t*);
REXCVAR_DEFINE_INT32(ufc_spin_sleep_us,200,"UFC","Maximum timer delay between long guest wait checks, microseconds");
REX_HOOK_RAW(sub_82374768) {
 if(REXCVAR_GET(ufc_spin_backoff)) {
  thread_local uint32_t steps=0;
  thread_local std::chrono::steady_clock::time_point last{};
  const auto now=std::chrono::steady_clock::now();
  if(now-last>std::chrono::milliseconds(2))steps=0;
  if(steps<128)++steps;
  if(steps<=64){for(int i=0;i<8;++i)_mm_pause();}
  else if(steps<128)std::this_thread::yield();
  else {
#ifdef _WIN32
   struct SpinTimer{HANDLE value=CreateWaitableTimerExW(nullptr,nullptr,2,TIMER_ALL_ACCESS);~SpinTimer(){if(value)CloseHandle(value);}};
   thread_local SpinTimer timer;
   const int us=REXCVAR_GET(ufc_spin_sleep_us);
   LARGE_INTEGER due;due.QuadPart=-int64_t(std::clamp(us,0,1000))*10;
   if(us>0 && timer.value && SetWaitableTimer(timer.value,&due,0,nullptr,nullptr,FALSE))WaitForSingleObject(timer.value,INFINITE);
   else std::this_thread::yield();
#else
   const int us=std::clamp(REXCVAR_GET(ufc_spin_sleep_us),0,1000);if(us>0)ufc_linux::WaitMicroseconds(us);else std::this_thread::yield();
#endif
  }
  last=std::chrono::steady_clock::now();
 }
 __imp__sub_82374768(ctx,base);
}

// Reborn 1.2 (and high-usage CAF/stage loads across all editions):
// sub_82284EB8 allocates from a ranged physical pool [min, max] via XPhysicalAllocEx
// (sub_823C7638). When the pool is full and the kernel's ranged fallback returns a
// physical address below `min`, sub_82284EB8 explicitly frees it and returns NULL,
// causing callers (sub_8225F778 memset, sub_82794378 DXT compression, CAF texture save)
// to crash or produce black skin textures. When the original call returns NULL, retry
// directly across the full physical heap; sub_82285130/sub_82285088 safely frees any
// physical pointer via pool 0's lock + XPhysicalFree.
REXCVAR_DEFINE_BOOL(ufc_phys_alloc_fallback,true,"UFC","Retry failed ranged physical pool allocations anywhere in physical memory");
extern "C" void __imp__sub_82284EB8(PPCContext&,uint8_t*);
extern "C" void __imp__sub_82284480(PPCContext&,uint8_t*);
extern "C" void __imp__sub_823C7638(PPCContext&,uint8_t*);
extern "C" void __imp__sub_823C76A8(PPCContext&,uint8_t*);
extern "C" void __imp__sub_823C7928(PPCContext&,uint8_t*);
extern "C" void __imp__sub_82EFCA20(PPCContext&,uint8_t*);
REX_HOOK_RAW(sub_82284EB8){
 const uint32_t size=ctx.r3.u32,flags=ctx.r4.u32;
 const PPCContext entry=ctx;
 __imp__sub_82284EB8(ctx,base);
 if(ctx.r3.u32!=0||size==0||!REXCVAR_GET(ufc_phys_alloc_fallback))return;
 PPCContext call=entry;
 call.r3.u64=flags;
 __imp__sub_82284480(call,base);
 const uint32_t align=call.r3.u32;
 const uint32_t protect=REX_LOAD_U32(0x8326EE2Cu+((flags>>26)&0xCu));
 call=entry;
 call.r3.u64=size;
 call.r4.u64=0;
 call.r5.u64=0x1FFFFFFFu;
 call.r6.u64=align;
 call.r7.u64=protect;
 __imp__sub_823C7638(call,base);
 const uint32_t ptr=call.r3.u32;
 if(!ptr){
  REXLOG_ERROR("[ufc-phys-alloc-fallback] FAILED size=0x{:X} flags=0x{:08X} align=0x{:X}",size,flags,align);
  return;
 }
 if(flags&0x40000000u){
  PPCContext sz=entry;
  sz.r3.u64=ptr;
  __imp__sub_823C76A8(sz,base);
  const uint32_t actual=sz.r3.u32;
  PPCContext zero=entry;
  zero.r3.u64=ptr;
  zero.r4.u64=0;
  zero.r5.u64=actual;
  if(((flags>>28)&0x3u)==1u)__imp__sub_82EFCA20(zero,base);
  else __imp__sub_823C7928(zero,base);
 }
 static std::atomic<uint32_t> count{0};
 const uint32_t n=++count;
 if(n<=32||(n&63)==0){
  REXLOG_WARN("[ufc-phys-alloc-fallback] n={} ptr=0x{:08X} size=0x{:X} flags=0x{:08X} align=0x{:X}",n,ptr,size,flags,align);
 }
 ctx.r3.u64=ptr;
}

// The 1.2 scoring trampoline at 83DD7CB0 runs between __savegprlr_24
// and the real frame allocation. Its f13 and FPSCR spills at -384+312
// and -384+320 alias the caller's nonvolatile r24/r25 slots.
extern "C" void __imp__sub_82B6E700(PPCContext&,uint8_t*);
REX_HOOK_RAW(sub_82B6E700){
 const auto r24=ctx.r24.u64, r25=ctx.r25.u64;
 const uint32_t sp=ctx.r1.u32;
 __imp__sub_82B6E700(ctx,base);
 if(ctx.r24.u64!=r24 || ctx.r25.u64!=r25){
  REXLOG_INFO("[ufc-score] restore r24={:08X}->{:08X} r25={:08X}->{:08X} sp={:08X}/{:08X}",
              ctx.r24.u32,uint32_t(r24),ctx.r25.u32,uint32_t(r25),sp,ctx.r1.u32);
  ctx.r24.u64=r24;
  ctx.r25.u64=r25;
 }
}

extern "C" void __imp__sub_82B86080(PPCContext&,uint8_t*);
REX_HOOK_RAW(sub_82B86080){
 const auto r30=ctx.r30.u64, r31=ctx.r31.u64;
 const uint32_t sp=ctx.r1.u32;
 __imp__sub_82B86080(ctx,base);
 if(sp!=ctx.r1.u32 || ctx.r30.u64!=r30 || ctx.r31.u64!=r31)
  REXLOG_ERROR("[ufc-score] round exit changed sp={:08X}/{:08X} r30={:08X}/{:08X} r31={:08X}/{:08X}",
               sp,ctx.r1.u32,uint32_t(r30),ctx.r30.u32,uint32_t(r31),ctx.r31.u32);
}

// sub_82CDCE00 caps the frame stream at 12 MiB, relative to buffer + 64.
// sub_82CDD538 then appends the event stream at the next 32-byte boundary.
// Its source (sub_827D7ED0) is 512 KiB. Reserve both without changing the
// guest's frame limit, offsets, replay timing or any other allocation.
static constexpr uint32_t kReplayFrames = 12u << 20;
static constexpr uint32_t kReplayStorage = 64u + kReplayFrames + (512u << 10);
// A physical fallback has no 16-byte guest pool header. Any caller freeing a
// fallback pointer via sub_8279DFD0 or sub_8279D1C0 (e.g. replay destructor
// 82CDD0B8 or post-fight CAF teardown in Career/Title Mode, Issue #55) would
// otherwise walk invalid pool metadata at ptr-16 and crash with 0xC0000005.
// Track ALL physical fallback allocations from sub_8279CF88, sub_8279DD90 and
// sub_8279DF38 (Issue #56) and release them cleanly via XPhysicalFree.
static std::mutex physical_pool_mutex;
static std::map<uint32_t,uint32_t> physical_pool_fallbacks;
// Last fallback events, printed when the game frees an invalid pointer.
struct FallbackEvent{uint32_t ptr,size,lr,thread;uint64_t serial;bool freed;};
static FallbackEvent fallback_events[8192];
static uint64_t fallback_serial=0;
static void NoteFallback(uint32_t ptr,uint32_t size,uint32_t lr,uint32_t thread,bool freed){  // under physical_pool_mutex
 fallback_events[fallback_serial%8192]={ptr,size,lr,thread,fallback_serial,freed};++fallback_serial;
}
static bool ReportInvalidPoolFree(PPCContext& ctx,uint8_t* base,uint32_t ptr){
 if(ptr==0||ptr>=0x10000u)return false;
 REXLOG_ERROR("[ufc-pool-bad-free] ptr=0x{:08X} lr=0x{:08X} r13=0x{:08X} r25=0x{:08X} r30=0x{:08X} r31=0x{:08X}",ptr,uint32_t(ctx.lr),ctx.r13.u32,ctx.r25.u32,ctx.r30.u32,ctx.r31.u32);
 auto valid=[](uint32_t a){return a>=0x40000000u&&a<0xFFFFF000u;};
 auto words=[&](const char* name,uint32_t a){
  if(!valid(a))return;
  REXLOG_ERROR("[ufc-pool-bad-free] {} 0x{:08X}: {:08X} {:08X} {:08X} {:08X} {:08X} {:08X} {:08X} {:08X} {:08X} {:08X} {:08X} {:08X}",name,a,REX_LOAD_U32(a),REX_LOAD_U32(a+4),REX_LOAD_U32(a+8),REX_LOAD_U32(a+12),REX_LOAD_U32(a+16),REX_LOAD_U32(a+20),REX_LOAD_U32(a+24),REX_LOAD_U32(a+28),REX_LOAD_U32(a+32),REX_LOAD_U32(a+36),REX_LOAD_U32(a+40),REX_LOAD_U32(a+44));
  std::lock_guard lock(physical_pool_mutex);
  int shown=0;
  for(uint64_t i=0;i<8192&&i<fallback_serial&&shown<12;++i){
   const auto& e=fallback_events[(fallback_serial-1-i)%8192];
   if((e.ptr&0x1FFFFFFFu)<=(a&0x1FFFFFFFu)&&(a&0x1FFFFFFFu)<(e.ptr&0x1FFFFFFFu)+((e.size+0xFFFu)&~0xFFFu)){
    ++shown;REXLOG_ERROR("[ufc-pool-bad-free]   event {} of {}: {} 0x{:08X} size=0x{:X} lr=0x{:08X} r13=0x{:08X}",e.serial,fallback_serial,e.freed?"free":"alloc",e.ptr,e.size,e.lr,e.thread);
   }
  }
 };
 words("object(r25)",ctx.r25.u32);
 words("vector(r31)",ctx.r31.u32);
 if(valid(ctx.r25.u32))words("buffer",REX_LOAD_U32(ctx.r25.u32+12));
 return true;
}
extern "C" void __imp__sub_823C76B0(PPCContext&,uint8_t*);
extern "C" void __imp__sub_8279D1C0(PPCContext&,uint8_t*);
extern "C" void __imp__sub_8279DFD0(PPCContext&,uint8_t*);

// The r4/r5 "pool" argument is only a 4-bit tag: the heap that serves (or refuses) a request
// is the calling thread's current one (sub_8279C6C8), an entry of the table at *0x833CEDF8.
extern "C" void __imp__sub_8279C6C8(PPCContext&,uint8_t*);
static uint32_t CurrentGuestHeap(PPCContext call,uint8_t* base){__imp__sub_8279C6C8(call,base);return call.r3.u32;}
static void LogGuestHeaps(uint8_t* base,const char* why){
 const uint32_t table=REX_LOAD_U32(0x833CEDF8u);
 if(!table)return;
 for(uint32_t i=0;i<28;++i){
  const uint32_t h=table+i*44u,size=REX_LOAD_U32(h+4)-REX_LOAD_U32(h);
  if(size)REXLOG_INFO("[ufc-heaps] {} heap={} start=0x{:08X} size={}K used={}K peak={}K",why,i,REX_LOAD_U32(h),size>>10,REX_LOAD_U32(h+36)>>6,REX_LOAD_U32(h+40)>>6);
 }
}
REXCVAR_DEFINE_INT32(ufc_heap_log,0,"Tests","Log size, use and peak of every guest heap each N seconds");
static void LogGuestHeapsTimed(uint8_t* base){
 const int every=REXCVAR_GET(ufc_heap_log);
 if(every<=0)return;
 static std::atomic<int64_t> next{0};
 const int64_t now=std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
 int64_t due=next.load();
 if(now>=due&&next.compare_exchange_strong(due,now+every))LogGuestHeaps(base,"timed");
}
static uint32_t AllocatePhysicalPoolFallback(PPCContext call,uint8_t* base,uint32_t size,uint32_t align,const char* tag,uint32_t pool){
 // Small blocks use 4 KiB pages: after a fight hundreds of them can arrive at once.
 const uint32_t min_align=size<0x10000u?0x1000u:0x10000u;
 const uint32_t effective_align=(align>min_align)?align:min_align;
 call.r3.u64=size;
 call.r4.u64=0;
 call.r5.u64=0x1FFFFFFFu;
 call.r6.u64=effective_align;
 call.r7.u64=0x4u;  // PAGE_READWRITE
 __imp__sub_823C7638(call,base);
 const uint32_t ptr=call.r3.u32;
 const uint32_t heap=CurrentGuestHeap(call,base);
 static std::atomic<uint32_t> heaps_seen{0};
 if(heap<32&&!(heaps_seen.fetch_or(1u<<heap)&(1u<<heap)))LogGuestHeaps(base,tag);
 if(ptr){
  {
   std::lock_guard lock(physical_pool_mutex);
   physical_pool_fallbacks.insert_or_assign(ptr,size);
   NoteFallback(ptr,size,uint32_t(call.lr),call.r13.u32,false);
  }
  static std::atomic<uint32_t> alloc_count{0};
  const uint32_t n=++alloc_count;
  if(n<=32||(n&63)==0||std::strcmp(tag,"replay")==0){
   REXLOG_WARN("[ufc-phys-alloc-fallback] {} n={} pool={} heap={} lr=0x{:08X} size=0x{:X} align=0x{:X} -> 0x{:08X}",tag,n,pool,heap,uint32_t(call.lr),size,effective_align,ptr);
  }
 }else{
  REXLOG_ERROR("[ufc-phys-alloc-fallback] {} FAILED pool={} size=0x{:X} align=0x{:X}",tag,pool,size,effective_align);
 }
 return ptr;
}

static bool TryFreePhysicalPoolFallback(PPCContext& ctx,uint8_t* base,uint32_t ptr,const char* via){
 bool physical=false;
 uint32_t size=0;
 {
  std::lock_guard lock(physical_pool_mutex);
  auto it=physical_pool_fallbacks.find(ptr);
  if(it!=physical_pool_fallbacks.end()){
   physical=true;
   size=it->second;
   physical_pool_fallbacks.erase(it);
   NoteFallback(ptr,size,uint32_t(ctx.lr),ctx.r13.u32,true);
  }
 }
 if(!physical)return false;
 PPCContext call=ctx;
 call.r3.u64=ptr;
 __imp__sub_823C76B0(call,base);
 static std::atomic<uint32_t> free_count{0};
 const uint32_t n=++free_count;
 if(n<=32||(n&63)==0||size==kReplayStorage){
  REXLOG_INFO("[ufc-phys-alloc-fallback] freed via {} n={} ptr=0x{:08X} size=0x{:X}",via,n,ptr,size);
 }
 return true;
}

REX_HOOK_RAW(sub_8279D1C0){
 const uint32_t ptr=ctx.r3.u32;
 if(ptr && TryFreePhysicalPoolFallback(ctx,base,ptr,"sub_8279D1C0"))return;
 if(ReportInvalidPoolFree(ctx,base,ptr))return;
 __imp__sub_8279D1C0(ctx,base);
}

REX_HOOK_RAW(sub_8279DFD0){
 const uint32_t ptr=ctx.r3.u32;
 if(ptr && TryFreePhysicalPoolFallback(ctx,base,ptr,"sub_8279DFD0"))return;
 if(ReportInvalidPoolFree(ctx,base,ptr))return;
 __imp__sub_8279DFD0(ctx,base);
}

// sub_8279D118 returns the usable size of a pool block, read from its header. A
// physical fallback has no header, so answer from the tracked size instead.
extern "C" void __imp__sub_8279D118(PPCContext&,uint8_t*);
REX_HOOK_RAW(sub_8279D118){
 {
  std::lock_guard lock(physical_pool_mutex);
  const auto it=physical_pool_fallbacks.find(ctx.r3.u32);
  if(it!=physical_pool_fallbacks.end()){ctx.r3.u64=it->second;return;}
 }
 __imp__sub_8279D118(ctx,base);
}

// sub_8279DD90(units of 16 bytes, pool) is the game's common allocator when the
// current heap is not heap 0. Its ~2400 callers rarely check for NULL: after career
// fights the full pool crashed sub_827A5CF0 (write 0x20) and sub_82786DC0 (read 0x0),
// Issues #65, #67, #68 and #70. Fall back here once instead of guarding each caller.
// sub_8279DF38 is excluded: it passes the result to sub_8279CEA0, which rewrites the
// pool header before the block, and its own hook already falls back with the alignment.
static thread_local bool in_aligned_pool_alloc=false;
REXCVAR_DEFINE_INT32(ufc_pool_exhaust_test,0,"Tests","Simulate a full guest pool: -1 at the call sites of issues #65 and #70, N on every Nth call");
static bool SimulatePoolExhausted(uint32_t lr){
 const int n=REXCVAR_GET(ufc_pool_exhaust_test);
 if(n==0)return false;
 if(n<0)return lr==0x827A5CC8u||lr==0x82786E64u;
 static std::atomic<uint32_t> calls{0};
 return ++calls%uint32_t(n)==0;
}
extern "C" void __imp__sub_8279DD90(PPCContext&,uint8_t*);
REX_HOOK_RAW(sub_8279DD90){
 const bool replay=uint32_t(ctx.lr)==0x82CDD04Cu && ctx.r3.u32==kReplayFrames/16u;
 if(replay)ctx.r3.u64=kReplayStorage/16u;
 const uint32_t units=ctx.r3.u32;
 const PPCContext entry=ctx;
 if(!in_aligned_pool_alloc && SimulatePoolExhausted(uint32_t(ctx.lr)))ctx.r3.u64=0;
 else __imp__sub_8279DD90(ctx,base);
 if(!ctx.r3.u32 && !in_aligned_pool_alloc && units<0x2000000u && REXCVAR_GET(ufc_phys_alloc_fallback)){
  const uint32_t ptr=AllocatePhysicalPoolFallback(entry,base,units?units*16u:16u,replay?0x10000u:16u,replay?"replay":"sub_8279DD90",entry.r4.u32);
  if(ptr)ctx.r3.u64=ptr;
 }
 if(replay)REXLOG_INFO("[ufc-replay] units path base={:08X} capacity={:X}",ctx.r3.u32,kReplayStorage);
}

// Reborn 1.2 (Title Mode / Exhibition post-fight celebration shirts, Issue #56):
// sub_8279DF38(size, align, pool) allocates aligned buffers from a fixed guest pool
// (e.g. pool 0 at lr=0x827A4A68) and callers immediately memcpy into r3 without a
// null check. When the guest pool is exhausted, fall back to XPhysicalAllocEx and
// track the pointer so sub_8279D1C0/sub_8279DFD0 frees it safely.
extern "C" void __imp__sub_8279DF38(PPCContext&,uint8_t*);
REX_HOOK_RAW(sub_8279DF38){
 const uint32_t size=ctx.r3.u32,align=ctx.r4.u32,pool=ctx.r5.u32;
 const PPCContext entry=ctx;
 in_aligned_pool_alloc=true;
 __imp__sub_8279DF38(ctx,base);
 in_aligned_pool_alloc=false;
 if(ctx.r3.u32!=0||!REXCVAR_GET(ufc_phys_alloc_fallback))return;
 const uint32_t alloc_size=size?size:16u;
 const uint32_t ptr=AllocatePhysicalPoolFallback(entry,base,alloc_size,align,"sub_8279DF38",pool);
 if(ptr)ctx.r3.u64=ptr;
}

// Reborn 1.2 (UFC / high-memory arenas): sub_8279CF88(size, pool) allocates large fight buffers
// (e.g. 12 MB replay buffer in sub_82CDCE98) and callers memset(r3, 0, size) without a null check.
// When the fixed guest pool is exhausted, fall back to XPhysicalAllocEx across the full physical heap.
extern "C" void __imp__sub_8279CF88(PPCContext&,uint8_t*);
REX_HOOK_RAW(sub_8279CF88){
 const bool replay=uint32_t(ctx.lr)==0x82CDD040u && ctx.r3.u32==kReplayFrames;
 if(replay)ctx.r3.u64=kReplayStorage;
 const uint32_t size=ctx.r3.u32,pool=ctx.r4.u32;
 const PPCContext entry=ctx;
 __imp__sub_8279CF88(ctx,base);
 LogGuestHeapsTimed(base);
 if(replay){
  if(!ctx.r3.u32 && REXCVAR_GET(ufc_phys_alloc_fallback))
   ctx.r3.u64=AllocatePhysicalPoolFallback(entry,base,kReplayStorage,0x10000u,"replay",pool);
  REXLOG_INFO("[ufc-replay] bytes path base={:08X} capacity={:X}",ctx.r3.u32,kReplayStorage);
  return;
 }
 if(ctx.r3.u32!=0||size==0||!REXCVAR_GET(ufc_phys_alloc_fallback))return;
 const uint32_t ptr=AllocatePhysicalPoolFallback(entry,base,size,16u,"sub_8279CF88",pool);
 if(ptr)ctx.r3.u64=ptr;
}

// Reborn 1.2 (Title Mode / Exhibition post-fight cutscene transitions, Issue #57):
// sub_82220188 (operator new) dispatches to sub_8279DD90(units, pool=1) when
// sub_8279D3B0() == 0. When pool 1 is exhausted, it returns NULL and callers like
// sub_82B694D0 pass NULL straight to sub_827A5A58 (read of 0x10). Fall back to
// tracked physical memory (freed safely by sub_822201E8 -> sub_8279DFD0 -> XPhysicalFree).
extern "C" void __imp__sub_82220188(PPCContext&,uint8_t*);
REX_HOOK_RAW(sub_82220188){
 const uint32_t size=ctx.r3.u32;
 const PPCContext entry=ctx;
 __imp__sub_82220188(ctx,base);
 if(ctx.r3.u32!=0||!REXCVAR_GET(ufc_phys_alloc_fallback))return;
 const uint32_t alloc_size=size?size:16u;
 const uint32_t ptr=AllocatePhysicalPoolFallback(entry,base,alloc_size,16u,"sub_82220188",1u);
 if(ptr)ctx.r3.u64=ptr;
}

// Defense-in-depth for Issue #57 Crash 1: if sub_827A5A58 is ever called with a NULL
// object pointer (e.g. lr=0x82B69560), return -1 so the caller's error path handles it
// cleanly instead of faulting on read of 0x00000010.
extern "C" void __imp__sub_827A5A58(PPCContext&,uint8_t*);
REX_HOOK_RAW(sub_827A5A58){
 if(ctx.r3.u32==0u){
  REXLOG_WARN("[ufc-pool-null-guard] sub_827A5A58 skipped null ptr (lr=0x{:08X})",uint32_t(ctx.lr));
  ctx.r3.s64=-1;
  return;
 }
 __imp__sub_827A5A58(ctx,base);
}

// Defense-in-depth for Issue #57 Crash 2: sub_82FF3A08 (LZX tiled texture decompression)
// writes decompressed texels into the destination D3DBaseTexture (r4). If both BaseAddress
// (r4+32) and MipAddress (r4+44) are 0 (unallocated texture), skip instead of writing to 0x0.
extern "C" void __imp__sub_82FF3A08(PPCContext&,uint8_t*);
REX_HOOK_RAW(sub_82FF3A08){
 const uint32_t tex=ctx.r4.u32;
 if(tex==0u||(tex>=0x40000000u&&tex<=0xFFFFFE00u&&(REX_LOAD_U32(tex+32u)&0xFFFFF000u)==0u&&(REX_LOAD_U32(tex+44u)&0xFFFFF000u)==0u)){
  REXLOG_WARN("[ufc-tex-null-guard] sub_82FF3A08 skipped null texture surface (tex=0x{:08X} lr=0x{:08X})",tex,uint32_t(ctx.lr));
  ctx.r3.s64=0;
  return;
 }
 __imp__sub_82FF3A08(ctx,base);
}

// Reborn 1.2 (CAF -> Edit Technique -> Standing Techniques scroll, Issue #61 & #53):
// sub_829F0850 reads ptr = *(self + 0x15D5C) and checks ptr == 0, then dereferences
// uint16_t *(ptr). Certain Reborn 1.2 standing technique slots store a small sentinel
// (e.g. 0x00000001) instead of NULL, causing an immediate 0xC0000005 read at 0x00000001.
extern "C" void __imp__sub_829F0850(PPCContext&,uint8_t*);
REX_HOOK_RAW(sub_829F0850){
 const uint32_t self=ctx.r3.u32;
 if(self>=0x40000000u&&self<=0xFFF00000u){
  const uint32_t ptr=REX_LOAD_U32(self+0x15D5Cu);
  if(ptr!=0u&&ptr<0x10000u){
   REXLOG_WARN("[ufc-caf-tech-guard] sub_829F0850 skipped invalid ptr=0x{:08X} at self+0x15D5C (self=0x{:08X} lr=0x{:08X})",ptr,self,uint32_t(ctx.lr));
   return;
  }
 }
 __imp__sub_829F0850(ctx,base);
}

// Reborn 1.2 (e.g. WBC Boxing / new modes after long sessions or CAF loads):
// sub_82D13B28 writes state words (6, 7) to *(r3 + 292) without null-checking the pointer.
// Guard against a null pointer there so fight intro transitions never crash on write to 0x0.
REXCVAR_DEFINE_BOOL(ufc_fight_intro_null_guard,true,"UFC","Guard null pointer writes in sub_82D13B28 during fight intro");
extern "C" void __imp__sub_82D13B28(PPCContext&,uint8_t*);
REX_HOOK_RAW(sub_82D13B28){
 if(REXCVAR_GET(ufc_fight_intro_null_guard)&&ctx.r3.u32>=0x40000000u&&ctx.r3.u32<=0xFFFFFE00u){
  const uint32_t slot=REX_LOAD_U32(ctx.r3.u32+292u);
  if(slot==0u){
   REXLOG_WARN("[ufc-fight-intro-guard] sub_82D13B28 skipped null ptr at r3+292 (r3=0x{:08X} lr=0x{:08X})",ctx.r3.u32,uint32_t(ctx.lr));
   return;
  }
 }
 __imp__sub_82D13B28(ctx,base);
}

// Reborn 1.2 (new promotions e.g. IBJJF): sub_82B38778 / sub_82C40FA8 (commentary init) can be called
// with r3=0xFFFFFFFF or with *(0x833DFA84) == 0 (no commentary object for this discipline), crashing on
// lwz r11, 80(r3) or lwz r3, 72(0) -> target 0x100000048.
extern "C" void __imp__sub_82B38778(PPCContext&,uint8_t*);
extern "C" void __imp__sub_82C40FA8(PPCContext&,uint8_t*);
extern "C" void __imp__sub_827D7440(PPCContext&,uint8_t*);
REX_HOOK_RAW(sub_82B38778){
 if(REXCVAR_GET(ufc_fight_intro_null_guard)){
  const uint32_t self=ctx.r3.u32;
  const uint32_t audio_mgr=REX_LOAD_U32(0x833DFA84u);
  if(self<0x40000000u||self>0xFFFFFE00u||audio_mgr<0x40000000u||audio_mgr>0xFFFFFE00u){
   REXLOG_WARN("[ufc-fight-intro-guard] sub_82B38778 skipped invalid ptr r3=0x{:08X} audio_mgr=0x{:08X} lr=0x{:08X}",self,audio_mgr,uint32_t(ctx.lr));
   return;
  }
  // Execute the 3 (sub_82C40FA8, sub_827D7440) pairs with per-step null checks on *(0x833DFA84).
  static constexpr uint32_t kIds[3]={0xFA836EA2u,0x71DBE034u,0xA5F1B81Fu};
  for(int i=0;i<3;++i){
   PPCContext c1=ctx;
   c1.r3.u64=self;
   __imp__sub_82C40FA8(c1,base);
   const uint32_t mgr=REX_LOAD_U32(0x833DFA84u);
   if(mgr<0x40000000u||mgr>0xFFFFFE00u){
    REXLOG_WARN("[ufc-fight-intro-guard] sub_82B38778 step={} skipped null audio_mgr=0x{:08X}",i,mgr);
    return;
   }
   PPCContext c2=ctx;
   c2.r3.u64=REX_LOAD_U32(mgr+72u);
   c2.r4.u64=kIds[i];
   c2.r5.u64=0;
   __imp__sub_827D7440(c2,base);
  }
  return;
 }
 __imp__sub_82B38778(ctx,base);
}
REX_HOOK_RAW(sub_82C40FA8){
 if(REXCVAR_GET(ufc_fight_intro_null_guard)&&(ctx.r3.u32<0x40000000u||ctx.r3.u32>0xFFFFFE00u)){
  REXLOG_WARN("[ufc-fight-intro-guard] sub_82C40FA8 skipped invalid ptr r3=0x{:08X} lr=0x{:08X}",ctx.r3.u32,uint32_t(ctx.lr));
  return;
 }
 __imp__sub_82C40FA8(ctx,base);
}
