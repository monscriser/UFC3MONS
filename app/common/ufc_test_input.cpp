#include "ufc3_init.h"
#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/input/input.h>
#include <rex/logging.h>
#include <rex/system/kernel_state.h>
#include <rex/runtime.h>
#include <rex/graphics/graphics_system.h>
#include <rex/ui/presenter.h>
#include <rex/ui/windowed_app_context.h>
#include <cstdio>
#include <iomanip>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#endif
#include <atomic>
#include "ufc_renderdoc_capture.h"
std::atomic<int> shadow_capture_request{0};
void ShadowCaptureTick(){
 static ufc_renderdoc::Capture capture;
 auto result=capture.Tick(shadow_capture_request.exchange(0)!=0);
 if(result==ufc_renderdoc::Result::Started)REXLOG_INFO("[ufc-gpu-capture] begin guest_swap_span=20 active={}",capture.api->IsFrameCapturing());
 else if(result==ufc_renderdoc::Result::Ended||result==ufc_renderdoc::Result::EndFailed)REXLOG_INFO("[ufc-gpu-capture] end success={}",result==ufc_renderdoc::Result::Ended);
 else if(result==ufc_renderdoc::Result::Unavailable)REXLOG_WARN("[ufc-gpu-capture] RenderDoc API unavailable; launch through RenderDoc to capture");
}

#include <chrono>
#include <fstream>
#include <mutex>
#include <sstream>

// Reproducible in-game controller fixture. Does not send any OS keyboard input.
// Disabled unless an explicit test command file is supplied on the command line.
REXCVAR_DEFINE_STRING(ufc_test_input_file, "", "Tests", "Isolated functional test controller file");
REXCVAR_DEFINE_BOOL(ufc_test_input_trace, false, "Tests", "Log each game pad read around test pad commands");
REXCVAR_DEFINE_BOOL(ufc_switch_controller, false, "Input", "Nintendo Switch controller: A (right) confirms and B (below) goes back in menus");
REXCVAR_DEFINE_BOOL(ufc_controller_vibration, true, "Input", "Enable controller vibration (disable to prevent controller input delay)");
REXCVAR_DEFINE_BOOL(ufc_skip_intro, false, "Cheats", "Skip intro videos and land directly on the Press Start screen");
namespace {
std::atomic<bool> g_skip_intro_video_seen{false};
std::atomic<bool> g_skip_intro_titlescreen_seen{false};
}  // namespace
void UfcSkipIntroNoteOpen(const std::string& lower) {
  if (!REXCVAR_GET(ufc_skip_intro)) return;
  if (lower.find("titlescreen.pac") != std::string::npos) {
    if (!g_skip_intro_titlescreen_seen.exchange(true, std::memory_order_relaxed)) {
      REXLOG_INFO("[ufc-skip-intro] titlescreen.pac opened; stopping intro skip");
    }
    return;
  }
  if (!g_skip_intro_titlescreen_seen.load(std::memory_order_relaxed) &&
      (lower.find("logo_mov.bik") != std::string::npos || lower.find("ufc_op.wmv") != std::string::npos)) {
    if (!g_skip_intro_video_seen.exchange(true, std::memory_order_relaxed)) {
      REXLOG_INFO("[ufc-skip-intro] intro video opened ({}); pulsing START until titlescreen", lower);
    }
  }
}
extern "C" void __imp__sub_823C4208(PPCContext&,uint8_t*);
// GitHub #45: allow disabling controller vibration in launcher and F1 menu.
// When disabled, send one zeroed vibration packet to stop any active rumble and then return ERROR_SUCCESS immediately
// without touching the host controller driver (eliminating rumble-induced input delay).
REX_HOOK_RAW(sub_823C4208){
 static std::atomic<uint8_t> active_mask{0};
 const uint32_t user=ctx.r3.u32;
 if(REXCVAR_GET(ufc_controller_vibration)){
  if(user<4u)active_mask.fetch_or(uint8_t(1u<<user),std::memory_order_relaxed);
  __imp__sub_823C4208(ctx,base);
  return;
 }
 if(user<4u&&(active_mask.fetch_and(uint8_t(~(1u<<user)),std::memory_order_relaxed)&(1u<<user))){
  const uint32_t ptr=ctx.r4.u32;
  if(ptr>=0x40000000u&&ptr<=0xFFFFFFF8u){
   const uint32_t saved=REX_LOAD_U32(ptr);
   REX_STORE_U32(ptr,0u);
   __imp__sub_823C4208(ctx,base);
   REX_STORE_U32(ptr,saved);
   return;
  }
 }
 ctx.r3.u64=0;  // ERROR_SUCCESS
}
extern "C" void __imp__XMsgInProcessCall(PPCContext&,uint8_t*);
extern "C" void __real___imp__XamInputGetState(PPCContext&,uint8_t*);
extern "C" void sub_827D6650(PPCContext&,uint8_t*);
extern "C" void sub_827D66F0(PPCContext&,uint8_t*);
extern "C" void sub_827D68E0(PPCContext&,uint8_t*);
void UfcInputLockedCall(void(*)(PPCContext&,uint8_t*),PPCContext&,uint8_t*,const char*);  // ufc_r8_fixes.cpp
bool UfcQuitPanelObservePad(uint16_t buttons);  // ufc_quit_panel.cpp: true = the game must see a released pad
void UfcMenuTest(int seconds,const char* keys);
#include <cstring>
#include "ufc_mouse_stick.h"
namespace rex::input::mnk { bool IsMouseLookActive(); }
// SDL3 is linked through the SDK; its headers are not on this unit's include path. SDL_MouseMotionEvent keeps xrel and
// yrel at bytes 36 and 40 (SDL 3 ABI); SDL_EVENT_MOUSE_MOTION is 0x400.
union SDL_Event;
struct SDL_Window;
extern "C" bool SDL_AddEventWatch(bool (*filter)(void*, SDL_Event*), void* userdata);
extern "C" SDL_Window* SDL_GetKeyboardFocus();
namespace {
std::mutex mouse_motion_mutex;
double mouse_motion_x = 0, mouse_motion_y = 0;
// Runs on the thread that pumps SDL events: adds up the same relative motion the SDK's mouse driver receives.
bool UfcMouseMotionWatch(void*, SDL_Event* event) {
  uint32_t type;
  std::memcpy(&type, event, 4);
  if (type != 0x400 || !rex::input::mnk::IsMouseLookActive() || !SDL_GetKeyboardFocus()) return true;
  float rel[2];
  std::memcpy(rel, reinterpret_cast<const uint8_t*>(event) + 36, sizeof(rel));
  std::lock_guard lock(mouse_motion_mutex);
  mouse_motion_x += rel[0];
  mouse_motion_y += rel[1];
  return true;
}
}  // namespace
#include "ufc_switch_pad.h"
bool UfcNativeRequestCapture(const char* path, uint32_t count);  // ufc_native_hooks.cpp (false without Native)
namespace {
inline uint32_t UfcReadBe32(const uint8_t* base, uint32_t addr) {
  if (addr < 0x80000000u || addr > 0xEFFFFFFCu) return 0;
  uint32_t v = 0;
  std::memcpy(&v, base + addr, 4);
  return __builtin_bswap32(v);
}

// Reborn's R3 ("Skip Music") detour at 0x827B0F00 -> sub_8325E200 could not be jumped back to mid-function
// by static recompilation, so pressing R3 in menus never triggered the Wwise track skip.
// Reproduce the exact rising-edge check + Wwise skip calls safely inside XamInputGetState on the guest thread.
void UfcHandleR3SkipMusic(PPCContext& ctx, uint8_t* base, uint32_t user, uint16_t buttons) {
  if (user >= 4 || !base) return;
  static uint16_t prev_r3[4] = {};
  static uint32_t cooldown[4] = {};
  const uint16_t cur = buttons & 0x0080u;  // X_INPUT_GAMEPAD_RIGHT_THUMB (R3)
  const uint16_t prev = prev_r3[user];
  prev_r3[user] = cur;
  if (cooldown[user] > 0) {
    --cooldown[user];
    return;
  }
  if (!cur || prev) return;
  const uint32_t busy = UfcReadBe32(base, 0x83574A08u);
  const uint32_t ui_mgr = UfcReadBe32(base, 0x834458F8u);
  const uint32_t ui_sub = ui_mgr ? UfcReadBe32(base, ui_mgr + 16u) : 0;
  const uint32_t ui_top = ui_sub ? UfcReadBe32(base, ui_sub) : 0;
  const uint32_t audio_mgr = UfcReadBe32(base, 0x833DFA84u);
  const uint32_t audio_obj = audio_mgr ? UfcReadBe32(base, audio_mgr + 72u) : 0;
  if (busy || !ui_top || !audio_obj) {
    REXLOG_INFO("[ufc-music-skip] R3 user={} ignored busy={:#x} ui={:#010x} obj={:#010x}", user, busy, ui_top, audio_obj);
    return;
  }

  // 1.15.1: the menu music is not one event. sub_82B31BE8 (same in Reborn and Original) plays the music of each
  // game mode from a table of 28 Wwise events (built on its stack at 0x82B31C98..); the Career menus use the modes
  // 9-12 (event 0x24DF3138 with a switch per gym), which the Reborn's own R3 code (sub_8325E200) never tried: it
  // only knew the main menu (0x600CC396) and PRIDE (0x84CEEE2B). Skip whichever of them is playing now.
  static constexpr uint32_t kMusic[] = {
      0x600CC396u, 0x84CEEE2Bu, 0x24DF3138u, 0xEB2F5A01u, 0x9B439284u, 0x138E8FB3u, 0xA6E90F60u, 0x0DB192B4u,
      0x1BFEA6D6u, 0x9F300389u, 0x9741D351u, 0xD51F3A76u, 0x52704664u, 0x08DF567Au, 0x09AB37A8u, 0x29F6DAB7u,
      0x9838D0A6u, 0xB259FCF0u, 0xF9807364u, 0x9757E022u, 0x0841AF33u, 0x957B5E95u, 0x65693C4Bu, 0x7BAE2EF8u,
      0xE7357D8Cu, 0xE40A12CCu};
  uint32_t ev = 0;
  PPCContext c = ctx;
  for (const uint32_t candidate : kMusic) {
    c = ctx;
    c.r3.u64 = candidate;
    sub_827D6650(c, base);  // non-zero while the event plays
    if (c.r3.u32 != 0) {
      ev = candidate;
      break;
    }
  }
  if (!ev) {
    REXLOG_INFO("[ufc-music-skip] R3 user={} no menu music playing", user);
    return;
  }
  cooldown[user] = 30;
  c = ctx;
  c.r3.u64 = audio_obj;
  c.r4.u64 = ev;
  sub_827D66F0(c, base);
  c = ctx;
  c.r3.u64 = audio_obj;
  c.r4.u64 = ev;
  c.r5.u64 = 3;
  sub_827D68E0(c, base);
  REXLOG_INFO("[ufc-music-skip] R3 user={} event={:#010x} obj={:#010x} result={}", user, ev, audio_obj, c.r3.u32);
}
}  // namespace

extern "C" void __wrap___imp__XamInputGetState(PPCContext& ctx,uint8_t* base) {
 const auto user=ctx.r3.u32,flags=ctx.r4.u32,ptr=ctx.r5.u32;
 // Same lock as the other XamInput calls. 1.10 to 1.13 read the pad without it: heap corruption (0xC0000374, #36-#39).
 UfcInputLockedCall(__real___imp__XamInputGetState,ctx,base,"GetState");
 if(user<4&&ptr&&ctx.r3.u32==0){uint16_t pad;std::memcpy(&pad,base+ptr+4,2);pad=__builtin_bswap16(ufc::SwitchButtons(__builtin_bswap16(pad),user));std::memcpy(base+ptr+4,&pad,2);}
 bool quit_suppressed=false;
 if(user==0&&ptr&&ctx.r3.u32==0){uint16_t pad;std::memcpy(&pad,base+ptr+4,2);if(UfcQuitPanelObservePad(__builtin_bswap16(pad))){std::memset(base+ptr+4,0,12);quit_suppressed=true;}}  // Ally: quit panel input
 if(user<4&&ptr&&ctx.r3.u32==0&&!quit_suppressed){uint16_t pad;std::memcpy(&pad,base+ptr+4,2);UfcHandleR3SkipMusic(ctx,base,user,__builtin_bswap16(pad));}
 static const bool mouse=rex::cvar::GetFlagByName("mnk_mouse")=="true";
 if(mouse&&user==0&&ptr&&ctx.r3.u32==0){
  static std::mutex stick_mutex;std::lock_guard stick_lock(stick_mutex);static ufc::MouseStick stick;
  uint16_t raw[2];std::memcpy(raw,base+ptr+12,4);
  auto x=int16_t(__builtin_bswap16(raw[0])),y=int16_t(__builtin_bswap16(raw[1]));
  static const bool watching=SDL_AddEventWatch(UfcMouseMotionWatch,nullptr);
  double dx=0,dy=0;
  if(watching){std::lock_guard motion_lock(mouse_motion_mutex);dx=mouse_motion_x;dy=mouse_motion_y;mouse_motion_x=mouse_motion_y=0;}
  stick.Apply(x,y,dx,dy,std::atof(rex::cvar::GetFlagByName("mnk_sensitivity").c_str()),std::chrono::steady_clock::now());
  raw[0]=__builtin_bswap16(uint16_t(x));raw[1]=__builtin_bswap16(uint16_t(y));std::memcpy(base+ptr+12,raw,4);
 }
 if(REXCVAR_GET(ufc_skip_intro)&&user==0&&ptr&&!quit_suppressed&&((flags&0xff)==0||(flags&1)!=0)&&
    g_skip_intro_video_seen.load(std::memory_order_relaxed)&&!g_skip_intro_titlescreen_seen.load(std::memory_order_relaxed)){
  using Clock=std::chrono::steady_clock;
  static const auto t0=Clock::now();
  static uint32_t skip_pkt=100;
  static bool prev_pressed=false;
  const auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-t0).count();
  const bool pressed=((ms/120)%2)==0;
  if(pressed!=prev_pressed){prev_pressed=pressed;++skip_pkt;}
  rex::input::X_INPUT_STATE state{};
  state.packet_number=skip_pkt;
  state.gamepad.buttons=pressed?0x0010u:0u;  // XINPUT_GAMEPAD_START
  std::memcpy(base+ptr,&state,sizeof(state));
  ctx.r3.u64=0;
  return;
 }
 static const auto file=REXCVAR_GET(ufc_test_input_file);
 if(file.empty()||user!=0||!ptr||((flags&0xff)&&(flags&1)==0))return;
 static std::mutex mutex;std::lock_guard lock(mutex);
 using Clock=std::chrono::steady_clock;
 static auto check=Clock::now(),until=Clock::now();
 static uint64_t serial=0;static uint32_t packet=0;static uint16_t buttons=0;static int16_t lx=0,ly=0;
 static uint8_t left_trigger=0,right_trigger=0;
 auto now=Clock::now();
 if(now>=check){check=now+std::chrono::milliseconds(50);std::ifstream in(file);uint64_t next=0;std::string command;
  if(in>>next>>command;in&&next>serial){
   if(command=="pad"||command=="pad_triggers"){
    unsigned mask=0,hold=0,left=0,right=0;int x=0,y=0;
    in>>mask>>x>>y>>hold;
    if(command=="pad_triggers")in>>left>>right;
    if(in&&mask<=65535&&hold<=3000&&x>=-32768&&x<=32767&&y>=-32768&&y<=32767&&left<=255&&right<=255){
     serial=next;buttons=uint16_t(mask);lx=int16_t(x);ly=int16_t(y);left_trigger=uint8_t(left);right_trigger=uint8_t(right);
     until=now+std::chrono::milliseconds(hold);++packet;
     REXLOG_INFO("[ufc-test-input] sequence={} buttons={} lx={} ly={} hold={} lt={} rt={}",serial,mask,x,y,hold,left,right);
    }
   }else if(command=="capture"){std::string path;if(in>>std::quoted(path);in){
    serial=next;rex::ui::RawImage image;
    auto* presenter=REX_KERNEL_STATE()->emulator()->graphics_system()->presenter();
    if(presenter&&presenter->CaptureGuestOutput(image)){
     std::ofstream out(path,std::ios::binary);out<<"P6\n"<<image.width<<' '<<image.height<<"\n255\n";
     for(uint32_t y=0;y<image.height;++y)for(uint32_t x=0;x<image.width;++x)out.write(reinterpret_cast<const char*>(image.data.data()+y*image.stride+x*4),3);
     REXLOG_INFO("[ufc-test-input] captured {} {}x{}",path,image.width,image.height);
    }else if(UfcNativeRequestCapture(path.c_str(),1))REXLOG_INFO("[ufc-test-input] capture requested from Native {}",path);
    else REXLOG_WARN("[ufc-test-input] capture unavailable");
   }}else if(command=="capture_seq"){std::string path;unsigned count=0;if(in>>std::quoted(path)>>count;in&&count>0&&count<=600){
    serial=next;
    if(UfcNativeRequestCapture(path.c_str(),count))REXLOG_INFO("[ufc-test-input] capture_seq requested from Native {} x{}",path,count);
    else{
     // Legacy: the SDK presenter's guest output, on a thread of its own (synchronous captures on the game's thread
     // stalled the game for the whole sequence).
     std::string stem=path.size()>4&&path.ends_with(".ppm")?path.substr(0,path.size()-4):path;
     std::thread([stem,count]{
      auto* presenter=REX_KERNEL_STATE()->emulator()->graphics_system()->presenter();unsigned done=0;
      for(unsigned i=0;presenter&&i<count;++i){rex::ui::RawImage image;if(!presenter->CaptureGuestOutput(image))continue;
       char name[32];std::snprintf(name,sizeof(name),"-%03u.ppm",i);std::ofstream out(stem+name,std::ios::binary);
       out<<"P6\n"<<image.width<<' '<<image.height<<"\n255\n";
       for(uint32_t y=0;y<image.height;++y)for(uint32_t x=0;x<image.width;++x)out.write(reinterpret_cast<const char*>(image.data.data()+y*image.stride+x*4),3);
       ++done;}
      REXLOG_INFO("[ufc-test-input] capture_seq done {} of {} frames",done,count);}).detach();
     REXLOG_INFO("[ufc-test-input] capture_seq from the presenter {} x{}",path,count);}
   }}else if(command=="dump_guest"){std::string hex,path;unsigned bytes=0;if(in>>hex>>bytes>>std::quoted(path);in&&bytes>0&&bytes<=(64u<<20)){
    // 1.10 diagnostic: raw guest memory (CPU virtual address, hex) to a file, e.g. a resolve target under Legacy.
    serial=next;uint32_t addr=uint32_t(std::stoul(hex,nullptr,16));std::ofstream out(path,std::ios::binary);
    out.write(reinterpret_cast<const char*>(base+addr),std::streamsize(bytes));
    REXLOG_INFO("[ufc-test-input] dump_guest {:08X} {} bytes -> {}",addr,bytes,path);
   }}else if(command=="menu"){int seconds=0;static uint64_t shown=0;if(in>>seconds&&seconds>0&&next!=shown){shown=next;std::string tab;
#ifdef _WIN32
   if(in>>tab)_putenv_s("UFC_TEST_MENU_TAB",tab.c_str());
#else
   if(in>>tab)setenv("UFC_TEST_MENU_TAB",tab.c_str(),1);
#endif
   std::string keys;in>>keys;UfcMenuTest(seconds,keys.c_str());REXLOG_INFO("[ufc-test-input] menu for {} s",seconds);}
   }else if(command=="trophy"){uint32_t id=0;if(in>>id){serial=next;REXLOG_INFO("[ufc-test-input] trophy notice {}: {}",id,REX_KERNEL_STATE()->achievements().ShowAchievementNotification(id));}
   }else if(command=="unlock"){uint32_t id=0;if(in>>id){serial=next;  // 1.16.4 (#72): unlock through the message the game sends
    const uint32_t scratch=(ctx.r1.u32-0x800u)&~15u;
    REX_STORE_U32(scratch,1);REX_STORE_U32(scratch+4,scratch+16);REX_STORE_U32(scratch+16,0);REX_STORE_U32(scratch+20,id);
    PPCContext c=ctx;c.r1.u64=scratch-0x200u;c.r3.u64=0xFB;c.r4.u64=0x000B0008;c.r5.u64=scratch;c.r6.u64=8;__imp__XMsgInProcessCall(c,base);
    REXLOG_INFO("[ufc-test-input] unlock {} result={:08X}",id,c.r3.u32);}
   }else if(command=="gpu_capture"){serial=next;shadow_capture_request.store(1);REXLOG_INFO("[ufc-gpu-capture] requested sequence={}",serial);
   }else if(command=="invalidate_gpu"){serial=next;static_cast<rex::graphics::GraphicsSystem*>(REX_KERNEL_STATE()->emulator()->graphics_system())->InvalidateGpuMemory();REXLOG_INFO("[ufc-test-input] GPU memory invalidation requested");
   }else if(command=="nullcall"){serial=next;  // 1.15.1 (#43): a call through a null pointer on this game thread
    PPCContext c=ctx;c.last_indirect_target=0;c.r3.u64=0x1234;rex::runtime::ResolveIndirectFunction(0)(c,base);
    REXLOG_INFO("[ufc-test-input] nullcall survived r3={:08X}",c.r3.u32);
   }else if(command=="quit"){serial=next;REX_KERNEL_STATE()->emulator()->app_context()->RequestDeferredQuit();
   }else if(command=="set"){std::string key,value;if(in>>key>>value;key=="native_x_renderer_frame_log_request"||key=="native_x_renderer_dump_after_ps"||key=="native_x_renderer_skip_ps"||key=="native_x_renderer_depth_pull"||key=="native_x_renderer_shorts_normal_map"||key=="ufc_shadow_receiver_positive"||key=="ufc_shadow_gpu_trace"||key=="ufc_shadow_gpu_trace_path"||key=="execute_unclipped_draw_vs_on_cpu"||key=="ufc_shadow_flip_receiver_y"||key=="ufc_shadow_precise"||key=="ufc_fps_limit"||key=="async_shader_compilation"||key=="clear_memory_page_state"||key=="depth_float24_convert_in_pixel_shader"||key=="depth_float24_round"||key=="readback_resolve"||key=="ht_direct_resolve"||key=="ht_direct_resolve_verify"||key=="ht_direct_resolve_verify_break"||key=="ht_float_constant_runs"||key=="ht_float_constant_runs_verify"||key=="ht_float_constant_runs_verify_break"||key=="ufc_spin_sleep_us"||key=="ufc_spin_backoff"||key=="ufc_cp_fast_registers"||key=="ufc_cp_verify"||key=="ufc_cp_verify_break"){serial=next;rex::cvar::SetFlagByName(key,value);REXLOG_INFO("[ufc-test-input] {}={}",key,value);}
   }else if(command=="readback"){std::string mode;if(in>>mode;mode=="none"||mode=="full"){
    serial=next;rex::cvar::SetFlagByName("readback_resolve",mode);REXLOG_INFO("[ufc-test-input] readback_resolve={}",mode);
   }}
  }
 }
 if(now>=until&&(buttons||lx||ly||left_trigger||right_trigger)){
  buttons=0;lx=ly=0;left_trigger=right_trigger=0;++packet;
 }
 // 1.11 diagnostic (test mode only): every game read of the pad until 1.5 s after a pad command, with the guest
 // caller, so a press that no read saw can be told apart from a press the game read and ignored.
 if(REXCVAR_GET(ufc_test_input_trace)&&now<until+std::chrono::milliseconds(1350)){
  static auto origin=Clock::now();
  REXLOG_INFO("[ufc-input-trace] t={} serial={} caller={:08X} flags={:X} buttons={} packet={}",
   std::chrono::duration_cast<std::chrono::milliseconds>(now-origin).count(),serial,uint32_t(ctx.lr),flags,buttons,packet);
 }
 rex::input::X_INPUT_STATE state{};state.packet_number=packet;state.gamepad.buttons=buttons;state.gamepad.thumb_lx=lx;state.gamepad.thumb_ly=ly;
 state.gamepad.left_trigger=left_trigger;state.gamepad.right_trigger=right_trigger;
 std::memcpy(base+ptr,&state,sizeof(state));ctx.r3.u64=0;
 if(!quit_suppressed)UfcHandleR3SkipMusic(ctx,base,0,buttons);
}
