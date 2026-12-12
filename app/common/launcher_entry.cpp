#include "ufc_session.h"
#include "ufc_iso.h"
#include "ufc_shader_seed.h"
#include <iostream>
#ifdef _WIN32
#include <shellapi.h>
#else
#include <signal.h>
#include <cerrno>
#include <sys/wait.h>
#include <unistd.h>
#endif
namespace {
// The shaders' first compilation (--play): a small window with the progress, so the player does not think the game
// failed to start. Native: D129's progress file; Legacy: the pipelines the game logged against the stored total.
std::string ShaderProgress(const ufc::fs::path& game,bool native,int language){
 int done=0,total=0;std::string state;
 if(native)ufc::NativePrecompileProgress(game,done,total,state);
 else{
  std::error_code e;const auto size=ufc::fs::file_size(ufc::ShaderStorageDir(game)/(std::string(ufc::kShaderTitle)+".fbo.vk.xpso"),e);
  total=!e&&size>12?int((size-12)/ufc::kPipelineRecord):0;
  const auto log=ufc::ReadText(ufc::PrecompileLog(game));
  for(size_t at=log.find("Creating graphics pipeline state");at!=std::string::npos;at=log.find("Creating graphics pipeline state",at+1))++done;
  done=std::min(done,total);
 }
 static const char* head[]={"Compilando os shaders para a sua placa (só na primeira vez)","Compiling the shaders for your GPU (first time only)","Compilando los shaders para tu tarjeta (solo la primera vez)"};
 static const char* of[]={"de","of","de"};
 std::string text=head[std::clamp(language,0,2)];
 if(total>0)text+=": "+std::to_string(done)+" "+of[std::clamp(language,0,2)]+" "+std::to_string(total)+" ("+std::to_string(done*100/total)+"%)";else text+="...";
 return text;
}
void CompileShadersFirst(ufc::Session& session,const ufc::fs::path& bundle,const ufc::Installation& installation,ufc::Settings& settings){
 const bool native=settings.renderer==1;
 if(!ufc::ShadersPending(bundle,installation.game,native))return;
#ifndef _WIN32
 // Linux --play (Steam Game Mode shows one window and no terminal): the launcher compiles them with its progress on
 // screen and closes (UFC_SHADERS_THEN_EXIT). If it could not, the hidden run below still does it.
 if(const auto exe=ufc::GameBinary(bundle);ufc::fs::is_regular_file(exe)){
  const pid_t child=fork();
  if(child==0){
   setenv("UFC_SHADERS_THEN_EXIT","1",1);
   if(chdir(bundle.c_str())!=0)_exit(127);
   const auto path=ufc::U8(exe);
   execl(path.c_str(),path.c_str(),"--gpu_plugin=xenos","--ufc_configurator=true","--fullscreen=false","--window_width=1200","--window_height=750","--log_level=off","--log_file=/dev/null",nullptr);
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
  HFONT font=CreateFontW(-18,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
  const int width=620,height=90;
  HWND window=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW,L"STATIC",L"UFC3MONS",WS_POPUP|WS_BORDER|WS_VISIBLE|SS_CENTER|SS_CENTERIMAGE,
                              (GetSystemMetrics(SM_CXSCREEN)-width)/2,(GetSystemMetrics(SM_CYSCREEN)-height)/2,width,height,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
  if(window&&font)SendMessageW(window,WM_SETFONT,WPARAM(font),TRUE);
  std::wstring last;
  while(session.Running()){
   const auto text=ufc::Wide(ShaderProgress(installation.game,native,settings.ui_language));
   if(window&&text!=last){SetWindowTextW(window,text.c_str());last=text;}
   MSG message;while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){TranslateMessage(&message);DispatchMessageW(&message);}
   Sleep(100);
  }
  if(window)DestroyWindow(window);
  if(font)DeleteObject(font);
#else
  std::string last;
  while(session.Running()){const auto text=ShaderProgress(installation.game,native,settings.ui_language);if(text!=last){std::cout<<text<<std::endl;last=text;}std::this_thread::sleep_for(std::chrono::milliseconds(250));}
#endif
  session.Wait();
 }catch(const std::exception&){}
 ufc::MarkShadersDone(bundle,installation.game,native);
}
int Run(const std::vector<std::string>& options,const ufc::fs::path& root){
 auto bundle=root/"data";bool play=false,configure=false;ufc::fs::path explicit_game;
#ifdef _WIN32
 play=true;
#endif
 for(size_t i=0;i<options.size();++i){const auto& a=options[i];if(a=="--play")play=true;else if(a=="--disable-avx2"){/* hidden diagnostic (AVX2.md): runs the compatibility build instead of the AVX2 one, for this run only */
#ifdef _WIN32
_putenv_s("UFC_DISABLE_AVX2","1");
#else
setenv("UFC_DISABLE_AVX2","1",1);
#endif
}else if(a=="--configure")configure=true;else if(a=="--game"){
 if(i+1==options.size()||options[i+1].empty()||options[i+1].starts_with("--"))throw std::runtime_error("Informe uma pasta, default.xex ou uma ISO apos --game.");
 explicit_game=ufc::Path(options[++i]);
}else if(a=="--help"){std::cout<<"UFC3MONS [--play] [--configure] [--game <PASTA|default.xex|ISO>]\n";return 0;}else throw std::runtime_error("Opcao desconhecida: "+a);}
 auto installation=explicit_game.empty()?ufc::Discover(bundle):ufc::ResolveExplicitGame(explicit_game);
 const bool ready=ufc::Ready(installation);
 if(ready)ufc::Register(installation);
 ufc::Settings settings;settings.Load(ready?installation.game:ufc::fs::path{});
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
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){try{wchar_t filename[32768];GetModuleFileNameW(nullptr,filename,32768);int count=0;auto** args=CommandLineToArgvW(GetCommandLineW(),&count);std::vector<std::string> options;for(int i=1;i<count;++i)options.push_back(ufc::U8(ufc::fs::path(args[i])));LocalFree(args);auto path=ufc::fs::path(filename);if(CompareStringOrdinal(path.filename().c_str(),-1,L"Launcher-Config.exe",-1,TRUE)==CSTR_EQUAL)options.push_back("--configure");return Run(options,path.parent_path());}catch(const std::exception& e){MessageBoxW(nullptr,ufc::Wide(e.what()).c_str(),L"UFC3MONS",MB_OK|MB_ICONERROR);return 1;}}
#else
int main(int argc,char** argv){try{std::vector<std::string> options;for(int i=1;i<argc;++i)options.emplace_back(argv[i]);return Run(options,ufc::fs::canonical("/proc/self/exe").parent_path());}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
#endif
