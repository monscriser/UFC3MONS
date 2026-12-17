#include "ufc_session.h"
#include "ufc_iso.h"
#include "ufc_shader_seed.h"
#include <cstdio>
#include <iomanip>
#include <iostream>
#include <sstream>
#ifdef _WIN32
#include <shellapi.h>
#else
#include <signal.h>
#include <cerrno>
#include <sys/wait.h>
#include <unistd.h>
#endif
namespace {
// Write a single UTF-8 line to stdout (works even for SUBSYSTEM:WINDOWS apps when stdout is a pipe, e.g. RecompLauncher).
void WriteStdoutLine(const std::string& line) {
 const std::string out = line + "\n";
#ifdef _WIN32
 HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
 if (h && h != INVALID_HANDLE_VALUE) {
  DWORD written = 0;
  WriteFile(h, out.data(), DWORD(out.size()), &written, nullptr);
  FlushFileBuffers(h);
 }
#else
 std::fwrite(out.data(), 1, out.size(), stdout);
 std::fflush(stdout);
#endif
}
void EmitProgress(double fraction, const std::string& text) {
 const double clamped = std::clamp(fraction, 0.0, 1.0);
 std::ostringstream oss;
 oss << "progress " << std::fixed << std::setprecision(3) << clamped << ' ' << text;
 WriteStdoutLine(oss.str());
}
void EmitWrongInput(const std::string& id, const std::string& reason) {
 WriteStdoutLine("wrong-input " + id + " " + reason);
}
// The shaders' first compilation (--play): a small window with the progress, so the player does not think the game
// failed to start. Native: D129's progress file; Legacy: the pipelines the game logged against the stored total.
struct ShaderProgressInfo {
 int done = 0;
 int total = 0;
 std::string title;
 std::string detail;
};
ShaderProgressInfo ShaderProgress(const ufc::fs::path& game,bool native,int language){
 ShaderProgressInfo info;
 std::string state;
 if(native)ufc::NativePrecompileProgress(game,info.done,info.total,state);
 else{
  std::error_code e;const auto size=ufc::fs::file_size(ufc::ShaderStorageDir(game)/(std::string(ufc::kShaderTitle)+".fbo.vk.xpso"),e);
  info.total=!e&&size>12?int((size-12)/ufc::kPipelineRecord):0;
  const auto log=ufc::ReadText(ufc::PrecompileLog(game));
  for(size_t at=log.find("Creating graphics pipeline state");at!=std::string::npos;at=log.find("Creating graphics pipeline state",at+1))++info.done;
  info.done=std::min(info.done,info.total);
 }
 const int lang=std::clamp(language,0,2);
 static const char* head[]={"Compilando os shaders para a sua placa (só na primeira vez)","Compiling the shaders for your GPU (first time only)","Compilando los shaders para tu tarjeta (solo la primera vez)"};
 static const char* of[]={"de","of","de"};
 info.title=head[lang];
 if(info.total>0)info.detail=std::to_string(info.done)+" "+of[lang]+" "+std::to_string(info.total)+" ("+std::to_string(info.done*100/info.total)+"%)";
 else info.detail="...";
 return info;
}
#ifdef _WIN32
struct ShaderWindowState {
 std::wstring subtitle;
 std::wstring detail;
 int done = 0;
 int total = 0;
 int tick = 0;
};
LRESULT CALLBACK ShaderWindowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
 if (msg == WM_ERASEBKGND) return 1;
 if (msg == WM_PAINT) {
  auto* st = reinterpret_cast<ShaderWindowState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  PAINTSTRUCT ps{};
  HDC hdc = BeginPaint(hwnd, &ps);
  RECT rc{};
  GetClientRect(hwnd, &rc);
  const int w = rc.right - rc.left, h = rc.bottom - rc.top;
  HDC mem = CreateCompatibleDC(hdc);
  HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
  HGDIOBJ old_bmp = SelectObject(mem, bmp);

  // UFC3MONS dark theme: #0E1014 bg, #13161A card, #2E333D border, #E22334 UFC red accent.
  HBRUSH bg = CreateSolidBrush(RGB(19, 22, 26));
  FillRect(mem, &rc, bg);
  DeleteObject(bg);

  RECT border_rc = rc;
  HBRUSH border = CreateSolidBrush(RGB(46, 51, 61));
  FrameRect(mem, &border_rc, border);
  DeleteObject(border);

  RECT accent{1, 1, w - 1, 5};
  HBRUSH red = CreateSolidBrush(RGB(226, 35, 52));
  FillRect(mem, &accent, red);

  SetBkMode(mem, TRANSPARENT);
  HFONT title_font = CreateFontW(-22, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
  HFONT body_font = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
  HFONT detail_font = CreateFontW(-14, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");

  HGDIOBJ old_font = SelectObject(mem, title_font);
  SetTextColor(mem, RGB(245, 245, 247));
  RECT title_rc{28, 22, w - 28, 52};
  DrawTextW(mem, L"UFC3MONS", -1, &title_rc, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

  SelectObject(mem, body_font);
  SetTextColor(mem, RGB(196, 202, 214));
  RECT sub_rc{28, 56, w - 28, 82};
  if (st) DrawTextW(mem, st->subtitle.c_str(), -1, &sub_rc, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);

  // Progress bar track
  RECT track{28, 96, w - 28, 114};
  HBRUSH track_br = CreateSolidBrush(RGB(28, 32, 42));
  FillRect(mem, &track, track_br);
  DeleteObject(track_br);

  const int track_w = track.right - track.left;
  if (st && st->total > 0) {
   const int fill_w = std::clamp(int(int64_t(track_w) * st->done / st->total), 0, track_w);
   RECT fill{track.left, track.top, track.left + fill_w, track.bottom};
   FillRect(mem, &fill, red);
  } else if (st) {
   const int seg = track_w / 4;
   const int pos = (st->tick * 12) % (track_w + seg) - seg;
   RECT fill{std::max(track.left, track.left + pos), track.top, std::min(track.right, track.left + pos + seg), track.bottom};
   if (fill.right > fill.left) FillRect(mem, &fill, red);
  }
  DeleteObject(red);

  SelectObject(mem, detail_font);
  SetTextColor(mem, RGB(154, 163, 178));
  RECT det_rc{28, 122, w - 28, 148};
  if (st) DrawTextW(mem, st->detail.c_str(), -1, &det_rc, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);

  SelectObject(mem, old_font);
  DeleteObject(title_font);
  DeleteObject(body_font);
  DeleteObject(detail_font);

  BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
  SelectObject(mem, old_bmp);
  DeleteObject(bmp);
  DeleteDC(mem);
  EndPaint(hwnd, &ps);
  return 0;
 }
 return DefWindowProcW(hwnd, msg, wp, lp);
}
#endif
void CompileShadersFirst(ufc::Session& session,const ufc::fs::path& bundle,const ufc::Installation& installation,ufc::Settings& settings){
 const bool native=settings.renderer==1;
 if(!ufc::ShadersPending(bundle,installation.game,native))return;
#ifndef _WIN32
 // Linux --play (Steam Game Mode shows one window and no terminal): compact progress-only window with the game theme,
 // then closes (UFC_SHADERS_THEN_EXIT). If it could not, the hidden run below still does it.
 if(const auto exe=ufc::GameBinary(bundle);ufc::fs::is_regular_file(exe)){
  const pid_t child=fork();
  if(child==0){
   setenv("UFC_SHADERS_THEN_EXIT","1",1);
   if(chdir(bundle.c_str())!=0)_exit(127);
   const auto path=ufc::U8(exe);
   execl(path.c_str(),path.c_str(),"--gpu_plugin=xenos","--ufc_configurator=true","--fullscreen=false","--window_width=640","--window_height=190","--log_level=off","--log_file=/dev/null",nullptr);
   _exit(127);
  }
  if(child>0){int status=0;while(waitpid(child,&status,0)<0&&errno==EINTR){}}
  if(!ufc::ShadersPending(bundle,installation.game,native))return;
 }
#endif
 try{
  if(!native)ufc::MergeShaderSeed(bundle,installation.game);
  session.Start(bundle,installation,settings,true);
#ifdef _WIN32
  WNDCLASSEXW wc{};
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = ShaderWindowProc;
  wc.hInstance = GetModuleHandleW(nullptr);
  wc.lpszClassName = L"UFC3MONS_ShaderProgress";
  wc.hCursor = LoadCursorW(nullptr, IDC_WAIT);
  RegisterClassExW(&wc);
  const int width = 640, height = 166;
  ShaderWindowState state{};
  HWND window = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, wc.lpszClassName, L"UFC3MONS", WS_POPUP | WS_VISIBLE,
                                (GetSystemMetrics(SM_CXSCREEN) - width) / 2, (GetSystemMetrics(SM_CYSCREEN) - height) / 2,
                                width, height, nullptr, nullptr, wc.hInstance, nullptr);
  if (window) SetWindowLongPtrW(window, GWLP_USERDATA, LONG_PTR(&state));
  while(session.Running()){
   const auto info = ShaderProgress(installation.game, native, settings.ui_language);
   state.subtitle = ufc::Wide(info.title);
   state.detail = ufc::Wide(info.detail);
   state.done = info.done;
   state.total = info.total;
   ++state.tick;
   if (window) InvalidateRect(window, nullptr, FALSE);
   MSG message;while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){TranslateMessage(&message);DispatchMessageW(&message);}
   Sleep(80);
  }
  if(window)DestroyWindow(window);
  UnregisterClassW(wc.lpszClassName, wc.hInstance);
#else
  std::string last;
  while(session.Running()){const auto info=ShaderProgress(installation.game,native,settings.ui_language);const auto text=info.title+": "+info.detail;if(text!=last){std::cout<<text<<std::endl;last=text;}std::this_thread::sleep_for(std::chrono::milliseconds(250));}
#endif
  session.Wait();
 }catch(const std::exception&){}
 ufc::MarkShadersDone(bundle,installation.game,native);
}
void RunAutoMigration(const ufc::fs::path& bundle,const ufc::Installation& installation,const ufc::Settings& settings,bool headless=false){
 if(!ufc::Ready(installation))return;
 const int lang=std::clamp(settings.ui_language,0,2);
 static const char* titles[]={"Migrando backups e texturas HD para a pasta do jogo...",
                              "Moving save backups and HD textures to the game folder...",
                              "Moviendo respaldos y texturas HD a la carpeta del juego..."};
#ifdef _WIN32
 HWND window=nullptr;
 WNDCLASSEXW wc{};
 ShaderWindowState state{};
 const auto started=std::chrono::steady_clock::now();
 auto ensure_window=[&]{
  if(headless||window)return;
  if(std::chrono::steady_clock::now()-started<std::chrono::milliseconds(350))return;
  wc.cbSize=sizeof(wc);
  wc.lpfnWndProc=ShaderWindowProc;
  wc.hInstance=GetModuleHandleW(nullptr);
  wc.lpszClassName=L"UFC3MONS_MigrationProgress";
  wc.hCursor=LoadCursorW(nullptr,IDC_WAIT);
  RegisterClassExW(&wc);
  const int width=640,height=166;
  window=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW,wc.lpszClassName,L"UFC3MONS",WS_POPUP|WS_VISIBLE,
                         (GetSystemMetrics(SM_CXSCREEN)-width)/2,(GetSystemMetrics(SM_CYSCREEN)-height)/2,
                         width,height,nullptr,nullptr,wc.hInstance,nullptr);
  if(window)SetWindowLongPtrW(window,GWLP_USERDATA,LONG_PTR(&state));
 };
 ufc::hd_textures::ProgressHook()=[&](size_t done,size_t total,const std::string& detail){
  ensure_window();
  state.subtitle=ufc::Wide(titles[lang]);
  state.detail=ufc::Wide(std::to_string(done)+" / "+std::to_string(total)+" ("+detail+")");
  state.done=int(done);
  state.total=int(total);
  ++state.tick;
  if(window){
   InvalidateRect(window,nullptr,FALSE);
   MSG message;while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){TranslateMessage(&message);DispatchMessageW(&message);}
  }
 };
#else
 ufc::hd_textures::ProgressHook()=[&](size_t done,size_t total,const std::string&){
  if(headless)EmitProgress(0.18+0.12*(total?double(done)/double(total):1.0),"Migrating HD textures ("+std::to_string(done)+"/"+std::to_string(total)+")...");
 };
#endif
 try{
  (void)ufc::SaveBackupFolder(installation);
  (void)ufc::hd_textures::Folder(bundle);
 }catch(...){}
 ufc::hd_textures::ProgressHook()=nullptr;
#ifdef _WIN32
 if(window){DestroyWindow(window);UnregisterClassW(wc.lpszClassName,wc.hInstance);}
#endif
}
int RunPrepare(const ufc::fs::path& bundle, const ufc::fs::path& explicit_game) {
 EmitProgress(0.05, "Validating UFC Undisputed 3 copy...");
 if (explicit_game.empty()) {
  EmitWrongInput("game", "No game copy was provided. Select your UFC Undisputed 3 ISO or extracted folder.");
  return 2;
 }
 std::error_code ec;
 if (!ufc::fs::exists(explicit_game, ec)) {
  EmitWrongInput("game", "The selected game path does not exist: " + ufc::U8(explicit_game));
  return 2;
 }
 ufc::Installation installation;
 try {
  installation = ufc::ResolveExplicitGame(explicit_game);
 } catch (const std::exception& e) {
  EmitWrongInput("game", std::string("Invalid UFC Undisputed 3 copy: ") + e.what());
  return 2;
 }
 if (!ufc::Ready(installation)) {
  EmitWrongInput("game", "The selected ISO or folder is not a valid UFC Undisputed 3 Original or Reborn copy (default.xex not found or unrecognized).");
  return 2;
 }

 EmitProgress(0.15, "Checking package and configuration...");
 const auto exe = ufc::GameBinary(bundle);
 if (!ufc::fs::is_regular_file(exe, ec)) {
  WriteStdoutLine("UFC3MONS package is incomplete: missing game binary under data/.");
  return 3;
 }

 ufc::Register(installation);
 ufc::Settings settings;
 settings.Load(installation.game);
 RunAutoMigration(bundle, installation, settings, true);
 const bool native = settings.renderer == 1;

 // Idempotency check: skip shader precompilation if already prepared for this copy, renderer and bundle.
 const auto marker_path = ufc::RegistryDirectory() / "config" / "prepared.ok";
 const std::string stamp =
     "edition=" + std::string(installation.iso.empty() ? "folder" : "iso") + "\n" +
     "source=" + ufc::U8(ufc::fs::weakly_canonical(explicit_game, ec)) + "\n" +
     "renderer=" + std::string(native ? "native" : "xenos") + "\n" +
     "shaders_pending=0\n";
 const bool shaders_pending = ufc::ShadersPending(bundle, installation.game, native);
 if (!shaders_pending && ufc::fs::is_regular_file(marker_path, ec) && ufc::ReadText(marker_path) == stamp) {
  EmitProgress(1.0, "Already prepared");
  return 0;
 }

 if (shaders_pending) {
  EmitProgress(0.20, native ? "Precompiling Vulkan Native shaders (first time only)..."
                            : "Precompiling Vulkan Legacy shaders (first time only)...");
  try {
   if (!native) ufc::MergeShaderSeed(bundle, installation.game);
   ufc::Session session;
#ifndef _WIN32
   ufc::InstallSignalForwarding();
#endif
   session.Start(bundle, installation, settings, true);
   int last_done = -1;
   int last_total = -1;
   while (session.Running()) {
    const auto info = ShaderProgress(installation.game, native, 1);
    if (info.done != last_done || info.total != last_total) {
     last_done = info.done;
     last_total = info.total;
     double frac = 0.25;
     std::string label = "Compiling shaders...";
     if (info.total > 0) {
      frac = 0.20 + 0.75 * std::clamp(double(info.done) / double(info.total), 0.0, 1.0);
      label = "Compiling shaders (" + std::to_string(info.done) + " of " + std::to_string(info.total) + ")";
     }
     EmitProgress(frac, label);
    }
#ifdef _WIN32
    Sleep(120);
#else
    std::this_thread::sleep_for(std::chrono::milliseconds(120));
#endif
   }
   session.Wait();
   const int code = session.ExitCode();
   if (code != 0) {
    if (native && code == ufc::NativeInitializationFailed) {
     WriteStdoutLine("Vulkan Native could not initialize on this GPU/driver during shader precompilation. Switch Renderer to Vulkan Legacy in Settings and retry.");
     return code;
    }
    WriteStdoutLine("Shader precompilation finished with exit code " + std::to_string(code) + ".");
    return code;
   }
   ufc::MarkShadersDone(bundle, installation.game, native);
  } catch (const std::exception& e) {
   WriteStdoutLine(std::string("Failed while preparing shaders: ") + e.what());
   return 4;
  }
 }

 EmitProgress(0.98, "Finalizing setup...");
 ufc::AtomicText(marker_path, stamp);
 EmitProgress(1.0, "Ready to play");
 return 0;
}
int Run(const std::vector<std::string>& options,const ufc::fs::path& root){
 ufc::SetInstallRoot(root);
 auto bundle=root/"data";bool play=false,configure=false,prepare=false;ufc::fs::path explicit_game;
#ifdef _WIN32
 play=true;
#endif
 for(size_t i=0;i<options.size();++i){const auto& a=options[i];if(a=="--play")play=true;else if(a=="--prepare"){prepare=true;play=false;}else if(a=="--disable-avx2"){/* hidden diagnostic (AVX2.md): runs the compatibility build instead of the AVX2 one, for this run only */
#ifdef _WIN32
_putenv_s("UFC_DISABLE_AVX2","1");
#else
setenv("UFC_DISABLE_AVX2","1",1);
#endif
}else if(a=="--configure")configure=true;else if(a=="--game"){
 if(i+1==options.size()||options[i+1].empty()||options[i+1].starts_with("--"))throw std::runtime_error("Informe uma pasta, default.xex ou uma ISO apos --game.");
 explicit_game=ufc::Path(options[++i]);
 if(explicit_game.is_relative()){
  std::error_code ec;
  if(!ufc::fs::exists(explicit_game,ec)&&!ufc::InstallRoot().empty()&&ufc::fs::exists(ufc::InstallRoot()/explicit_game,ec)){
   explicit_game=ufc::InstallRoot()/explicit_game;
  }
 }
}else if(a=="--help"){std::cout<<"UFC3MONS [--play] [--configure] [--prepare] [--game <PASTA|default.xex|ISO>]\n";return 0;}else throw std::runtime_error("Opcao desconhecida: "+a);}
 if(prepare)return RunPrepare(bundle,explicit_game);
 auto installation=explicit_game.empty()?ufc::Discover(bundle):ufc::ResolveExplicitGame(explicit_game);
 const bool ready=ufc::Ready(installation);
 if(ready)ufc::Register(installation);
 ufc::Settings settings;settings.Load(ready?installation.game:ufc::fs::path{});
 if(ready)RunAutoMigration(bundle,installation,settings,false);
 const bool recovery=ready&&play&&ufc::GraphicsRecovery::OfferOnDirectPlay(installation.game,settings);
 if(configure||!play||!ready||recovery){
  const auto& configuration=settings;
  auto exe=ufc::GameBinary(bundle);if(!ufc::fs::is_regular_file(exe))throw std::runtime_error("Extraia o pacote completo, incluindo a pasta data.");
#ifdef _WIN32
  auto command=ufc::Quote(exe.wstring())+L" --gpu_plugin=xenos --ufc_configurator=true --fullscreen=false --window_width=1200 --window_height=750";command+=configuration.write_logs?L" --log_level=info":L" --log_file=NUL --log_level=off";STARTUPINFOW startup{};startup.cb=sizeof(startup);PROCESS_INFORMATION process{};
  if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,bundle.c_str(),&startup,&process))throw std::runtime_error("Nao foi possivel abrir o configurador.");CloseHandle(process.hThread);CloseHandle(process.hProcess);return 0;
#else
  auto path=ufc::U8(exe);chdir(bundle.c_str());if(!configuration.write_logs){int sink=open("/dev/null",O_WRONLY);if(sink>=0){dup2(sink,1);dup2(sink,2);close(sink);}}execl(path.c_str(),path.c_str(),"--gpu_plugin=xenos","--ufc_configurator=true","--fullscreen=false","--window_width=1200","--window_height=750",configuration.write_logs?"--log_level=info":"--log_level=off",configuration.write_logs?"--log_file=/dev/null":"--log_file=/dev/null",nullptr);throw std::runtime_error("Nao foi possivel abrir o configurador.");
#endif
 }
 ufc::Session session;
#ifndef _WIN32
 ufc::InstallSignalForwarding();
#endif
 // First game after an install or an update: the shaders compiled once for this GPU (game hidden, progress shown), then the game.
 CompileShadersFirst(session,bundle,installation,settings);
 session.Start(bundle,installation,settings);session.Wait();return session.ExitCode();
}
}
#ifdef _WIN32
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){bool prepare_mode=false;try{wchar_t filename[32768];GetModuleFileNameW(nullptr,filename,32768);int count=0;auto** args=CommandLineToArgvW(GetCommandLineW(),&count);std::vector<std::string> options;for(int i=1;i<count;++i){auto opt=ufc::U8(ufc::fs::path(args[i]));if(opt=="--prepare")prepare_mode=true;options.push_back(std::move(opt));}LocalFree(args);auto path=ufc::fs::path(filename);if(!prepare_mode&&CompareStringOrdinal(path.filename().c_str(),-1,L"Launcher-Config.exe",-1,TRUE)==CSTR_EQUAL)options.push_back("--configure");return Run(options,path.parent_path());}catch(const std::exception& e){if(prepare_mode)WriteStdoutLine(e.what());else MessageBoxW(nullptr,ufc::Wide(e.what()).c_str(),L"UFC3MONS",MB_OK|MB_ICONERROR);return 1;}}
#else
int main(int argc,char** argv){bool prepare_mode=false;try{std::vector<std::string> options;for(int i=1;i<argc;++i){std::string opt(argv[i]);if(opt=="--prepare")prepare_mode=true;options.push_back(std::move(opt));}return Run(options,ufc::fs::canonical("/proc/self/exe").parent_path());}catch(const std::exception& e){if(prepare_mode)WriteStdoutLine(e.what());else std::cerr<<e.what()<<'\n';return 1;}}
#endif
