#include "ufc_launcher_ui.h"
#include "ufc_session.h"
#include "ufc_graphics_options.h"
#include "ufc_diagnostic.h"
#include "ufc_diagnostic_vulkan.h"
#include "ufc_update_launcher.h"
#include "ufc_hd_textures.h"
#include "ufc_achievement_state.h"
#include "ufc_achievement_ui.h"
#include "ufc_launcher_gamepad.h"
#include "ufc_unlock_sound.h"
#include "ufc_launcher_bindings.h"
#include "ufc_iso.h"
#include "ufc_dlc.h"
#include "ufc_error_text.h"
#include <future>
#include "ufc_steam.h"
#include <rex/ui/image_decode.h>
#include <rex/ui/imgui_drawer.h>
#include <SDL3/SDL.h>
#include <imgui.h>
#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <mutex>
#include <cstring>
#include "ufc_preserve.h"
#include "ufc_shader_cleanup.h"
#include "ufc_mods.h"
#include "ufc_save_editor.h"
#include "ufc_save_backup.h"
#include <rex/filesystem.h>
#include <rex/cvar.h>
#include <rex/logging.h>

REXCVAR_DEFINE_BOOL(ufc_trophy_notice,true,"UFC","Show a notice in the game when an achievement is unlocked");
REXCVAR_DEFINE_BOOL(ufc_trophy_sound,true,"UFC","Play a sound in the game when an achievement is unlocked");
REXCVAR_DEFINE_BOOL(ufc_trophy_xbox,false,"UFC","Draw the achievement notice like the Xbox 360's");
void ufc::achievements::PlayUnlockSound(){PlaySound();}

REXCVAR_DEFINE_BOOL(ufc_exclusive_fullscreen, false, "Display",
                    "Fullscreen changes the monitor's resolution instead of covering the desktop");

namespace ufc {
struct FolderResult{std::mutex mutex;std::string chosen;bool finished=false;};
// P14.9 Mods tab: several files can be picked at once.
struct ModPick{std::mutex mutex;std::vector<std::string> files;};
static void ModsSelected(void* pointer,const char* const* files,int){std::unique_ptr<std::shared_ptr<ModPick>> state(static_cast<std::shared_ptr<ModPick>*>(pointer));if(files){std::lock_guard lock((*state)->mutex);for(auto f=files;*f;++f)(*state)->files.push_back(*f);}}
static void Selected(void* pointer,const char* const* files,int){
 std::unique_ptr<std::shared_ptr<FolderResult>> state(static_cast<std::shared_ptr<FolderResult>*>(pointer));
 std::lock_guard lock((*state)->mutex);
 (*state)->chosen=files&&files[0]?files[0]:"";
 (*state)->finished=true;
}
// Called once the game's window is open: exclusive fullscreen, or a window that fits the screen.
void ApplyDisplayMode(int width,int height){
 int count=0;auto** windows=SDL_GetWindows(&count);
 auto* window=windows&&count?windows[0]:nullptr;SDL_free(windows);
 if(!window)return;
 const auto display=SDL_GetDisplayForWindow(window);
 if(SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN){
  if(!REXCVAR_GET(ufc_exclusive_fullscreen))return;
  SDL_DisplayMode mode{};
  const auto* chosen=SDL_GetClosestFullscreenDisplayMode(display,width,height,0,true,&mode)?&mode:SDL_GetDesktopDisplayMode(display);
  if(chosen)SDL_SetWindowFullscreenMode(window,chosen);
  return;
 }
 SDL_Rect screen;int top=0,left=0,bottom=0,right=0;
 if(!SDL_GetDisplayUsableBounds(display,&screen))return;
 SDL_GetWindowBordersSize(window,&top,&left,&bottom,&right);
 const float fit=std::min(float(screen.w-left-right)/width,float(screen.h-top-bottom)/height);
 if(fit>=1)return;
 SDL_SetWindowSize(window,int(width*fit),int(height*fit));
 SDL_SetWindowPosition(window,SDL_WINDOWPOS_CENTERED_DISPLAY(display),SDL_WINDOWPOS_CENTERED_DISPLAY(display));
}
// The screen area a window may use. Rog Ally on Linux (KDE, 10/12/2026): the launcher's tabs were hidden behind
// the taskbar. On Wayland (and some X11 desktops) SDL cannot read the panels' space and reports the whole screen as
// usable, so the window was fitted to 95% of the full height and its bottom went under the panel. When the usable
// area equals the whole screen on Linux, the height a taskbar can take (48 px, or 6%) is kept free at the bottom.
bool UsableArea(SDL_DisplayID display,SDL_Rect& screen){
 if(!SDL_GetDisplayUsableBounds(display,&screen))return false;
#ifndef _WIN32
 SDL_Rect whole;
 if(SDL_GetDisplayBounds(display,&whole)&&whole.w==screen.w&&whole.h==screen.h)
  screen.h-=std::max(48,int(screen.h*.06f));
#endif
 return true;
}
// Opens the launcher at a comfortable share of the screen, never past its usable area.
void FitLauncherWindow(){
 int count=0;auto** windows=SDL_GetWindows(&count);
 auto* window=windows&&count?windows[0]:nullptr;SDL_free(windows);
 if(!window||(SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN))return;
 const auto display=SDL_GetDisplayForWindow(window);
 SDL_Rect screen;int top=0,left=0,bottom=0,right=0;
 if(!UsableArea(display,screen))return;
 SDL_GetWindowBordersSize(window,&top,&left,&bottom,&right);
 const float width=float(screen.w-left-right),height=float(screen.h-top-bottom);
 const float comfortable=std::clamp(std::min(width*.65f/1200,height*.75f/750),1.f,1.35f);
 const float scale=std::min({comfortable,width*.95f/1200,height*.95f/750});
 if(SDL_GetWindowFlags(window)&SDL_WINDOW_MAXIMIZED)SDL_RestoreWindow(window);
 SDL_SetWindowSize(window,int(1200*scale),int(750*scale));
 // Centered in the usable area (not the whole screen), so the bottom stays above the taskbar.
 SDL_SetWindowPosition(window,screen.x+left+(int(width)-int(1200*scale))/2,screen.y+top+(int(height)-int(750*scale))/2);
}
// ROG Ally (Windows at 150%, 10/12/2026): the launcher opened past the screen's edges and cut the names. The fit
// above runs once, before the SDK has shown the window; the SDK then sizes it again from its own 1200x750 logical
// size scaled by the display (1800x1125 on a 1080-line screen), and a display scale change does the same. Checked
// every half second while the launcher is open: a window larger than the usable area, or with its title bar above
// it, is fitted again. A window the player made smaller or moved is otherwise left as it is.
void KeepLauncherOnScreen(){
 static Uint64 next=0;
 const Uint64 now=SDL_GetTicks();
 if(now<next)return;
 next=now+500;
 int count=0;auto** windows=SDL_GetWindows(&count);
 auto* window=windows&&count?windows[0]:nullptr;SDL_free(windows);
 if(!window||(SDL_GetWindowFlags(window)&(SDL_WINDOW_FULLSCREEN|SDL_WINDOW_MAXIMIZED|SDL_WINDOW_MINIMIZED|SDL_WINDOW_HIDDEN)))return;
 SDL_Rect screen;int top=0,left=0,bottom=0,right=0,x=0,y=0,w=0,h=0;
 if(!UsableArea(SDL_GetDisplayForWindow(window),screen))return;
 SDL_GetWindowBordersSize(window,&top,&left,&bottom,&right);
 SDL_GetWindowPosition(window,&x,&y);
 SDL_GetWindowSize(window,&w,&h);
 const bool too_big=w+left+right>screen.w||h+top+bottom>screen.h;
 const bool title_hidden=y-top<screen.y;  // the title bar is how the player moves it back
 if(too_big||title_hidden)FitLauncherWindow();
}
// The icon is the first icon embedded in this executable (the UFC icon from CMake).
void ApplyWindowIcon(void* native_window){
#ifdef _WIN32
 auto window=static_cast<HWND>(native_window);if(!window)return;
 wchar_t path[MAX_PATH]{};GetModuleFileNameW(nullptr,path,MAX_PATH);
 HICON icon=ExtractIconW(GetModuleHandleW(nullptr),path,0);
 if(icon&&reinterpret_cast<INT_PTR>(icon)!=1){SendMessageW(window,WM_SETICON,ICON_BIG,reinterpret_cast<LPARAM>(icon));SendMessageW(window,WM_SETICON,ICON_SMALL,reinterpret_cast<LPARAM>(icon));}
#else
 (void)native_window;
 const auto bytes=ReadText(rex::filesystem::GetExecutableFolder()/"steam_art/icon.png");
 int width=0,height=0;
 auto rgba=rex::ui::DecodeImageRGBA(reinterpret_cast<const uint8_t*>(bytes.data()),bytes.size(),width,height);
 if(rgba.empty()||width<=0||height<=0)return;
 auto* surface=SDL_CreateSurfaceFrom(width,height,SDL_PIXELFORMAT_RGBA32,rgba.data(),width*4);
 if(!surface)return;
 int count=0;auto** windows=SDL_GetWindows(&count);
 if(windows){for(int i=0;i<count;++i)SDL_SetWindowIcon(windows[i],surface);SDL_free(windows);}
 SDL_DestroySurface(surface);
#endif
}
namespace {
// Launcher language: 0 = Portugues (Brasil), 1 = English, 2 = Espanol. Kept in its own
// file so the shared launcher.ini keeps 0/1 (other parts of the app read it as pt/en).
int& Lang(){static int value=0;return value;}
const char* L(const char* pt,const char* en,const char* es){return Lang()==2?es:Lang()==1?en:pt;}
// A status line kept in every language, so switching the language also switches the message on screen.
struct StatusText{
 std::array<std::string,3> text;
 StatusText& operator=(const std::string& value){text={value,value,value};return *this;}
 StatusText& operator=(const char* value){return *this=std::string(value?value:"");}
 template<class F> void Set(F make){const int old=Lang();for(int i=0;i<3;++i){Lang()=i;text[i]=make();}Lang()=old;}
 bool empty()const{return text[Lang()].empty();}
 const char* c_str()const{return text[Lang()].c_str();}
 operator const std::string&()const{return text[Lang()];}
 void clear(){text={};}
};
// The language Windows is shown in, until the player picks another: 0 Portuguese, 1 English, 2 Spanish.
int SystemLanguage(){
 int count=0,language=1;
 if(auto** locales=SDL_GetPreferredLocales(&count)){
  if(count){const std::string_view code=locales[0]->language;language=code=="pt"?0:code=="es"?2:1;}
  SDL_free(locales);
 }
 return language;
}
fs::path LanguageFile(){return RegistryDirectory()/"config/launcher-language.ini";}
// Fonts baked by the app: 0 = 16 px, 1 = 21 px, 2 = 28 px (fallback: scaled 16 px).
ImFont* FindLauncherFont(const char* name){
 for(auto* font:ImGui::GetIO().Fonts->Fonts)
  if(std::string_view(font->GetDebugName())==name)return font;
 return nullptr;
}
void PushSize(int index){ImGui::PushFont(FindLauncherFont("UFC3MONS Controls"),index==1?23.f:28.f);}
ImU32 Col(float r,float g,float b,float a=1){return ImGui::GetColorU32(ImVec4(r,g,b,a));}
constexpr const char* kDisplayVersion=BuildVersion;
enum class LauncherTab { Home, Graphics, Cheats, Trophies, Mods, Settings, Diagnostic };
struct LauncherTabLabel {
 LauncherTab tab;
 const char* pt;
 const char* en;
 const char* es;
};
constexpr LauncherTabLabel kLauncherTabs[]={
 {LauncherTab::Home,"Início","Home","Inicio"},
 {LauncherTab::Graphics,"Gráficos","Graphics","Gráficos"},
 {LauncherTab::Cheats,"Cheats","Cheats","Trucos"},
 {LauncherTab::Trophies,"Troféus","Trophies","Trofeos"},
 {LauncherTab::Mods,"Mods","Mods","Mods"},
 {LauncherTab::Settings,"Configurações","Settings","Ajustes"},
 {LauncherTab::Diagnostic,"Diagnóstico","Diagnostics","Diagnóstico"},
};
const ImVec4 kRed(.84f,.11f,.16f,1),kRedHover(.93f,.17f,.22f,1),kRedActive(.70f,.08f,.12f,1),kGreen(.20f,.85f,.42f,1),kMuted(.70f,.73f,.78f,1);
void CheckMark(ImDrawList* draw,ImVec2 c,float r,ImU32 color,float thickness){ImVec2 pts[3]={ImVec2(c.x-r*.45f,c.y+r*.02f),ImVec2(c.x-r*.12f,c.y+r*.36f),ImVec2(c.x+r*.48f,c.y-r*.34f)};draw->AddPolyline(pts,3,color,ImDrawFlags_None,thickness);}
void FilledCheck(ImDrawList* draw,ImVec2 c,float r){draw->AddCircleFilled(c,r,Col(.13f,.72f,.33f),32);CheckMark(draw,c,r,Col(.04f,.08f,.05f),r*.24f);}
void Warning(ImDrawList* draw,ImVec2 c,float r){draw->AddCircleFilled(c,r,Col(.92f,.55f,.12f),32);draw->AddLine(ImVec2(c.x,c.y-r*.5f),ImVec2(c.x,c.y+r*.15f),Col(.08f,.05f,.02f),r*.22f);draw->AddCircleFilled(ImVec2(c.x,c.y+r*.45f),r*.13f,Col(.08f,.05f,.02f));}
void Flag(ImDrawList* draw,ImVec2 p,int language){
 const float w=24,h=16;ImVec2 q(p.x+w,p.y+h);
 if(language==0){draw->AddRectFilled(p,q,IM_COL32(0,151,57,255),2);ImVec2 c(p.x+w/2,p.y+h/2);draw->AddQuadFilled(ImVec2(c.x,p.y+1.5f),ImVec2(q.x-2.5f,c.y),ImVec2(c.x,q.y-1.5f),ImVec2(p.x+2.5f,c.y),IM_COL32(254,221,0,255));draw->AddCircleFilled(c,h*.27f,IM_COL32(1,33,105,255),20);}
 else if(language==1){draw->AddRectFilled(p,q,IM_COL32(255,255,255,255),2);for(int i=0;i<7;i+=2)draw->AddRectFilled(ImVec2(p.x,p.y+i*h/7),ImVec2(q.x,p.y+(i+1)*h/7),IM_COL32(178,34,52,255));draw->AddRectFilled(p,ImVec2(p.x+w*.45f,p.y+h*4/7),IM_COL32(60,59,110,255));}
 else{draw->AddRectFilled(p,q,IM_COL32(170,21,27,255),2);draw->AddRectFilled(ImVec2(p.x,p.y+h/4),ImVec2(q.x,p.y+h*3/4),IM_COL32(241,191,0,255));}
 draw->AddRect(p,q,IM_COL32(0,0,0,90),2);
}
bool StyledButton(const char* label,ImVec2 size,bool primary){
 if(primary){ImGui::PushStyleColor(ImGuiCol_Button,kRed);ImGui::PushStyleColor(ImGuiCol_ButtonHovered,kRedHover);ImGui::PushStyleColor(ImGuiCol_ButtonActive,kRedActive);ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize,0);}
 else{ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(.10f,.11f,.135f,1));ImGui::PushStyleColor(ImGuiCol_ButtonHovered,ImVec4(.16f,.17f,.21f,1));ImGui::PushStyleColor(ImGuiCol_ButtonActive,ImVec4(.20f,.21f,.26f,1));ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize,1);}
 ImGui::PushStyleColor(ImGuiCol_Border,ImVec4(.30f,.32f,.37f,1));
 bool pressed=ImGui::Button(label,size);ImGui::PopStyleColor(4);ImGui::PopStyleVar();return pressed;
}
// A button that follows the previous one on its row when it fits, and starts a new row when it does not: the row of
// save buttons ran past the panel on the ROG Ally's 1080p screen (11/12/2026, "Limpar shaders" cut at the edge).
bool RowButton(const char* label,ImVec2 size,bool primary){
 ImGui::SameLine();
 const float width=size.x>0?size.x:ImGui::CalcTextSize(label,nullptr,true).x+2*ImGui::GetStyle().FramePadding.x;
 if(ImGui::GetContentRegionAvail().x<width)ImGui::NewLine();
 return StyledButton(label,size,primary);
}
// Type scale (05/12/2026, the user's reference layout): page title 28, section 17 in red capitals, options 18,
// help text 16. Sizes are fixed: a maximized window shows more room, not bigger letters.
void Muted(const char* text){ImGui::PushFont(nullptr,16.f);ImGui::PushStyleColor(ImGuiCol_Text,kMuted);ImGui::TextWrapped("%s",text);ImGui::PopStyleColor();ImGui::PopFont();}
// The launcher draws sections (red capitals over a thin line); the in-game F1 menu keeps its boxed cards.
bool g_sections=false;
std::string Capitals(const char* text){
 std::string out(text);
 for(size_t i=0;i<out.size();++i){
  auto& c=reinterpret_cast<unsigned char&>(out[i]);
  if(c>='a'&&c<='z')c-=32;
  else if(c==0xC3&&i+1<out.size()){auto& n=reinterpret_cast<unsigned char&>(out[i+1]);if(n>=0xA0&&n<=0xBE&&n!=0xB7)n-=0x20;++i;}
 }
 return out;
}
void CardTitle(const char* title,const char* subtitle){
 if(g_sections){
  ImGui::PushFont(FindLauncherFont("UFC3MONS Controls"),17.f);ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(.93f,.22f,.27f,1));
  ImGui::TextUnformatted(Capitals(title).c_str());
  ImGui::PopStyleColor();ImGui::PopFont();
  const ImVec2 p=ImGui::GetCursorScreenPos();
  ImGui::GetWindowDrawList()->AddLine(ImVec2(p.x,p.y-1),ImVec2(p.x+ImGui::GetContentRegionAvail().x,p.y-1),IM_COL32(62,42,46,255));
  ImGui::Dummy(ImVec2(0,4));
 }else{PushSize(1);ImGui::TextUnformatted(title);ImGui::PopFont();}
 if(subtitle&&*subtitle)Muted(subtitle);
}
void BeginCard(const char* id,ImVec2 size,ImGuiWindowFlags flags=0){
 if(g_sections){ImGui::PushID(id);ImGui::Dummy(ImVec2(0,4));ImGui::BeginGroup();return;}
 ImGui::PushStyleColor(ImGuiCol_ChildBg,ImVec4(.075f,.085f,.10f,1));ImGui::PushStyleColor(ImGuiCol_Border,ImVec4(.18f,.20f,.24f,1));
 ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding,8);ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(16,12));ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize,1);
 ImGui::BeginChild(id,size,ImGuiChildFlags_Borders|ImGuiChildFlags_AlwaysUseWindowPadding|ImGuiChildFlags_NavFlattened|(size.y==0?ImGuiChildFlags_AutoResizeY:0),flags);
}
void EndCard(){if(g_sections){ImGui::EndGroup();ImGui::PopID();ImGui::Dummy(ImVec2(0,12));return;}ImGui::EndChild();ImGui::PopStyleVar(3);ImGui::PopStyleColor(2);}
}
// The look set by the launcher's window (main.cpp, OnConfigureStyle); the game's own window keeps the SDK style.
void LauncherStyle(ImGuiStyle& style){
 ImGui::StyleColorsDark(&style);
 style.FramePadding=ImVec2(10,7);style.ItemSpacing=ImVec2(10,8);style.WindowRounding=6;style.FrameRounding=5;style.GrabRounding=4;
 auto* colors=style.Colors;
 colors[ImGuiCol_Button]=ImVec4(.51f,.10f,.16f,1);colors[ImGuiCol_ButtonHovered]=ImVec4(.73f,.15f,.23f,1);colors[ImGuiCol_ButtonActive]=ImVec4(.88f,.19f,.27f,1);
 colors[ImGuiCol_CheckMark]=ImVec4(.96f,.29f,.36f,1);
 colors[ImGuiCol_FrameBg]=ImVec4(.11f,.12f,.15f,1);colors[ImGuiCol_FrameBgHovered]=ImVec4(.16f,.17f,.21f,1);colors[ImGuiCol_FrameBgActive]=ImVec4(.20f,.21f,.26f,1);
 colors[ImGuiCol_TitleBgActive]=ImVec4(.45f,.07f,.11f,1);colors[ImGuiCol_Header]=ImVec4(.45f,.08f,.12f,1);colors[ImGuiCol_HeaderHovered]=ImVec4(.60f,.11f,.16f,1);
 // 11/12/2026: an item of an open list flashed ImGui's default blue while pressed; now the next step of the red.
 colors[ImGuiCol_HeaderActive]=ImVec4(.70f,.13f,.19f,1);
 colors[ImGuiCol_SliderGrab]=kRed;colors[ImGuiCol_NavCursor]=ImVec4(1,1,1,.92f);colors[ImGuiCol_PopupBg]=ImVec4(.07f,.075f,.09f,.98f);colors[ImGuiCol_ModalWindowDimBg]=ImVec4(0,0,0,.55f);
}
// Written by the in-game menu's "Restart the game": the launcher opens the game again when it closes.
fs::path RestartFile(){return RegistryDirectory()/"config/restart.request";}
class Launcher final:public rex::ui::ImGuiDialog{
 rex::ui::ImmediateDrawer* texture_drawer_;fs::path bundle_;Installation installation_;Settings settings_;Session session_;std::shared_ptr<FolderResult> picker_=std::make_shared<FolderResult>();
 StatusText status_,measured_;std::string last_session_,saved_,saved_cheats_;std::array<char,4096> directory_{};std::array<std::array<char,240>,24> binds_{};
 std::unique_ptr<rex::ui::ImmediateTexture> logo_;int logo_w_=0,logo_h_=0;bool tried_art_=false,previous_running_=false;double settings_checked_=0;int profile_index_=0,source_index_=0,saved_lang_=-1;
 std::unique_ptr<rex::ui::ImmediateTexture> arena_;
 int arena_w_=0,arena_h_=0;bool tried_arena_=false;
 std::string home_gpu_;bool tried_home_gpu_=false;
 LauncherTab tab_=LauncherTab::Home;
 bool setup_open_=false,setup_first_=false,setup_edition_chosen_=false,setup_complete_=false;
 LauncherGamepad gamepad_;
 std::optional<achievements::Unlocks> trophy_unlocks_;
 std::string trophy_catalog_;
 std::map<uint32_t,std::unique_ptr<rex::ui::ImmediateTexture>> trophy_icons_;
 int trophy_filter_=0;
 bool trophy_read_failed_=false;
 int original_source_=1;
 int picking_source_=-1;
 std::array<fs::path,3> source_paths_{};bool original_=false,reborn12_=false,prepared_=false;std::future<fs::path> preparation_;std::atomic<uint64_t> prepared_bytes_{0},total_bytes_{0};
 bool Preparing()const{return preparation_.valid();}
 // Optional DLC, installed separately into the selected source's content folder.
 std::shared_ptr<FolderResult> dlc_picker_=std::make_shared<FolderResult>();std::future<dlc::Report> dlc_job_;dlc::Progress dlc_progress_;std::vector<dlc::Installed> dlcs_;std::vector<std::string> dlc_missing_;
 bool picking_dlc_=false;
 bool DlcBusy()const{return dlc_job_.valid();}
 bool Busy()const{return session_.Running()||Preparing()||DlcBusy()||picking_dlc_;}
 void RefreshDlc(){dlcs_.clear();if(Ready(installation_))Guard([&]{dlcs_=dlc::List(installation_.game,original_);});dlc_missing_=dlc::MissingKnown(dlcs_);}
 void StartDlc(const fs::path& source){
  if(!Ready(installation_))throw std::runtime_error(L("Escolha o jogo antes de instalar DLC.","Choose the game before installing DLC.","Elige el juego antes de instalar DLC."));
  auto game=installation_.game;bool original=original_;status_.Set([&]{return std::string(L("Instalando DLC; aguarde.","Installing DLC; please wait.","Instalando DLC; espera."));});
  dlc_job_=std::async(std::launch::async,[this,game,original,source]{return dlc::Install(game,original,source,dlc_progress_);});
 }
 void DlcSection(){
  CardTitle(L("Conteúdo adicional (DLC)","Additional content (DLC)","Contenido adicional (DLC)"),nullptr);
  const int installed=dlc::kKnownCount-int(dlc_missing_.size());
  if(!Ready(installation_))Muted(L("Opcional. Escolha o jogo primeiro.","Optional. Choose the game first.","Opcional. Elige el juego primero."));
  else if(dlc_missing_.empty()){ImGui::PushStyleColor(ImGuiCol_Text,kGreen);ImGui::TextWrapped("%s",L("Todas as DLCs disponíveis para o UFC estão instaladas.","All DLCs available for UFC are installed.","Todos los DLC disponibles para UFC están instalados."));ImGui::PopStyleColor();}
  else if(installed==0&&dlcs_.empty())Muted(L("Opcional. Escolha a pasta dos pacotes de DLC, como 5451087D/00000002. O launcher só lê os arquivos.","Optional. Choose the folder with the DLC packages, such as 5451087D/00000002. The launcher only reads the files.","Opcional. Elige la carpeta de los paquetes de DLC, como 5451087D/00000002. El launcher solo lee los archivos."));
  else{
   char line[160];const bool one=dlc_missing_.size()==1;std::snprintf(line,sizeof line,L(one?"%d de %d instaladas. Falta:":"%d de %d instaladas. Faltam:","%d of %d installed. Missing:",one?"%d de %d instalados. Falta:":"%d de %d instalados. Faltan:"),installed,dlc::kKnownCount);
   std::string list=line;bool first=true;for(auto& m:dlc_missing_){list+=first?" ":", ";list+=m;first=false;}ImGui::TextWrapped("%s",list.c_str());
  }
  if(DlcBusy()){auto total=dlc_progress_.total.load();ImGui::ProgressBar(total?float(double(dlc_progress_.done.load())/double(total)):0.f,ImVec2(-1,0));ImGui::Text(L("Pacote %d de %d","Package %d of %d","Paquete %d de %d"),dlc_progress_.package.load(),dlc_progress_.packages.load());return;}
  ImGui::BeginDisabled(Busy()||!Ready(installation_));
  const float width=std::min(260.f,ImGui::GetContentRegionAvail().x);
  if(!dlc_missing_.empty()&&StyledButton(L("Instalar DLC (pasta)...","Install DLC (folder)...","Instalar DLC (carpeta)..."),ImVec2(width,0),false)){
   picking_dlc_=true;
   SDL_ShowOpenFolderDialog(Selected,new std::shared_ptr<FolderResult>(dlc_picker_),nullptr,nullptr,false);
  }
  if(!dlcs_.empty()&&StyledButton(L("Remover DLCs","Remove DLCs","Quitar DLC"),ImVec2(width,0),false))ImGui::OpenPopup("###remove-dlc");
  ImGui::EndDisabled();
  if(ImGui::BeginPopupModal(L("Remover DLCs###remove-dlc","Remove DLCs###remove-dlc","Quitar DLC###remove-dlc"),nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
   ImGui::PushTextWrapPos(ImGui::GetFontSize()*28);
   ImGui::TextWrapped("%s",L("Todas as DLCs instaladas nesta fonte serão apagadas definitivamente. Não será possível recuperar. Os pacotes de onde você instalou não são afetados.","All DLCs installed for this source will be permanently deleted. They cannot be recovered. The packages you installed from are not affected.","Todos los DLC instalados en esta fuente se borrarán definitivamente. No se podrán recuperar. Los paquetes desde los que instalaste no se modifican."));
   ImGui::PopTextWrapPos();ImGui::Spacing();
   if(StyledButton(L("Remover definitivamente","Delete permanently","Borrar definitivamente"),ImVec2(0,34),true)){Guard([&]{auto removed=dlc::RemoveAll(installation_.game,original_);status_.Set([&]{char line[160];std::snprintf(line,sizeof line,L("%d DLC(s) removida(s) definitivamente.","%d DLC(s) permanently removed.","%d DLC eliminado(s) definitivamente."),removed);return std::string(line);});});RefreshDlc();ImGui::CloseCurrentPopup();}
   if(RowButton(L("Cancelar","Cancel","Cancelar"),ImVec2(0,34),false))ImGui::CloseCurrentPopup();
   ImGui::EndPopup();
  }
 }
 void RememberSource(){
  if(source_index_!=0)original_source_=source_index_;
  std::string text="selected="+std::to_string(source_index_)+"\noriginal_source="+std::to_string(original_source_)+"\n";
  if(setup_complete_)text+="setup_complete=1\n";
  const auto base=InstallRoot().empty()?bundle_.parent_path():InstallRoot();
  for(int i=0;i<3;++i)text+="path"+std::to_string(i)+"="+StorePortablePath(source_paths_[i],base)+"\n";
  AtomicText(RegistryDirectory()/"sources.ini",text);
 }
 void SelectSource(const fs::path& selected){
  installation_={};prepared_=false;fs::path p=selected;
  if(p.is_relative()){
   const auto base=InstallRoot().empty()?bundle_.parent_path():InstallRoot();
   p=ResolveStoredPath(U8(p),base);
  }
  if(source_index_!=2&&fs::is_regular_file(p)){if(p.filename()!="default.xex")throw std::runtime_error(L("Escolha default.xex.","Choose default.xex.","Elige default.xex."));p=p.parent_path();}
  if(source_index_==2){auto value=IsoInstallation(p);Register(value);installation_=value;original_=true;reborn12_=false;settings_.Load(value.game);CopySettings();saved_=settings_.Text();source_paths_[2]=p;prepared_=Missing().empty();RefreshDlc();status_.Set([&]{return std::string(std::string(L("ISO reconhecida. O jogo lê o arquivo direto. Saves e configurações ficam em ","ISO recognized. The game reads the file directly. Saves and settings are in ","ISO reconocida. El juego lee el archivo directamente. Partidas y ajustes quedan en "))+U8(value.game));});}
  else{auto hash=Hash(p/"default.xex");if(source_index_==0?!IsRebornHash(hash):hash!=OriginalSHA)throw std::runtime_error(L("O executável não corresponde à fonte escolhida.","Executable does not match the selected source.","El ejecutable no corresponde a la fuente elegida."));UseFolder(p);source_paths_[source_index_]=p;prepared_=Missing().empty();}
  std::snprintf(directory_.data(),directory_.size(),"%s",U8(source_paths_[source_index_]).c_str());RememberSource();
  // P14.6: no "Prepare files" button any more; the folders are created as soon as the source is located.
  if(Ready(installation_))Prepare();
 }
 void SwitchSource(int index){source_index_=index;installation_={};prepared_=false;dlcs_.clear();dlc_missing_.clear();status_.clear();status_error_=false;std::snprintf(directory_.data(),directory_.size(),"%s",U8(source_paths_[index]).c_str());if(!source_paths_[index].empty())Guard([&]{SelectSource(source_paths_[index]);});else Guard([&]{RememberSource();});}
 std::vector<fs::path> profiles_;
 void CopySettings(){for(size_t i=0;i<binds_.size();++i)std::snprintf(binds_[i].data(),binds_[i].size(),"%s",settings_.binds[i].c_str());}
 void SyncBinds(){for(size_t i=0;i<binds_.size();++i)settings_.binds[i]=binds_[i].data();}
 const char* DetectedEditionLabel()const{
  if(!Ready(installation_))return "";
  if(original_)return "UFC Undisputed 3 Original";
  return reborn12_?"UFC Undisputed Reborn 1.2":"UFC Undisputed Reborn 1.1";
 }
 void UseFolder(const fs::path& game,const fs::path& old={}){Installation value{game,old};Register(value);installation_=value;const auto hash=Hash(game/"default.xex");original_=hash==OriginalSHA;reborn12_=hash==Reborn12SHA;settings_.Load(game);CopySettings();saved_=settings_.Text();std::snprintf(directory_.data(),directory_.size(),"%s",U8(game).c_str());status_.Set([&]{return std::string(DetectedEditionLabel())+L(" reconhecido. Saves e cache isolados na pasta do jogo."," detected. Saves and cache isolated in the game folder."," detectado. Partidas y caché aislados en la carpeta del juego.");});RefreshDlc();}
 void Save(){SyncBinds();settings_.Save(installation_.game);saved_=settings_.Text();status_.Set([&]{return std::string(L("Preferências salvas.","Preferences saved.","Preferencias guardadas."));});}
 // The last guarded action failed: the footer shows the warning icon instead of the check until the next one succeeds.
 bool status_error_=false;
 // The shaders compiled once before the first game (D129's
 // preparation). JOGAR starts it when the stamp is missing or from another build, then the game when it ends.
 bool precompiling_=false,play_after_precompile_=false;
 // P14.10: progress of the pre-compile run. The game logs one "Creating graphics pipeline state" line per pipeline
 // it creates from the storage; the total is the number of records in the player's pipeline file after the merge.
 int precompile_total_=0,precompile_done_=0;std::chrono::steady_clock::time_point precompile_poll_{};
 void PollPrecompile(){
  const auto now=std::chrono::steady_clock::now();if(now-precompile_poll_<std::chrono::milliseconds(300))return;precompile_poll_=now;
  std::string state;int done=0,total=0;if(NativePrecompileProgress(installation_.game,done,total,state)){precompile_total_=total;precompile_done_=std::min(done,total);}
 }
 // P14.9 Mods tab.
 std::shared_ptr<ModPick> mod_picker_=std::make_shared<ModPick>();std::vector<ModFile> mods_;bool mods_loaded_=false;
 void Mods(){
  BeginCard("ModsCard",ImVec2(0,0));
  CardTitle(L("Mods","Mods","Mods"),L("Arquivos da comunidade (.pac, .mpc). O launcher usa uma cópia e não altera a pasta do jogo.","Community files (.pac, .mpc). The launcher uses a copy and leaves the game folder unchanged.","Archivos de la comunidad (.pac, .mpc). El launcher usa una copia y no altera la carpeta del juego."));
  const bool iso=!installation_.iso.empty(),can=Ready(installation_)&&!iso&&!Busy();
  if(iso)Muted(L("Mods não funcionam lendo a ISO direto: use a pasta do Reborn ou o Original extraído.","Mods do not work when reading the ISO directly: use the Reborn folder or the extracted Original.","Los mods no funcionan leyendo la ISO directamente: usa la carpeta de Reborn o el Original extraído."));
  ImGui::BeginDisabled(!can);
  if(StyledButton(L("Adicionar mod...","Add mod...","Añadir mod..."),ImVec2(200,34),true)){static const SDL_DialogFileFilter filter[]={ {"Mods (.pac, .mpc)","pac;mpc"},{"*","*"} };SDL_ShowOpenFileDialog(ModsSelected,new std::shared_ptr<ModPick>(mod_picker_),nullptr,filter,2,nullptr,true);}
  if(RowButton(L("Abrir pasta dos mods","Open mods folder","Abrir carpeta de mods"),ImVec2(0,34),false))Guard([&]{OpenFolder(ModsDir(installation_.game));});
  ImGui::EndDisabled();ImGui::Spacing();
  if(!mods_loaded_){mods_=Ready(installation_)?ListMods(installation_.game):std::vector<ModFile>{};mods_loaded_=true;}
  if(mods_.empty())Muted(L("Nenhum mod instalado.","No mods installed.","Ningún mod instalado."));
  else if(ImGui::BeginTable("mods",3,ImGuiTableFlags_SizingStretchProp|ImGuiTableFlags_RowBg)){
   ImGui::TableSetupColumn("on",ImGuiTableColumnFlags_WidthFixed,40);ImGui::TableSetupColumn("file",ImGuiTableColumnFlags_WidthStretch);ImGui::TableSetupColumn("remove",ImGuiTableColumnFlags_WidthFixed,110);
   for(size_t i=0;i<mods_.size();++i){
    ImGui::PushID(int(i));ImGui::TableNextRow();ImGui::TableSetColumnIndex(0);bool on=mods_[i].enabled;
    ImGui::BeginDisabled(!can);if(ImGui::Checkbox("##on",&on)){auto relative=mods_[i].relative;Guard([&]{SetModEnabled(installation_.game,relative,on);});mods_loaded_=false;}ImGui::EndDisabled();
    ImGui::TableSetColumnIndex(1);ImGui::AlignTextToFramePadding();ImGui::Text("%s  (%.1f MB)",ModKey(mods_[i].relative).c_str(),double(mods_[i].size)/1048576.0);
    ImGui::TableSetColumnIndex(2);ImGui::BeginDisabled(!can);if(StyledButton(L("Remover","Remove","Quitar"),ImVec2(100,0),false)){auto relative=mods_[i].relative;Guard([&]{RemoveMod(installation_.game,relative);status_.Set([&]{return std::string(L("Mod removido: o arquivo original volta na próxima vez que o jogo abrir.","Mod removed: the original file comes back next time the game starts.","Mod quitado: el archivo original vuelve la próxima vez que se abra el juego."));});});mods_loaded_=false;}ImGui::EndDisabled();
    ImGui::PopID();
   }
   ImGui::EndTable();
  }
  ImGui::Spacing();Muted(L("Desmarque para desligar um mod sem removê-lo. As mudanças valem na próxima vez que o jogo abrir.","Untick to switch a mod off without removing it. Changes apply the next time the game starts.","Desmarca para desactivar un mod sin quitarlo. Los cambios valen la próxima vez que se abra el juego."));
  EndCard();
 }
 void StartPrecompile(){
  Prepare();if(!prepared_||!Missing().empty())return;Save();
  precompile_total_=precompile_done_=0;
  session_.Start(bundle_,installation_,settings_,true);precompiling_=true;
 }
 // JOGAR: the game, after the shaders' first compilation when it is still due.
 void StartGame(){
  Prepare();
  Save();
  if(ShadersPending(bundle_,installation_.game)){
   StartPrecompile();
   if(precompiling_){play_after_precompile_=true;return;}
  }
  session_.Start(bundle_,installation_,settings_);
  status_.Set([&]{return std::string(L("Jogo iniciado.","Game started.","Juego iniciado."));});
  if(!std::getenv("UFC_TEST_LAUNCHER_TAB")&&!std::getenv("UFC_SHADERS_THEN_EXIT")){
   session_.Detach();
   SDL_Event quit{};quit.type=SDL_EVENT_QUIT;SDL_PushEvent(&quit);
  }
 }
 void ShowError(const std::exception& e){const std::string what=e.what();status_.Set([&]{return ufc::ErrorText(what,Lang());});}
 void Guard(const std::function<void()>& action){status_error_=false;try{action();}catch(const std::exception& e){ShowError(e);status_error_=true;}}
 // Check and create what the game needs before JOGAR.
 std::vector<std::string> Missing(){
  std::vector<std::string> missing;auto exe=GameBinary(bundle_,original_,reborn12_);
  if(!fs::is_regular_file(exe))missing.push_back(U8(exe.filename()));
  if(!Ready(installation_))missing.push_back(L("default.xex na pasta do jogo","default.xex in the game folder","default.xex en la carpeta del juego"));
#ifdef _WIN32
  for(auto name:{"librexruntime.dll","rexgpu-xenos.dll","libc++.dll","libunwind.dll"})if(!fs::is_regular_file(bundle_/name))missing.push_back(name);
#endif
  return missing;
 }
 bool PreparedFolders()const{if(!Ready(installation_))return false;auto root=Storage(installation_.game);for(auto folder:{"cache","config","user"})if(!fs::is_directory(root/folder))return false;return true;}
 void Prepare(){
  if(source_index_==2&&!Ready(installation_)){auto iso=source_paths_[2];if(iso.empty())throw std::runtime_error(L("Localize a ISO primeiro.","Locate the ISO first.","Localiza la ISO primero."));SelectSource(iso);}
  if(!Ready(installation_))throw std::runtime_error(L("Escolha a pasta do jogo.","Choose the game folder.","Elige la carpeta del juego."));
  auto root=Storage(installation_.game);for(auto folder:{"cache","config","user"})fs::create_directories(root/folder);
  auto missing=Missing();if(missing.empty()){prepared_=true;if(!setup_complete_){setup_complete_=true;RememberSource();}status_.Set([&]{return std::string(L("Arquivos prontos para jogar.","Files ready to play.","Archivos listos para jugar."));});return;}
  std::string list;for(auto& item:missing){if(!list.empty())list+=", ";list+=item;}
  status_.Set([&]{return std::string(std::string(L("Faltam arquivos: ","Missing files: ","Faltan archivos: "))+list);});
 }
 std::unique_ptr<rex::ui::ImmediateTexture> LoadArt(const fs::path& file,int& w,int& h){auto bytes=ReadText(file);auto rgba=rex::ui::DecodeImageRGBA(reinterpret_cast<const uint8_t*>(bytes.data()),bytes.size(),w,h);if(rgba.empty())return {};return texture_drawer_->CreateTexture(w,h,rex::ui::ImmediateTextureFilter::kLinear,false,rgba.data());}
 void LanguageCombo(float width=230){
  static const char* names[]={"Português (Brasil)","English","Español"};
  ImGui::SetNextItemWidth(width);auto* draw=ImGui::GetWindowDrawList();ImVec2 p=ImGui::GetCursorScreenPos();float h=ImGui::GetFrameHeight();
  ImGui::PushStyleColor(ImGuiCol_FrameBg,ImVec4(.06f,.03f,.04f,.88f));ImGui::PushStyleColor(ImGuiCol_FrameBgHovered,ImVec4(.16f,.06f,.08f,.92f));ImGui::PushStyleColor(ImGuiCol_Border,ImVec4(.55f,.16f,.20f,1));ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize,1);
  // 11/12/2026: the rows are drawn by hand, so the list did not grow with its names: it is now at least as wide as
  // the box needs for the longest one, and each flag and name sit at the same x as in the closed box (the list's
  // padding is the box's FramePadding.x).
  ImGui::SetNextWindowSizeConstraints(ImVec2(std::max(width,LanguageWidth()),0),ImVec2(FLT_MAX,FLT_MAX));
  if(graphics_options::BeginList("##language","")){
   for(int i=0;i<3;++i){ImGui::PushID(i);ImVec2 q=ImGui::GetCursorScreenPos();if(ImGui::Selectable("##item",Lang()==i,0,ImVec2(0,24)))Lang()=i;if(Lang()==i)ImGui::SetItemDefaultFocus();auto* popup=ImGui::GetWindowDrawList();Flag(popup,ImVec2(q.x,q.y+4),i);popup->AddText(ImVec2(q.x+34,q.y+(24-ImGui::GetFontSize())*.5f),ImGui::GetColorU32(ImGuiCol_Text),names[i]);ImGui::PopID();}
   ImGui::EndCombo();
  }
  ImGui::PopStyleVar();ImGui::PopStyleColor(3);
  Flag(draw,ImVec2(p.x+10,p.y+(h-16)/2),Lang());
  draw->PushClipRect(p,ImVec2(p.x+width-h-4,p.y+h),true);
  draw->AddText(ImVec2(p.x+44,p.y+(h-ImGui::GetFontSize())/2),ImGui::GetColorU32(ImGuiCol_Text),names[Lang()]);
  draw->PopClipRect();
 }
 // Flag, the longest name and the arrow: "Português (Brasil)" no longer runs under the arrow.
 float LanguageWidth()const{
  float widest=0;for(const char* name:{"Português (Brasil)","English","Español"})widest=std::max(widest,ImGui::CalcTextSize(name).x);
  return 44+widest+ImGui::GetFrameHeight()+14;
 }
 void OpenSetup(bool edition_chosen=false){
  setup_open_=true;
  setup_edition_chosen_=edition_chosen;
 }
 const char* SourcePrompt()const{
  return L("Localize a fonte escolhida.","Locate the selected source.","Localiza la fuente elegida.");
 }
 void SourceControls(float available){
  const float gap=10;
  const float width=std::max(1.f,(available-gap)*.5f);
  const char* reborn_lbl=(source_index_==0&&Ready(installation_)&&!original_)?(reborn12_?"Reborn 1.2":"Reborn 1.1"):"Reborn";
  ImGui::BeginDisabled(Busy()||picking_source_!=-1);
  if(StyledButton(reborn_lbl,ImVec2(width,38),source_index_==0)&&source_index_!=0)SwitchSource(0);
  ImGui::SameLine(0,gap);
  if(StyledButton("Original",ImVec2(width,38),source_index_!=0)&&source_index_==0)SwitchSource(original_source_);
  ImGui::EndDisabled();
 }

 void OpenSourcePicker(bool folder){
  if(picking_source_!=-1)return;
  {std::lock_guard lock(picker_->mutex);picker_->finished=false;}
  picking_source_=source_index_;
  auto* state=new std::shared_ptr<FolderResult>(picker_);
  if(folder){
   SDL_ShowOpenFolderDialog(Selected,state,nullptr,nullptr,false);
  }else{
   static const SDL_DialogFileFilter iso={"ISO Xbox 360","iso"},xex={"XEX Xbox 360","xex"};
   SDL_ShowOpenFileDialog(Selected,state,nullptr,source_index_==2?&iso:&xex,1,nullptr,false);
  }
 }
 void SetupSource(){
  const float width=ImGui::GetContentRegionAvail().x;
  const float half=std::max(1.f,(width-10.f)*.5f);
  ImGui::BeginDisabled(Busy()||picking_source_!=-1);
  if(StyledButton("Reborn",ImVec2(half,44),setup_edition_chosen_&&source_index_==0)){
   if(source_index_!=0)SwitchSource(0);
   setup_edition_chosen_=true;
  }
  ImGui::SameLine(0,10.f);
  if(StyledButton("Original",ImVec2(half,44),setup_edition_chosen_&&source_index_!=0)){
   if(source_index_==0)SwitchSource(original_source_);
   setup_edition_chosen_=true;
  }
  if(setup_edition_chosen_){
   ImGui::Dummy(ImVec2(0,10));
   if(source_index_!=0){
    ImGui::TextUnformatted(L("Formato do Original","Original format","Formato de Original"));
    if(StyledButton(L("Pasta ou XEX","Folder or XEX","Carpeta o XEX"),ImVec2(half,35),source_index_==1)&&source_index_!=1)
     SwitchSource(1);
    ImGui::SameLine(0,10.f);
    if(StyledButton(L("Imagem ISO","ISO image","Imagen ISO"),ImVec2(half,35),source_index_==2)&&source_index_!=2)
     SwitchSource(2);
    ImGui::Spacing();
   }
   const char* label=source_index_==2?L("Imagem do jogo","Game image","Imagen del juego"):
                                     L("Arquivos do jogo","Game files","Archivos del juego");
   ImGui::TextUnformatted(label);
   const char* hint=source_index_==2?L("Caminho da imagem .iso","Path to the .iso image","Ruta a la imagen .iso"):
                                    L("Caminho da pasta do jogo","Path to the game folder","Ruta a la carpeta del juego");
   ImGui::SetNextItemWidth(width);
   if(ImGui::InputTextWithHint("##setup-path",hint,directory_.data(),directory_.size(),ImGuiInputTextFlags_EnterReturnsTrue))
    Guard([&]{SelectSource(Path(directory_.data()));});
   if(source_index_==2){
    if(StyledButton(L("Selecionar ISO…","Select ISO…","Elegir ISO…"),ImVec2(half,36),true))OpenSourcePicker(false);
   }else{
    if(StyledButton(L("Selecionar pasta…","Select folder…","Elegir carpeta…"),ImVec2(half,36),true))OpenSourcePicker(true);
    if(source_index_==1){
     ImGui::SameLine(0,10.f);
     if(StyledButton(L("Selecionar XEX…","Select XEX…","Elegir XEX…"),ImVec2(half,36),false))OpenSourcePicker(false);
    }
   }
  }
  ImGui::EndDisabled();
  if(setup_edition_chosen_){
   ImGui::Spacing();
   ImGui::PushStyleColor(ImGuiCol_Text,status_error_?ImVec4(1,.55f,.50f,1):kMuted);
   ImGui::TextWrapped("%s",status_.empty()?SourcePrompt():status_.c_str());
   ImGui::PopStyleColor();
  }
  if(Preparing()){
   const auto total=total_bytes_.load();
   ImGui::ProgressBar(total?float(double(prepared_bytes_.load())/double(total)):0.f);
  }
 }

 void Home(ImGuiIO& io,float footer_top){
  const auto window=ImGui::GetWindowPos();
  const float width=std::clamp(io.DisplaySize.x*.46f,240.f,490.f);
  const float left=std::max(12.f,(io.DisplaySize.x-width)*.5f);
  ImGui::SetCursorScreenPos(ImVec2(window.x+left,window.y+footer_top-98));
  SourceControls(width);
  ImGui::SetCursorScreenPos(ImVec2(window.x+left,window.y+footer_top-50));
  HdTextures(width);
 }
 ImFont* display_font_=nullptr;
 float setup_height_=0;
 bool had_focus_=true;
 void PushDisplay(float size){if(display_font_)ImGui::PushFont(display_font_,size);else PushSize(2);}
 void SetupScreen(ImGuiIO& io){
  const auto origin=ImGui::GetWindowPos();
  const float width=std::max(1.f,std::min(650.f,io.DisplaySize.x-64.f));
  const float x=(io.DisplaySize.x-width)*.5f;
  const float source_height=source_index_==0?450.f:530.f;
  const float dlc_room=Ready(installation_)?90.f:0.f;
  const float desired=setup_edition_chosen_?source_height+dlc_room:190.f;
  // The height the content took last frame (the first frame guesses), so everything shows without scrolling.
  const float content_height=std::max(1.f,std::min(setup_height_>0?setup_height_:desired,io.DisplaySize.y-170.f));
  const float y=std::max(102.f,(io.DisplaySize.y-content_height-62.f)*.5f);
  auto* draw=ImGui::GetWindowDrawList();
  draw->AddRectFilled(ImVec2(origin.x+x-20,origin.y+y-18),
                      ImVec2(origin.x+x+width+20,origin.y+y+content_height+65),IM_COL32(9,9,11,239),10);
  ImGui::SetCursorScreenPos(ImVec2(origin.x+x,origin.y+y));
  ImGui::BeginChild("SetupContent",ImVec2(width,content_height),ImGuiChildFlags_None,ImGuiWindowFlags_NoBackground);
  PushDisplay(32.f);
  ImGui::TextUnformatted(setup_first_?L("Configure seu jogo","Set up your game","Configura tu juego"):
                                     L("Instalação e DLC","Installation and DLC","Instalación y DLC"));
  ImGui::PopFont();
  ImGui::TextWrapped("%s",L("Escolha a edição que você quer jogar.","Choose the edition you want to play.","Elige la edición que quieres jugar."));
  ImGui::Dummy(ImVec2(0,10));
  SetupSource();
  if(setup_edition_chosen_){
   ImGui::Dummy(ImVec2(0,10));
   ImGui::Separator();
   ImGui::Dummy(ImVec2(0,3));
   DlcSection();
  }
  setup_height_=ImGui::GetCursorPosY()+2;
  ImGui::EndChild();
  ImGui::SetCursorScreenPos(ImVec2(origin.x+x,origin.y+y+content_height+12));
  ImGui::BeginDisabled(Busy()||picking_source_!=-1);
  const bool back_key=!Busy()&&picking_source_==-1&&!ImGui::IsAnyItemActive()&&
                      !ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId)&&
                      (ImGui::IsKeyPressed(ImGuiKey_Escape,false)||ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight,false));
  const char* back=setup_first_?L("Pular por enquanto","Skip for now","Omitir por ahora"):
                               L("Voltar","Back","Volver");
  if(StyledButton(back,ImVec2(0,40),false)||back_key){
   setup_open_=false;
   setup_first_=false;
  }
  if(setup_edition_chosen_&&prepared_&&Ready(installation_)&&Missing().empty()){
   ImGui::SameLine(0,12);
   if(StyledButton(L("Continuar","Continue","Continuar"),ImVec2(126,40),true)){
    setup_open_=false;
    setup_first_=false;
    SelectTab(LauncherTab::Home);
   }
  }
  ImGui::EndDisabled();
 }

 void SteamButton(){
  ImGui::BeginDisabled(Busy());
  if(StyledButton(L("Adicionar à Steam","Add to Steam","Añadir a Steam"),ImVec2(200,46),false)){profiles_=steam::Profiles();profile_index_=0;ImGui::OpenPopup("###steam-account");}
  if(ImGui::BeginPopupModal(L("Conta Steam###steam-account","Steam account###steam-account","Cuenta de Steam###steam-account"),nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
   ImGui::PushTextWrapPos(ImGui::GetFontSize()*28);
   ImGui::TextWrapped("%s",L("Feche a Steam antes. O atalho abre o jogo direto e já vem com as artes do UFC.","Close Steam first. The shortcut opens the game directly and comes with the UFC artwork.","Cierra Steam antes. El acceso directo abre el juego y ya trae las imágenes de UFC."));
   if(profiles_.empty())ImGui::TextWrapped("%s",L("Nenhuma conta Steam foi encontrada neste computador. Abra e feche a Steam uma vez.","No Steam account was found on this computer. Open and close Steam once.","No se encontró ninguna cuenta de Steam en este equipo. Abre y cierra Steam una vez."));
   ImGui::PopTextWrapPos();
   for(size_t i=0;i<profiles_.size();++i){auto label=U8(profiles_[i].parent_path().filename());ImGui::RadioButton(label.c_str(),&profile_index_,int(i));}
   ImGui::BeginDisabled(profiles_.empty()||!Ready(installation_));if(StyledButton(L("Criar atalho com artes","Create shortcut with art","Crear acceso con imágenes"),ImVec2(0,34),true))Guard([&]{Save();auto id=steam::Export(bundle_,profiles_.at(size_t(profile_index_)));status_.Set([&]{return std::string(L("Atalho UFC criado na Steam. As artes foram instaladas. ID: ","UFC shortcut created in Steam. Art installed. ID: ","Acceso de UFC creado en Steam. Imágenes instaladas. ID: ")+std::to_string(id));});ImGui::CloseCurrentPopup();});ImGui::EndDisabled();if(RowButton(L("Voltar","Back","Volver"),ImVec2(0,34),false))ImGui::CloseCurrentPopup();ImGui::EndPopup();
  }ImGui::EndDisabled();
 }
 GraphicsRecovery video_recovery_;
 fs::path video_recovery_file_;
 std::chrono::steady_clock::time_point next_video_recovery_read_;

 void RecoveryOptions(bool home){
  if(Busy()||!Ready(installation_))return;
  const auto file=GraphicsRecovery::File(installation_.game,true);
  const auto now=std::chrono::steady_clock::now();
  if(file!=video_recovery_file_||now>=next_video_recovery_read_){
   video_recovery_=GraphicsRecovery::Load(file);
   video_recovery_file_=file;
   next_video_recovery_read_=now+std::chrono::seconds(1);
  }
  if(home&&video_recovery_.failures==0)return;
  if(home)BeginCard("RecoveryCard",ImVec2(0,0));
  if(video_recovery_.failures>0){
   CardTitle(L("Recuperação do Vulkan Native","Vulkan Native recovery","Recuperación de Vulkan Native"),
             L("Escolha como abrir o jogo após a falha gráfica.",
               "Choose how to start the game after the graphics failure.",
               "Elige cómo abrir el juego tras el fallo gráfico."));
   if(video_recovery_.has_last_good&&StyledButton(L("Restaurar último vídeo funcional",
       "Restore last working video settings","Restaurar el último vídeo funcional"),ImVec2(0,0),false))
    Guard([&]{video_recovery_.Restore(settings_,true);Save();});
   ImGui::BeginDisabled(!prepared_||!Missing().empty());
   if(StyledButton(L("Jogar em modo seguro (720p em janela, sem efeitos extras)",
                     "Play in safe mode (windowed 720p, no extra effects)",
                     "Jugar en modo seguro (720p en ventana, sin efectos extra)"),ImVec2(0,0),false))
    Guard([&]{Prepare();session_.Start(bundle_,installation_,settings_,false,true);});
   ImGui::EndDisabled();
  }else if(StyledButton(L("O jogo ficou com a tela preta",
                          "The last session showed a black screen",
                          "El juego mostró una pantalla negra"),ImVec2(0,0),false))
   Guard([&]{GraphicsRecovery::RecordFailure(file);next_video_recovery_read_={};});
  if(home)EndCard();
 }

 void GameLanguage(){
  BeginCard("GameLanguage",ImVec2(0,0));
  CardTitle(L("Idioma do jogo","Game language","Idioma del juego"),nullptr);
  const char* languages[]={"English","Português (Brasil)","Español","Français","Italiano","Deutsch",
    L("Idioma do sistema","Same as your PC","Idioma del sistema")};
  graphics_options::Choice(L("Menus e textos","Menus and text","Menús y textos"),&settings_.game_language,languages,
                           static_cast<int>(std::size(languages)));
  Muted(L("Vale para os menus e textos do jogo. Os nomes dos lutadores do Reborn continuam em inglês.","Applies to the game's menus and text. Reborn fighter names stay in English.","Se aplica a los menús y textos del juego. Los nombres de los luchadores de Reborn siguen en inglés."));
  EndCard();
 }
 // Optional HD texture pack: one click downloads, installs and turns it on.
 hd_textures::Download hd_download_;std::string hd_error_;
 std::chrono::steady_clock::time_point hd_poll_{};
 void HdTextures(float width){
  const auto now=std::chrono::steady_clock::now();
  if(hd_download_.Running()&&now-hd_poll_>std::chrono::milliseconds(300))Guard([&]{
   hd_poll_=now;const auto result=hd_download_.Poll();
   if(result=="ok"){hd_error_.clear();textures_new_=false;}else if(!result.empty()&&result!="cancelled")hd_error_=result;
  });
  constexpr float height=34,gap=10;
  ImGui::PushID("hd-textures");
  if(hd_download_.Running()){
   // Every step on screen (user, 11/12/2026): after the last MB the pack is extracted and the zip deleted.
   char text[160];float fraction=hd_download_.total>0?float(hd_download_.done/hd_download_.total):0.f;
   if(hd_download_.stage=="extract"&&hd_download_.steps>0){
    std::snprintf(text,sizeof text,L("Extraindo: %d de %d arquivos","Extracting: %d of %d files","Extrayendo: %d de %d archivos"),hd_download_.step,hd_download_.steps);
    fraction=float(hd_download_.step)/float(hd_download_.steps);}
   else if(hd_download_.stage=="clean"){std::snprintf(text,sizeof text,"%s",L("Apagando o arquivo baixado...","Deleting the downloaded file...","Borrando el archivo descargado..."));fraction=1.f;}
   else if(hd_download_.total>0)std::snprintf(text,sizeof text,L("Baixando: %.0f / %.0f MB","Downloading: %.0f / %.0f MB","Descargando: %.0f / %.0f MB"),hd_download_.done/1048576,hd_download_.total/1048576);
   else std::snprintf(text,sizeof text,"%s",L("Preparando...","Preparing...","Preparando..."));
   const float cancel=std::min(110.f,width*.3f);
   ImGui::ProgressBar(fraction,ImVec2(std::max(1.f,width-cancel-gap),height),text);
   ImGui::SameLine(0,gap);
   if(StyledButton(L("Cancelar","Cancel","Cancelar"),ImVec2(cancel,height),false))Guard([&]{hd_download_.Cancel();});
  }else{
   ImGui::BeginDisabled(Busy());
   if(hd_textures::Installed(bundle_)){
    const char* update=textures_new_?L("Atualizar (nova versão)","Update (new version)","Actualizar (nueva versión)"):L("Atualizar","Update","Actualizar");const char* remove=L("Remover","Remove","Quitar");
    const float pad=2*ImGui::GetStyle().FramePadding.x;
    const float w1=ImGui::CalcTextSize(update).x+pad,w2=ImGui::CalcTextSize(remove).x+pad;
    const float start=ImGui::GetCursorPosX();
    bool on=hd_textures::Enabled(bundle_);
    ImGui::SetCursorPosY(ImGui::GetCursorPosY()+(height-ImGui::GetFrameHeight())*.5f);
    if(ImGui::Checkbox(L("Texturas em HD","HD textures","Texturas en HD"),&on))Guard([&]{hd_textures::Enable(bundle_,on);});
    if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",L("Lona, logos e arenas mais nítidas no Vulkan Native.","Sharper canvas, logos and arenas in Vulkan Native.","Lona, logos y arenas más nítidas en Vulkan Native."));
    ImGui::SameLine(start+std::max(0.f,width-w1-w2-gap));
    if(StyledButton(update,ImVec2(w1,height),false))Guard([&]{hd_error_.clear();hd_download_.Start(bundle_);});
    ImGui::SameLine(0,gap);
    if(StyledButton(remove,ImVec2(w2,height),false))Guard([&]{hd_textures::Remove(bundle_);});
   }else if(StyledButton(hd_error_.empty()?L("Baixar texturas em HD (opcional)","Download HD textures (optional)","Descargar texturas en HD (opcional)"):
                                          L("Tentar baixar as texturas em HD de novo","Try the HD textures download again","Reintentar la descarga de texturas en HD"),
                         ImVec2(width,height),false))
    Guard([&]{hd_error_.clear();hd_download_.Start(bundle_);});
   if(!hd_error_.empty()&&ImGui::IsItemHovered())
    ImGui::SetTooltip("%s",(std::string(L("Não foi possível baixar: ","Could not download: ","No se pudo descargar: "))+hd_error_).c_str());
   ImGui::EndDisabled();
  }
  ImGui::PopID();
 }
 // Shown once, when a saved Vulkan Legacy became Vulkan Native. It came back on later starts when that Save did not
 // reach the disk (preferences changed by the game's own menu, an unwritable file) and on every new installation
 // (no preferences yet read as an old Legacy choice): a marker of its own now says it was shown, and a new
 // installation is not a change (Settings::Apply).
 void CrashNotice(){
  if(!crash_notice_checked_){
   crash_notice_checked_=true;
   try{
    const auto marker=RegistryDirectory()/"config/last-crash.txt";
    std::error_code ec;
    if(fs::is_regular_file(marker,ec)){
     const auto text=ReadText(marker);
     fs::remove(marker,ec);
     std::istringstream in(text);std::string line;
     while(std::getline(in,line)){
      line=Trim(line);
      if(line.starts_with("path="))crash_notice_path_=line.substr(5);
      else if(line.starts_with("summary="))crash_notice_summary_=line.substr(8);
     }
     if(!crash_notice_path_.empty())ImGui::OpenPopup("###crash-notice");
    }
   }catch(...){}
  }
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(18,14));
  ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(),ImGuiCond_Appearing,ImVec2(.5f,.5f));
  if(ImGui::BeginPopupModal(L("Crash detectado###crash-notice","Crash detected###crash-notice","Cierre inesperado###crash-notice"),nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
   ImGui::PushTextWrapPos(ImGui::GetFontSize()*28);
   ImGui::TextWrapped("%s",L("O jogo fechou inesperadamente na última sessão. O log do crash foi salvo automaticamente na sua pasta Downloads:",
                             "The game closed unexpectedly in the last session. The crash log was automatically saved to your Downloads folder:",
                             "El juego se cerró inesperadamente en la última sesión. El registro del error se guardó automáticamente en tu carpeta de Descargas:"));
   ImGui::Spacing();
   ImGui::TextWrapped("%s",crash_notice_path_.c_str());
   if(!crash_notice_summary_.empty())Muted(crash_notice_summary_.c_str());
   ImGui::PopTextWrapPos();
   ImGui::Spacing();
   if(StyledButton(L("Abrir pasta Downloads","Open Downloads folder","Abrir carpeta Descargas"),ImVec2(0,34),true))
    Guard([&]{OpenFolder(Path(crash_notice_path_).parent_path());});
   ImGui::SameLine();
   if(StyledButton(L("Reportar no GitHub","Report on GitHub","Reportar en GitHub"),ImVec2(0,34),false))
    SDL_OpenURL("https://github.com/monscriser/UFC3MONS/issues");
   ImGui::SameLine();
   if(StyledButton("OK",ImVec2(0,34),false))ImGui::CloseCurrentPopup();
   ImGui::EndPopup();
  }
  ImGui::PopStyleVar();
 }
 void NativeNotice(){
  if(settings_.moved_to_native){
   settings_.moved_to_native=false;
   const auto marker=RegistryDirectory()/"config/legacy-removed-shown.txt";
   std::error_code error;
   if(!fs::exists(marker,error)){
    Guard([&]{Save();});
    try{AtomicText(marker,"1\n");}catch(...){}
    ImGui::OpenPopup("###native-notice");
   }
  }
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(18,14));
  ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(),ImGuiCond_Appearing,ImVec2(.5f,.5f));
  if(ImGui::BeginPopupModal(L("Vulkan Native ativado###native-notice","Vulkan Native is on###native-notice","Vulkan Native activado###native-notice"),
                            nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
   ImGui::PushTextWrapPos(ImGui::GetFontSize()*24);
   ImGui::TextWrapped("%s",L("O Vulkan Legacy saiu do launcher. Seu jogo agora usa o Vulkan Native, e suas outras opções foram mantidas.","Vulkan Legacy is no longer in the launcher. Your game now uses Vulkan Native, and your other options were kept.","Vulkan Legacy ya no está en el launcher. Tu juego ahora usa Vulkan Native y tus otras opciones se mantuvieron."));
   ImGui::PopTextWrapPos();
   ImGui::Spacing();
   if(StyledButton(L("Entendi","Got it","Entendido"),ImVec2(0,34),true))ImGui::CloseCurrentPopup();
   ImGui::SetItemDefaultFocus();
   ImGui::EndPopup();
  }
  ImGui::PopStyleVar();
 }
 void Video(){
  BeginCard("VideoCard",ImVec2(0,0));
  CardTitle(L("Vídeo","Video","Vídeo"),nullptr);
  // 1.15.2: PGO or STANDARD took the place of the renderer choice.
  const char* builds[]={"PGO","STANDARD"};
  std::error_code build_error;
  const bool has_standard=fs::is_regular_file(StandardGameBinary(bundle_,original_,reborn12_),build_error);
  ImGui::BeginDisabled(!has_standard);
  graphics_options::Choice(L("Versão do jogo","Game version","Versión del juego"),&settings_.game_build,builds,2);
  ImGui::EndDisabled();
  Muted(L("PGO: otimizada com base em lutas reais gravadas, para usar menos processador.",
          "PGO: optimized from recorded real fights, to use less of the processor.",
          "PGO: optimizada a partir de peleas reales grabadas, para usar menos procesador."));
  Muted(L("STANDARD: sem essa otimização. Escolha esta se a PGO travar ou render menos FPS no seu PC.",
          "STANDARD: without that optimization. Choose this one if PGO stutters or gives fewer FPS on your PC.",
          "STANDARD: sin esa optimización. Elige esta si PGO da tirones o menos FPS en tu PC."));
  graphics_options::Quality(settings_,bundle_,L,Muted);
  RecoveryOptions(false);
  bool& fullscreen=settings_.native_fullscreen;
  const char* modes[]={L("Janela","Window","Ventana"),
                       L("Tela cheia sem bordas","Borderless fullscreen","Pantalla completa sin bordes"),
                       L("Tela cheia","Fullscreen","Pantalla completa")};
  int mode=!fullscreen?0:settings_.exclusive_fullscreen?2:1;
  if(graphics_options::Choice(L("Modo de tela","Display mode","Modo de pantalla"),&mode,modes,3)){
   fullscreen=mode!=0;
   settings_.exclusive_fullscreen=mode==2;
  }
  graphics_options::Choice(L("Resolução","Resolution","Resolución"),&settings_.native_internal,NativeInternalLabels,NativeInternalCount);
  Muted(L("Quanto maior, mais nítida a imagem e mais trabalho para a placa de vídeo.","Higher looks sharper and works the graphics card harder.","Cuanto mayor, más nítida la imagen y más trabajo para la tarjeta gráfica."));
  {
   const char* aspects[]={
    "16:9",
    L("Automático (padrão)","Automatic (default)","Automático (predeterminado)"),
    "16:10","21:9","32:9","4:3","5:4",
    L("Personalizada","Custom","Personalizada")
   };
   graphics_options::Choice(L("Proporção da tela","Aspect ratio","Relación de aspecto"),&settings_.native_aspect_ratio,aspects,NativeAspectCount);
   if(settings_.native_aspect_ratio==7){
    ImGui::SetNextItemWidth(110.f);
    if(ImGui::InputInt(L("Largura##aspect_w","Width##aspect_w","Ancho##aspect_w"),&settings_.native_aspect_width,0,0))
     settings_.native_aspect_width=std::clamp(settings_.native_aspect_width,320,15360);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(110.f);
    if(ImGui::InputInt(L("Altura##aspect_h","Height##aspect_h","Alto##aspect_h"),&settings_.native_aspect_height,0,0))
     settings_.native_aspect_height=std::clamp(settings_.native_aspect_height,240,15360);
   }
   Muted(L("Automático identifica a proporção da sua tela ao abrir. 16:9 mantém o enquadramento original; proporções maiores mostram mais da arena sem esticar os lutadores.","Automatic detects your screen aspect ratio on launch. 16:9 keeps the original framing; wider ratios show more of the arena without stretching fighters.","Automático detecta la relación de aspecto de tu pantalla al abrir. 16:9 mantiene el encuadre original; proporciones más anchas muestran más de la arena sin estirar a los luchadores."));
  }
  // FSR 1 sits with the resolution it enlarges.
  {
   graphics_options::Toggle(L("Ampliação AMD FSR 1","AMD FSR 1 upscaling","Escalado AMD FSR 1"),&settings_.native_fsr1);
   Muted(L("Melhora a nitidez quando a resolução do jogo é menor que a da tela.","Sharpens the picture when the game's resolution is lower than the screen's.","Mejora la nitidez cuando la resolución del juego es menor que la de la pantalla."));
  }
  graphics_options::Toggle(L("Mostrar contador de FPS","Show FPS counter","Mostrar contador de FPS"),&settings_.fps);
  Muted(L("O jogo roda sempre a 60 FPS. Acima disso, a luta ficaria acelerada.","The game always runs at 60 FPS. Any higher and the fight would speed up.","El juego siempre va a 60 FPS. Por encima, la pelea se aceleraría."));
  {const char* presents[]={L("Mailbox (recomendado)","Mailbox (recommended)","Mailbox (recomendado)"),"FIFO",L("Desligado","Off","Desactivado")};
   graphics_options::Choice(L("Vsync","VSync","VSync"),&settings_.native_present_mode,presents,3);
   Muted(L("Mailbox responde rápido e não rasga a imagem. FIFO demora um pouco mais. Desligado é o mais rápido, mas a imagem pode rasgar.","Mailbox responds quickly without tearing. FIFO is slightly slower. Off is the quickest, but the picture may tear.","Mailbox responde rápido y no rasga la imagen. FIFO tarda un poco más. Desactivado es lo más rápido, pero la imagen puede rasgarse."));}
  {const char* filters[]={L("Como o jogo pede","As the game asks","Como pide el juego"),L("Desligada","Off","Desactivado"),"2x",L("4x (padrão)","4x (default)","4x (predeterminado)"),"8x","16x"};
   graphics_options::Choice(L("Filtragem de texturas (anisotrópica)","Texture filtering (anisotropic)","Filtrado de texturas (anisotrópico)"),&settings_.texture_filter,filters,6);
   Muted(L("Deixa o chão e a lona nítidos quando vistos de lado. Pesa pouco.","Keeps the floor and canvas sharp when seen at an angle. Costs little.","Mantiene nítidos el suelo y la lona vistos de lado. Cuesta poco."));}
  {
   graphics_options::Shadows(settings_,L,Muted);
   graphics_options::Smoothing(settings_,bundle_,L,Muted);
   graphics_options::Generation(settings_,bundle_,L,Muted);
  }
  EndCard();
 }
 int binding_action_=0,binding_modifier_=0;
 void AssignMappedKey(const char* key){
  static constexpr const char* modifiers[]={"","Shift+","Ctrl+","Alt+"};
  auto& current=binds_[size_t(binding_action_)];
  const auto value=ReplacePrimaryBinding(current.data(),std::string(modifiers[binding_modifier_])+key);
  if(value.size()>=current.size()){
   status_.Set([&]{return std::string(L("O atalho ficou longo demais.","The binding is too long.","El atajo es demasiado largo."));});
   status_error_=true;
   return;
  }
  std::snprintf(current.data(),current.size(),"%s",value.c_str());
  status_error_=false;
 }
 void BindingDiagram(const char* const* labels){
  // 11/12/2026: as wide as the longest action and "Ninguno" need (they were cut at the arrow), keeping room for the
  // label on the right.
  const char* action=L("Ação do jogo","Game action","Acción del juego");
  const float avail=ImGui::GetContentRegionAvail().x,base=std::min(245.f,avail);
  const float beside=avail-ImGui::CalcTextSize(action).x-ImGui::GetStyle().ItemInnerSpacing.x;
  ImGui::SetNextItemWidth(std::min(std::max(base,graphics_options::ComboWidth(labels,int(binds_.size()))),std::max(base,beside)));
  graphics_options::Pick(action,&binding_action_,labels,int(binds_.size()));
  const char* modifiers[]={L("Nenhum","None","Ninguno"),"Shift","Ctrl","Alt"};
  ImGui::SetNextItemWidth(std::max(108.f,graphics_options::ComboWidth(modifiers,4)));
  graphics_options::Pick(L("Modificador","Modifier","Modificador"),&binding_modifier_,modifiers,4);
  ImGui::TextWrapped("%s  ·  %s",labels[binding_action_],binds_[size_t(binding_action_)].data());
  Muted(L("Escolha uma tecla ou um botão do mouse para esta ação.",
          "Click a key or mouse button to change the primary binding.",
          "Haz clic en una tecla o botón del ratón para cambiar el atajo principal."));

  struct Keycap{const char* glyph;const char* key;float units=1.f;};
  static constexpr Keycap row0[]={{"Esc","Escape"},{"F1","F1"},{"F2","F2"},{"F3","F3"},{"F4","F4"},{"F5","F5"},
   {"F6","F6"},{"F7","F7"},{"F8","F8"},{"F9","F9"},{"F10","F10"},{"F11","F11"},{"F12","F12"}};
  static constexpr Keycap row1[]={{"`","Backtick"},{"1","1"},{"2","2"},{"3","3"},{"4","4"},{"5","5"},{"6","6"},{"7","7"},
   {"8","8"},{"9","9"},{"0","0"},{"-","Minus"},{"+","Plus"},{"Bksp","Backspace",1.6f}};
  static constexpr Keycap row2[]={{"Tab","Tab",1.3f},{"Q","Q"},{"W","W"},{"E","E"},{"R","R"},{"T","T"},{"Y","Y"},{"U","U"},
   {"I","I"},{"O","O"},{"P","P"},{"[","LBracket"},{"]","RBracket"},{"\\","Backslash"}};
  static constexpr Keycap row3[]={{"Caps","CapsLock",1.6f},{"A","A"},{"S","S"},{"D","D"},{"F","F"},{"G","G"},{"H","H"},{"J","J"},{"K","K"},{"L","L"},
   {";","Semicolon"},{"'","Quote"},{"Enter","Return",2.f}};
  static constexpr Keycap row4[]={{"Z","Z"},{"X","X"},{"C","C"},{"V","V"},{"B","B"},{"N","N"},{"M","M"},
   {",","Comma"},{".","Period"},{"/","Slash"}};
  static constexpr Keycap nav0[]={{"Prt","PrintScreen"},{"Scr","ScrollLock"},{"Pse","Pause"}};
  static constexpr Keycap nav1[]={{"Ins","Insert"},{"Home","Home"},{"PgUp","PageUp"}};
  static constexpr Keycap nav2[]={{"Del","Delete"},{"End","End"},{"PgDn","PageDown"}};
  static constexpr Keycap arrows[]={{"<","Left"},{"v","Down"},{">","Right"}};
  constexpr float gap=4.f;
  const float available=ImGui::GetContentRegionAvail().x;
  const bool inline_devices=available>=700.f;
  const float columns=inline_devices?22.f:15.f;
  const float unit=std::clamp(available/columns-gap,8.f,44.f);
  const float pitch=unit+gap;
  const float height=std::clamp(unit*.85f,22.f,38.f);
  const float stride=height+gap;
  const auto origin=ImGui::GetCursorScreenPos();
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,ImVec2(1,2));
  ImGui::PushFont(FindLauncherFont("UFC3MONS Controls"),std::clamp(unit*.42f,10.f,17.f));
  const auto keycap=[&](const Keycap& key,float x,float y,float button_height){
   ImGui::SetCursorScreenPos(ImVec2(origin.x+x,origin.y+y));
   ImGui::PushID(key.key);
   const std::string_view current(binds_[size_t(binding_action_)].data());
   const auto main=current.substr(0,current.find(','));
   const auto modifier=main.find_last_of('+');
   const auto token=main.substr(modifier==std::string_view::npos?0:modifier+1);
   if(StyledButton(key.glyph,ImVec2(pitch*key.units-gap,button_height),token==key.key))AssignMappedKey(key.key);
   if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",key.key);
   ImGui::PopID();
  };
  const auto row=[&](const auto& keys,float x,float y,bool function_keys=false){
   for(size_t i=0;i<std::size(keys);++i){
    if(function_keys&&(i==1||i==5||i==9))x+=pitch*.35f;
    keycap(keys[i],x,y,height);
    x+=pitch*keys[i].units;
   }
  };
  row(row0,0,0,true);
  row(row1,0,stride);
  row(row2,0,stride*2);
  row(row3,0,stride*3);
  row(row4,pitch*2,stride*4);
  keycap({"Space","Space",6.f},pitch*4,stride*5,height);
  const float side_x=inline_devices?pitch*15.1f:0.f;
  const float side_y=inline_devices?0.f:stride*6+gap;
  row(nav0,side_x,side_y);
  row(nav1,side_x,side_y+stride);
  row(nav2,side_x,side_y+2*stride);
  keycap({"^","Up"},side_x+pitch,side_y+3*stride,height);
  row(arrows,side_x,side_y+4*stride);

  const float mouse_x=side_x+pitch*(inline_devices?3.65f:4.2f);
  const float mouse_y=side_y+stride*.5f;
  const ImVec2 mouse(origin.x+mouse_x-3,origin.y+mouse_y-3);
  const ImVec2 mouse_end(mouse.x+pitch*3+2,mouse.y+stride*3.2f);
  auto* draw=ImGui::GetWindowDrawList();
  draw->AddRectFilled(mouse,mouse_end,IM_COL32(25,26,31,255),pitch);
  draw->AddRect(mouse,mouse_end,IM_COL32(109,111,123,255),pitch);
  keycap({L("Esq.","Left","Izq."),"LMB"},mouse_x,mouse_y,height*1.4f);
  keycap({L("Roda","Wheel","Rueda"),"MMB"},mouse_x+pitch,mouse_y,height*1.4f);
  keycap({L("Dir.","Right","Der."),"RMB"},mouse_x+2*pitch,mouse_y,height*1.4f);
  draw->AddRectFilled(ImVec2(mouse.x+pitch*1.4f,mouse.y+height*1.65f),
                      ImVec2(mouse.x+pitch*1.6f,mouse.y+height*2.12f),IM_COL32(162,164,174,255),pitch*.1f);
  ImGui::PopFont();
  ImGui::PopStyleVar();
  const float diagram_height=inline_devices?stride*6:side_y+stride*5;
  ImGui::SetCursorScreenPos(ImVec2(origin.x,origin.y+diagram_height));
  ImGui::Dummy(ImVec2(1,1));
 }

 void ButtonIcons(){
  const char* names[]={L("Automático","Automatic","Automático"),L("Teclado","Keyboard","Teclado"),"PlayStation","Xbox / Steam","Nintendo Switch"};
  graphics_options::Choice(L("Botões na tela","Buttons on screen","Botones en pantalla"),&settings_.button_icons,names,5);
  if(settings_.button_icons==button_icons::Nintendo)Muted(L("No controle do Switch, A confirma, B volta e os golpes seguem as letras dos botões.","On the Switch controller, A confirms, B goes back and strikes follow the letters on the buttons.","En el mando de Switch, A confirma, B vuelve y los golpes siguen las letras de los botones."));
  Muted(L("No Automático, o jogo mostra os botões do controle conectado ou as teclas escolhidas abaixo. Vale no Vulkan Native.",
          "Automatic shows the buttons of the connected controller, or the keys chosen below. Works in Vulkan Native.",
          "En Automático, el juego muestra los botones del mando conectado o las teclas elegidas abajo. Funciona en Vulkan Native."));
 }
 void Keyboard(){
  ButtonIcons();
  graphics_options::Toggle(L("Vibração do controle","Controller vibration","Vibración del mando"),&settings_.controller_vibration);
  graphics_options::Toggle(L("Usar teclado","Use keyboard","Usar teclado"),&settings_.keyboard);
  graphics_options::Toggle(L("Mouse no analógico direito","Mouse on right stick","Ratón en el stick derecho"),&settings_.mouse);
  graphics_options::Field(L("Sensibilidade do mouse","Mouse sensitivity","Sensibilidad del ratón"),240);ImGui::SliderFloat("##sensitivity",&settings_.sensitivity,.05f,5.f,"%.2f");
  Muted(L("Use nomes como Space, Return ou Shift+Up e separe as alternativas com vírgula. Você também pode jogar com um controle.","Use names like Space, Return or Shift+Up and separate alternatives with commas. You can also play with a controller.","Usa nombres como Space, Return o Shift+Up y separa las alternativas con comas. También puedes jugar con un mando."));
  static const char* labels_pt[]={"A / confirmar","B / voltar","X","Y","Gatilho esquerdo","Gatilho direito","LB","RB","Analógico E: cima","Analógico E: baixo","Analógico E: esquerda","Analógico E: direita","L3 (clique do analógico E)","R3 (clique do analógico D)","Analógico D: cima","Analógico D: baixo","Analógico D: esquerda","Analógico D: direita","Direcional: cima","Direcional: baixo","Direcional: esquerda","Direcional: direita","Back","Start / pausa"};
  static const char* labels_en[]={"A / confirm","B / back","X","Y","Left trigger","Right trigger","LB","RB","Left stick: up","Left stick: down","Left stick: left","Left stick: right","L3 (left stick press)","R3 (right stick press)","Right stick: up","Right stick: down","Right stick: left","Right stick: right","D-pad: up","D-pad: down","D-pad: left","D-pad: right","Back","Start / pause"};
  static const char* labels_es[]={"A / confirmar","B / volver","X","Y","Gatillo izquierdo","Gatillo derecho","LB","RB","Stick izq.: arriba","Stick izq.: abajo","Stick izq.: izquierda","Stick izq.: derecha","L3 (pulsar stick izq.)","R3 (pulsar stick der.)","Stick der.: arriba","Stick der.: abajo","Stick der.: izquierda","Stick der.: derecha","Cruceta: arriba","Cruceta: abajo","Cruceta: izquierda","Cruceta: derecha","Back","Start / pausa"};
  const auto* labels=Lang()==2?labels_es:Lang()==1?labels_en:labels_pt;
  BindingDiagram(labels);
  if(ImGui::CollapsingHeader(L("Editar atalhos em texto","Edit bindings as text","Editar atajos como texto"))){
   const float available=ImGui::GetContentRegionAvail().x;
   const int pairs=available>=675.f?2:1;
   const int rows=int(binds_.size())/pairs;
   const float input=std::clamp(available/pairs-180.f,90.f,280.f);
   if(ImGui::BeginTable("keys",2*pairs,ImGuiTableFlags_SizingFixedFit)){
    for(int row=0;row<rows;++row){
     ImGui::TableNextRow();
     for(int col=0;col<pairs;++col){
      const int i=row+col*rows;
      ImGui::TableSetColumnIndex(col*2);
      ImGui::AlignTextToFramePadding();
      ImGui::TextUnformatted(labels[i]);
      ImGui::TableSetColumnIndex(col*2+1);
      ImGui::SetNextItemWidth(input);
      ImGui::PushID(i);
      ImGui::InputText("##key",binds_[i].data(),binds_[i].size());
      ImGui::PopID();
     }
    }
    ImGui::EndTable();
   }
  }
  if(StyledButton(L("Restaurar teclas padrão","Restore default keys","Restaurar teclas predeterminadas"),ImVec2(0,34),false)){for(size_t i=0;i<binds_.size();++i)std::snprintf(binds_[i].data(),binds_[i].size(),"%s",BindDefaults[i]);}
 }
 void Cheats(){
  BeginCard("CheatsCard",ImVec2(0,0));
  CardTitle(L("Geral","General","General"),nullptr);
  graphics_options::Toggle(L("Pular vídeos de introdução (ir direto para a tela de Start)","Skip intro videos (go straight to Press Start)","Saltar videos de introducción (ir directo a la pantalla de Start)"),&settings_.skip_intro);
  Muted(L("Pula automaticamente os vídeos de abertura ao iniciar o jogo e cai direto na tela de apertar Start.","Automatically skips the opening videos on boot and lands straight on the Press Start screen.","Salta automáticamente los videos de apertura al iniciar el juego y va directo a la pantalla de pulsar Start."));
  ImGui::Spacing();
  CardTitle(L("Carreira","Career","Carrera"),nullptr);
  graphics_options::Toggle(L("Recompensa completa no treino automático","Full Training Rewards (Auto Mode)","Recompensa completa en el entrenamiento automático"),&settings_.full_training_rewards);
  Muted(L("O treino em AUTO rende o mesmo que tirar 4 estrelas no treino manual.","Training on AUTO pays the same as earning 4 stars in manual training.","Entrenar en AUTO da lo mismo que sacar 4 estrellas en el entrenamiento manual."));
  graphics_options::Toggle(L("Recompensa máxima ao aprender/aprimorar técnica (Auto)","Maximum reward for learning/improving techniques (Auto)","Recompensa máxima al aprender/mejorar técnicas (Auto)"),&settings_.full_technique_rewards);
  Muted(L("Aprender ou melhorar um golpe em AUTO rende 1000 pontos e a recompensa máxima.","Learning or improving a move on AUTO gives 1000 points and the maximum reward.","Aprender o mejorar un golpe en AUTO da 1000 puntos y la recompensa máxima."));
  graphics_options::Toggle(L("Habilidade no máximo em um treino","Max skill in one training session","Habilidad al máximo en un entrenamiento"),&settings_.max_skill_training);
  Muted(L("Uma sessão de treino leva as habilidades que ela treina até o máximo permitido pelo jogo.","One training session takes the skills it trains to the maximum the game allows.","Una sesión de entrenamiento lleva las habilidades que entrena al máximo que permite el juego."));
  graphics_options::Toggle(L("Treinar todas as habilidades de uma vez","Train every skill at once","Entrenar todas las habilidades a la vez"),&settings_.multi_skill_training);
  Muted(L("Cada sessão também melhora as habilidades que ela não treina, com o ganho do treino que melhor as desenvolve. Junto com a opção acima, tudo vai ao máximo.","Each session also improves the skills it does not train, with the gain of the activity that trains them best. With the option above, everything reaches the maximum.","Cada sesión también mejora las habilidades que no entrena, con la ganancia del entrenamiento que mejor las desarrolla. Junto con la opción de arriba, todo llega al máximo."));
  ImGui::Spacing();
  graphics_options::Toggle(L("Dinheiro em dobro (Creds ganhos nas lutas)","Double money (Creds earned from fights)","Dinero doble (Creds ganados en las peleas)"),&settings_.double_creds);
  Muted(L("Cada luta da Carreira paga o dobro de Creds, até o limite do jogo.","Each Career fight pays double Creds, up to the game's limit.","Cada pelea de la Carrera paga el doble de Creds, hasta el límite del juego."));
  Muted(session_.Running()||game_?L("O jogo está aberto: a mudança vale a partir da próxima luta ou treino automático.","The game is running: the change applies from the next fight or automatic training.","El juego está abierto: el cambio vale desde la próxima pelea o entrenamiento automático."):L("A opção fica salva e vale quando você abrir o jogo.","The option is saved and applies when you open the game.","La opción queda guardada y vale cuando abras el juego."));
  EndCard();
  ImGui::Spacing();
  SaveEditor();
 }
 // 1.13: Save Editor (RELATORIO-ALLY §12). Edits the Career fighter's CAFPRM.DAT and signs it again with the game's two
 // digests (ufc_save_editor.h, port of bancada/save-editor/ufc3_save_editor.py, accepted in game on the ROG Ally).
 std::vector<ufc::save_editor::Fighter> save_fighters_;ufc::save_editor::Fighter save_edit_;int save_index_=0;bool save_loaded_=false;
 void SaveEditorLoad(){
  namespace se=ufc::save_editor;
  const auto label=save_index_<int(save_fighters_.size())?save_fighters_[save_index_].label:std::string();
  save_fighters_=se::List(Storage(installation_.game)/"user");save_index_=0;
  bool kept=false;for(int i=0;i<int(save_fighters_.size());++i)if(save_fighters_[i].label==label){save_index_=i;kept=true;}
  // First open: the first slot with a Career fighter, not an unused slot (those keep a default name, attributes at 0).
  if(!kept)for(int i=0;i<int(save_fighters_.size());++i)if(save_fighters_[i].career){save_index_=i;break;}
  save_edit_=save_fighters_.empty()?se::Fighter{}:save_fighters_[save_index_];save_loaded_=true;
 }
 void SaveEditor(){
  namespace se=ufc::save_editor;
  BeginCard("SaveEditorCard",ImVec2(0,0));
  CardTitle(L("Save Editor","Save Editor","Editor de partidas"),L("Créditos, atributos, ações e cartel do lutador da Carreira. O launcher assina o save de novo, como o jogo faz.","Credits, attributes, actions and record of the Career fighter. The launcher signs the save again, as the game does.","Créditos, atributos, acciones y récord del luchador de la Carrera. El launcher vuelve a firmar la partida, como hace el juego."));
  if(!Ready(installation_)){Muted(L("Escolha o jogo primeiro.","Choose the game first.","Elige el juego primero."));EndCard();return;}
  if(!save_loaded_)Guard([&]{SaveEditorLoad();});
  const bool running=session_.Running()||game_;
  if(StyledButton(L("Recarregar","Reload","Recargar"),ImVec2(0,34),false))Guard([&]{SaveEditorLoad();});
  ImGui::SameLine();
  if(StyledButton(L("Verificar saves","Check saves","Verificar partidas"),ImVec2(0,34),false))Guard([&]{
   const auto check=se::VerifyAll(Storage(installation_.game)/"user");
   std::string text;char line[200];
   std::snprintf(line,sizeof line,L("%d arquivos de save conferidos, %d com assinatura inválida.","%d save files checked, %d with an invalid signature.","%d archivos de partida verificados, %d con firma inválida."),check.files,int(check.bad.size()));text=line;
   for(size_t i=0;i<check.bad.size()&&i<5;++i)text+=" "+U8(check.bad[i].parent_path().filename()/check.bad[i].filename());
   if(check.bad.size()>5)text+=" ...";
   status_.Set([text]{return text;});if(!check.bad.empty())status_error_=true;});
  if(save_fighters_.empty()){Muted(L("Nenhum lutador da Carreira nesta instalação.","No Career fighter in this installation.","Ningún luchador de la Carrera en esta instalación."));EndCard();return;}
  // The fighter's name first, so the slot is easy to tell apart; the edition/profile/slot path after it.
  auto shown=[&](const se::Fighter& f){std::string text=f.name.empty()?f.label:f.name+"  -  "+f.label;if(!f.career)text+=L("  (sem Carreira)","  (no Career)","  (sin Carrera)");return text;};
  ImGui::SetNextItemWidth(std::min(640.f,ImGui::GetContentRegionAvail().x));
  if(graphics_options::BeginFit("##save-fighter",shown(save_fighters_[save_index_]).c_str())){
   for(int i=0;i<int(save_fighters_.size());++i){bool selected=i==save_index_;ImGui::PushID(i);if(ImGui::Selectable(shown(save_fighters_[i]).c_str(),selected)){save_index_=i;save_edit_=save_fighters_[i];}ImGui::PopID();if(selected)ImGui::SetItemDefaultFocus();}
   ImGui::EndCombo();
  }
  const auto& loaded=save_fighters_[save_index_];
  if(!loaded.valid){ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(1.f,.45f,.4f,1.f));ImGui::TextWrapped("%s",L("A assinatura deste save já está inválida: o launcher não edita este lutador.","This save's signature is already invalid: the launcher does not edit this fighter.","La firma de esta partida ya no es válida: el launcher no edita este luchador."));ImGui::PopStyleColor();EndCard();return;}
  // Rog Ally test, 10/12/2026: in F1 (bigger letters) the fixed 160/110 px boxes cut the numbers (182546 showed as
  // "18254") and the rows did not line up. The boxes are now as wide as their longest number plus the -/+ buttons
  // at the current letter size, in a table, so labels and boxes line up across the two rows.
  const auto& style=ImGui::GetStyle();
  const auto box=[&](const char* widest){return ImGui::CalcTextSize(widest).x+2*style.FramePadding.x+2*(ImGui::GetFrameHeight()+style.ItemInnerSpacing.x);};
  const float big=box("00000000"),small=box("000");
  auto field=[](const char* label,int* value,int high,float width){ImGui::TableNextColumn();ImGui::AlignTextToFramePadding();ImGui::TextUnformatted(label);ImGui::TableNextColumn();ImGui::SetNextItemWidth(width);ImGui::PushID(label);ImGui::InputInt("##v",value,1,10);ImGui::PopID();*value=std::clamp(*value,0,high);};
  int credits=int(save_edit_.credits);
  if(ImGui::BeginTable("##save-record",6,ImGuiTableFlags_SizingFixedFit)){
   ImGui::TableNextRow();
   field(L("Créditos","Credits","Créditos"),&credits,int(se::MaxCredits),big);save_edit_.credits=uint32_t(credits);
   field(L("Ações","Actions","Acciones"),&save_edit_.actions,255,small);
   ImGui::TableNextRow();
   field(L("Vitórias","Wins","Victorias"),&save_edit_.wins,255,big);
   field(L("Derrotas","Losses","Derrotas"),&save_edit_.losses,255,small);
   field(L("Empates","Draws","Empates"),&save_edit_.draws,255,small);
   ImGui::EndTable();
  }
  Muted(L("O ranking da Carreira é calculado pelo jogo a partir do cartel.","The Career ranking is worked out by the game from the record.","El ranking de la Carrera lo calcula el juego a partir del récord."));
  static const char* const names[se::AttrCount][3]={
   {"Cardio","Cardio","Cardio"},{"Velocidade","Speed","Velocidad"},{"Força","Strength","Fuerza"},{"Movimentação","Footwork","Juego de pies"},
   {"Golpes em pé (ataque)","Standing Strikes (Off)","Golpes de pie (ataque)"},{"Golpes em pé (defesa)","Standing Strikes (Def)","Golpes de pie (defensa)"},
   {"Chutes em pé (ataque)","Standing Kicks (Off)","Patadas de pie (ataque)"},{"Chutes em pé (defesa)","Standing Kicks (Def)","Patadas de pie (defensa)"},
   {"Golpes no clinch (ataque)","Clinch Striking (Off)","Golpes en clinch (ataque)"},{"Golpes no clinch (defesa)","Clinch Striking (Def)","Golpes en clinch (defensa)"},
   {"Golpes no chão (ataque)","Ground Striking (Off)","Golpes en el suelo (ataque)"},{"Golpes no chão (defesa)","Ground Striking (Def)","Golpes en el suelo (defensa)"},
   {"Agarre no clinch (ataque)","Clinch Grappling (Off)","Agarre en clinch (ataque)"},{"Agarre no clinch (defesa)","Clinch Grappling (Def)","Agarre en clinch (defensa)"},
   {"Quedas (ataque)","Takedowns (Off)","Derribos (ataque)"},{"Quedas (defesa)","Takedowns (Def)","Derribos (defensa)"},
   {"Chão por cima (ataque)","Ground Top (Off)","Suelo arriba (ataque)"},{"Chão por cima (defesa)","Ground Top (Def)","Suelo arriba (defensa)"},
   {"Chão por baixo (ataque)","Ground Bottom (Off)","Suelo abajo (ataque)"},{"Chão por baixo (defesa)","Ground Bottom (Def)","Suelo abajo (defensa)"},
   {"Finalizações (ataque)","Submissions (Off)","Sumisiones (ataque)"},{"Finalizações (defesa)","Submissions (Def)","Sumisiones (defensa)"}};
  if(ImGui::BeginTable("##save-attrs",4,ImGuiTableFlags_SizingStretchProp)){
   // Names take the width of the longest one; the bars share what is left, so both halves fit the page.
   ImGui::TableSetupColumn("##n1",ImGuiTableColumnFlags_WidthFixed);ImGui::TableSetupColumn("##s1",ImGuiTableColumnFlags_WidthStretch);
   ImGui::TableSetupColumn("##n2",ImGuiTableColumnFlags_WidthFixed);ImGui::TableSetupColumn("##s2",ImGuiTableColumnFlags_WidthStretch);
   for(int row=0;row<se::AttrCount/2;++row){
    ImGui::TableNextRow();
    for(int col=0;col<2;++col){
     const int i=row*2+col;
     ImGui::TableSetColumnIndex(col*2);ImGui::AlignTextToFramePadding();ImGui::TextUnformatted(L(names[i][0],names[i][1],names[i][2]));
     ImGui::TableSetColumnIndex(col*2+1);ImGui::SetNextItemWidth(-1);ImGui::PushID(i);ImGui::SliderInt("##a",&save_edit_.attrs[i],0,100);ImGui::PopID();
    }
   }
   ImGui::EndTable();
  }
  if(StyledButton(L("Tudo em 100","All at 100","Todo a 100"),ImVec2(0,34),false))for(int& value:save_edit_.attrs)value=100;
  if(RowButton(L("Desfazer mudanças","Undo changes","Deshacer cambios"),ImVec2(0,34),false))save_edit_=loaded;
  ImGui::SameLine();
  ImGui::BeginDisabled(running);
  if(StyledButton(L("Salvar","Save","Guardar"),ImVec2(140,34),true))Guard([&]{
   const auto backup=se::Write(save_edit_,loaded,Storage(installation_.game)/"backups");
   SaveEditorLoad();
   status_.Set([backup]{return std::string(L("Save gravado e assinado. Cópia do lutador em ","Save written and signed. Fighter backup in ","Partida guardada y firmada. Copia del luchador en "))+U8(backup);});});
  ImGui::EndDisabled();
  if(running)Muted(L("Feche o jogo para salvar: ele grava o save de novo ao sair.","Close the game to save: it writes the save again when it exits.","Cierra el juego para guardar: vuelve a escribir la partida al salir."));
  else Muted(L("Antes de gravar, o launcher copia a pasta do lutador para backups/save-editor-<data>.","Before writing, the launcher copies the fighter's folder to backups/save-editor-<date>.","Antes de guardar, el launcher copia la carpeta del luchador a backups/save-editor-<fecha>."));
  EndCard();
 }
 void Saves(){
  Muted(L("Saves, cache e registros ficam na pasta do jogo. Atualizar o launcher não apaga nada disso. As preferências ficam em:","Saves, cache and logs live in the game folder. Updating the launcher does not delete them. Preferences are stored in:","Partidas, caché y registros están en la carpeta del juego. Actualizar el launcher no los borra. Las preferencias se guardan en:"));ImGui::TextWrapped("%s",U8(RegistryDirectory()/"config").c_str());
  if(Ready(installation_)){ImGui::TextWrapped("%s",U8(installation_.iso.empty()?installation_.game:installation_.iso).c_str());ImGui::TextWrapped("%s",U8(Storage(installation_.game)/"user").c_str());}
  ImGui::Spacing();
  ImGui::BeginDisabled(!Ready(installation_)||session_.Running());
  if(StyledButton(L("Abrir pasta de saves","Open saves folder","Abrir carpeta de partidas"),ImVec2(0,34),false))Guard([&]{OpenFolder(Storage(installation_.game)/"user");});
  // 10/12/2026: the backup is a ZIP with the save alone (ufc_save_backup.h): no DLC, replays, cache or config.
  if(RowButton(L("Criar backup do save (ZIP)","Back up save (ZIP)","Copia de la partida (ZIP)"),ImVec2(0,34),false))Guard([&]{auto root=Storage(installation_.game);if(!fs::is_directory(root/"user"))throw std::runtime_error(L("Esta instalação ainda não tem saves.","This installation has no saves yet.","Esta instalación aún no tiene partidas."));fs::path zip;try{zip=save_backup::Backup(root/"user",BackupFolder(),"save-"+Stamp()+".zip");}catch(const std::exception&){throw std::runtime_error(L("Não há save para copiar nesta instalação.","There is no save to back up in this installation.","No hay partida para copiar en esta instalación."));}last_backup_=zip;status_.Set([&]{char line[64];std::snprintf(line,sizeof line," (%.1f MB)",double(fs::file_size(zip))/1048576.0);return std::string(L("Backup criado em ","Backup created in ","Copia creada en "))+U8(zip)+line;});});
  if(RowButton(L("Restaurar save do ZIP...","Restore save from ZIP...","Restaurar partida desde ZIP..."),ImVec2(0,34),false)){static const SDL_DialogFileFilter filter[]={ {"ZIP","zip"} };std::error_code e;const auto folder=U8(BackupFolder());SDL_ShowOpenFileDialog(ModsSelected,new std::shared_ptr<ModPick>(restore_picker_),nullptr,filter,1,fs::is_directory(BackupFolder(),e)?folder.c_str():nullptr,false);}
  if(RowButton(L("Abrir pasta dos backups","Open backups folder","Abrir carpeta de copias"),ImVec2(0,34),false))Guard([&]{const auto folder=BackupFolder();fs::create_directories(folder);OpenFolder(folder);});
  if(RowButton(L("Limpar shaders","Clear shaders","Borrar shaders"),ImVec2(0,34),false))Guard([&]{const auto removed=ClearShaderCachePermanently(installation_.game);status_.Set([&]{return std::string(removed?L("Cache de shaders apagado definitivamente.","Shader cache permanently deleted.","Caché de shaders borrada definitivamente."):L("Nenhum cache de shaders encontrado.","No shader cache found.","No se encontró caché de shaders."));});});
  if(StyledButton(L("Abrir cache","Open cache","Abrir caché"),ImVec2(0,34),false))Guard([&]{OpenFolder(Storage(installation_.game)/"cache");});ImGui::EndDisabled();
  RestoreSave();
 }
 // Restore: the picked ZIP is checked first (only a backup made here is accepted), then a warning before replacing.
 // Visible folder beside the game folder (or beside the ISO), not the hidden storage; storage/backups when the
 // game sits where the player cannot write (for example Program Files).
 fs::path BackupFolder(){return SaveBackupFolder(installation_);}
 std::shared_ptr<ModPick> restore_picker_=std::make_shared<ModPick>();fs::path restore_zip_,last_backup_;
 void RestoreSave(){
  {std::vector<std::string> files;{std::lock_guard lock(restore_picker_->mutex);files.swap(restore_picker_->files);}
   if(!files.empty()&&Ready(installation_)&&!session_.Running())Guard([&]{
    const auto zip=Path(files.front());
    try{save_backup::Read(save_backup::ReadAll(zip));}catch(const std::exception&){throw std::runtime_error(L("Este ZIP não é um backup de save do UFC3MONS ou está corrompido.","This ZIP is not a UFC3MONS save backup or it is damaged.","Este ZIP no es una copia de partida de UFC3MONS o está dañado."));}
    restore_zip_=zip;ImGui::OpenPopup("###restore-save");});}
  if(ImGui::BeginPopupModal(L("Restaurar save###restore-save","Restore save###restore-save","Restaurar partida###restore-save"),nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
   ImGui::PushTextWrapPos(ImGui::GetFontSize()*30);
   ImGui::TextUnformatted(L("O save atual (Carreira, lutadores criados, alterações e conquistas) será substituído pelo do backup. Antes disso, o launcher guarda uma cópia do save atual em backups.","The current save (Career, created fighters, edits and achievements) will be replaced by the backup's. Before that, the launcher keeps a copy of the current save in backups.","La partida actual (Carrera, luchadores creados, cambios y logros) será reemplazada por la de la copia. Antes, el launcher guarda una copia de la partida actual en backups."));
   ImGui::TextWrapped("%s",U8(restore_zip_.filename()).c_str());ImGui::PopTextWrapPos();ImGui::Spacing();
   if(StyledButton(L("Restaurar","Restore","Restaurar"),ImVec2(140,34),true)){
    Guard([&]{const auto root=Storage(installation_.game);const auto kept=save_backup::Restore(root/"user",restore_zip_,BackupFolder(),"save-before-restore-"+Stamp()+".zip");
     status_.Set([&]{return std::string(L("Save restaurado.","Save restored.","Partida restaurada."))+(kept.empty()?std::string{}:std::string(L(" O save anterior ficou em "," The previous save is in "," La partida anterior quedó en "))+U8(kept));});});
    ImGui::CloseCurrentPopup();}
   if(RowButton(L("Cancelar","Cancel","Cancelar"),ImVec2(140,34),false))ImGui::CloseCurrentPopup();
   ImGui::EndPopup();
  }
 }
 void Registro(){
  BeginCard("LogsCard",ImVec2(0,0));
  CardTitle(L("Registro","Logs","Registros"),L("Cada sessão guarda os registros em uma pasta separada.","Each session keeps its logs in a separate folder.","Cada sesión guarda los registros en una carpeta separada."));
  ImGui::BeginDisabled(session_.Running());
  graphics_options::Toggle(L("Gravar logs no armazenamento","Save logs to storage","Guardar registros en el disco"),&settings_.write_logs);
  ImGui::EndDisabled();
  Muted(L("Ligue só para investigar um problema.","Turn on only to investigate a problem.","Actívalo solo para investigar un problema."));
  if(!measured_.empty())Muted(measured_.c_str());
  if(!last_session_.empty())Muted(last_session_.c_str());
  ImGui::Spacing();
  ImGui::BeginDisabled(!Ready(installation_));
  if(StyledButton(L("Abrir todos os registros","Open all logs","Abrir todos los registros"),ImVec2(0,34),false))Guard([&]{OpenFolder(Storage(installation_.game)/"logs");});
  ImGui::EndDisabled();
  EndCard();
  DiagnosticCard();
 }
 std::shared_ptr<FolderResult> diagnostic_picker_=std::make_shared<FolderResult>();
 fs::path diagnostic_path_;
 std::string diagnostic_preview_;
 void ExportDiagnostic(const fs::path& destination){
  const auto output=NativeResolution(settings_.native_internal);
  const std::string internal=NativeInternalLabels[std::clamp(settings_.native_internal,0,NativeInternalCount-1)];
  std::ostringstream metadata;
  const auto cpu=DetectCpu();
  const auto ram=SDL_GetSystemRAM();
  metadata<<"UFC3MONS support report\nversion="<<kDisplayVersion<<"\nbuild_id="<<BuildId
#ifdef _WIN32
          <<"\nplatform=windows"
#else
          <<"\nplatform=linux"
#endif
          <<"\ncpu="<<cpu.brand<<"\nram_mib="<<(ram>0?std::to_string(ram):diagnostic::Unavailable)
          <<'\n'<<diagnostic::DescribeVulkan()
          <<"edition="<<(installation_.game.empty()?"unavailable":(original_?"original":(reborn12_?"reborn12":"reborn11")))
          <<"\nselected_backend=native\ngame_build="<<(settings_.game_build==1?"standard":"pgo")<<"\nexecution_mode="<<(*CompatibilityReason(cpu,fs::is_regular_file(OptimizedGameBinary(bundle_,original_,reborn12_)))?"compatibility":"optimized_avx2")
          <<"\navx2_usable="<<cpu.avx2_usable()<<"\nselected_internal_resolution="<<internal
          <<"\nselected_output_resolution="<<output.width<<" x "<<output.height
          <<"\nfullscreen="<<settings_.native_fullscreen
          <<"\nfsr1="<<settings_.native_fsr1
          <<"\ntexture_filter="<<settings_.texture_filter
          <<"\nantialiasing="<<settings_.antialiasing<<"\nupscaling="<<settings_.upscaling<<"\nframe_generation="<<settings_.frame_generation<<"\ngeneration_by="<<settings_.generation_by
          <<"\npresent_mode="<<settings_.native_present_mode<<'\n';
  const auto log_root=installation_.game.empty()?fs::path{}:Storage(installation_.game)/"logs";
  auto entries=diagnostic::Collect(log_root,metadata.str());
  diagnostic_path_=diagnostic::Export(destination,kDisplayVersion,entries);
  diagnostic_preview_.clear();
  for(const auto& [name,content]:entries)diagnostic_preview_+=name+"\n"+content+"\n";
  try{AtomicText(RegistryDirectory()/"config/diagnostic-folder.txt",U8(destination));}catch(...){}
 }
 void DiagnosticCard(){
  BeginCard("DiagnosticCard",ImVec2(0,0));
  CardTitle(L("Diagnóstico de problemas","Troubleshooting","Diagnóstico de problemas"),
            L("O relatório fica no seu computador. Confira o conteúdo antes de anexar a uma issue.","The report stays on your computer. Check its contents before attaching it to an issue.","El informe queda en tu equipo. Revisa el contenido antes de adjuntarlo a una issue."));
  ImGui::BeginDisabled(Busy());
  if(StyledButton(L("Exportar relatório ZIP","Export ZIP report","Exportar informe ZIP"),ImVec2(0,34),true))Guard([&]{
   auto folder=Trim(ReadText(RegistryDirectory()/"config/diagnostic-folder.txt"));
   std::error_code error;
   if(folder.empty()||!fs::is_directory(Path(folder),error)) {
    const auto* downloads=SDL_GetUserFolder(SDL_FOLDER_DOWNLOADS);
    folder=downloads?downloads:"";
   }
   SDL_ShowOpenFolderDialog(Selected,new std::shared_ptr<FolderResult>(diagnostic_picker_),nullptr,folder.empty()?nullptr:folder.c_str(),false);
  });
  ImGui::EndDisabled();
  if(!diagnostic_path_.empty()){
   ImGui::TextWrapped("%s",U8(diagnostic_path_).c_str());
   if(StyledButton(L("Abrir pasta de destino","Open destination folder","Abrir carpeta de destino"),ImVec2(0,34),false))
    Guard([&]{OpenFolder(diagnostic_path_.parent_path());});
   if(ImGui::CollapsingHeader(L("Conferir conteúdo do ZIP","Review ZIP contents","Revisar contenido del ZIP")))
    ImGui::TextUnformatted(diagnostic_preview_.c_str());
  }
  if(StyledButton(L("Abrir issues no GitHub","Open GitHub issues","Abrir incidencias en GitHub"),ImVec2(0,34),false))
   SDL_OpenURL("https://github.com/monscriser/UFC3MONS/issues");
  EndCard();
 }
 void LoadTrophies(){
  trophy_unlocks_.reset();
  trophy_catalog_.clear();
  trophy_icons_.clear();
  trophy_read_failed_=false;
  if(!Ready(installation_))return;
  const auto edition=original_?"Original-static-v48":"Reborn-static-r9";
  const auto root=Storage(installation_.game);
  try {
   auto* runtime=game_?rex::Runtime::instance():nullptr;
   const auto user=runtime?runtime->user_data_root():root/"user"/edition;
   trophy_unlocks_=achievements::ReadUnlocks(achievements::UnlockPath(user,achievements::kTitleId))
      .value_or(achievements::Unlocks{});
   const auto catalog=(runtime?runtime->metadata_root():root/"metadata")/achievements::kCatalogFile;
   if(fs::is_regular_file(catalog)&&fs::file_size(catalog)==488986&&
      Hash(catalog)==achievements::kCatalogHash)trophy_catalog_=ReadText(catalog);
  } catch(const std::exception&) {
   trophy_read_failed_=true;
  }
 }
 void Trophies(){
  BeginCard("TrophiesCard",ImVec2(0,0));
  CardTitle(L("Troféus","Trophies","Trofeos"),nullptr);
  graphics_options::Toggle(L("Aviso na tela ao desbloquear","Show a notice when one is unlocked","Aviso en pantalla al desbloquear"),&settings_.trophy_notice);
  graphics_options::Toggle(L("Som","Sound","Sonido"),&settings_.trophy_sound);
  const char* styles[]={"UFC3MONS","Xbox 360"};int style=settings_.trophy_xbox;
  if(graphics_options::Choice(L("Estilo do aviso","Notice style","Estilo del aviso"),&style,styles,2,200))settings_.trophy_xbox=style==1;
  if(trophy_read_failed_){
   Muted(L("Não foi possível ler o progresso local.","Local progress could not be read.","No se pudo leer el progreso local."));
  }else if(!trophy_unlocks_){
   Muted(L("Escolha uma edição no Início para consultar o progresso.","Choose an edition on Home to view progress.","Elige una edición en Inicio para consultar el progreso."));
  }else if(trophy_catalog_.empty()){
   ImGui::Text(L("Desbloqueios registrados: %zu","Recorded unlocks: %zu","Desbloqueos registrados: %zu"),trophy_unlocks_->size());
   Muted(L("Abra o jogo uma vez para carregar o catálogo.","Start the game once to load the catalog.","Abre el juego una vez para cargar el catálogo."));
  }else{
   using rex::system::XLanguage;
   using rex::system::util::XdbfSection;
   const rex::system::util::XdbfGameData catalog(
       reinterpret_cast<const uint8_t*>(trophy_catalog_.data()),trophy_catalog_.size());
   const auto language=catalog.GetExistingLanguage(Lang()==2?XLanguage::kSpanish:Lang()==1?XLanguage::kEnglish:XLanguage::kPortuguese);
   const auto records=catalog.GetAchievements();
   unsigned count=0,points=0,total=0;
   for(const auto& record:records){
    total+=record.gamerscore;
    if(trophy_unlocks_->contains(record.id)){++count;points+=record.gamerscore;}
   }
   ImGui::Text(L("%u de %zu conquistas  ·  %u/%u G","%u of %zu achievements  ·  %u/%u G","%u de %zu logros  ·  %u/%u G"),
               count,records.size(),points,total);
   if(!records.empty())ImGui::ProgressBar(float(count)/float(records.size()),ImVec2(-1,0));
   const char* filters[]={L("Todas","All","Todos"),L("Desbloqueadas","Unlocked","Desbloqueados"),L("Restantes","Remaining","Restantes")};
   ImGui::SetNextItemWidth(std::max(150.f,graphics_options::ComboWidth(filters,3)));
   graphics_options::Pick("##trophy-filter",&trophy_filter_,filters,3);
   for(const auto& record:records){
    const auto entry=trophy_unlocks_->find(record.id);
    const bool unlocked=entry!=trophy_unlocks_->end();
    if((trophy_filter_==1&&!unlocked)||(trophy_filter_==2&&unlocked))continue;
    const bool secret=!unlocked&&!(uint32_t(record.flags)&0x8);
    ImGui::Separator();
    // Rog Ally test, 10/12/2026: with the controller the F1 page stopped at the filter, because the list had nothing
    // the controller can select, so it never scrolled to the last achievements. Each line is now a selectable row
    // the size of what it shows: moving down goes through the list and the page follows.
    // ROG Ally, 11/12/2026: the row is drawn after its text, so its hover colour covered the text (a red band only).
    // The text goes to channel 1 and the row to channel 0, under it.
    const ImVec2 line_start=ImGui::GetCursorScreenPos();
    auto* line_draw=ImGui::GetWindowDrawList();
    line_draw->ChannelsSplit(2);line_draw->ChannelsSetCurrent(1);
    const auto selectable_line=[&]{
     const float bottom_y=ImGui::GetItemRectMax().y;
     line_draw->ChannelsSetCurrent(0);
     ImGui::SetCursorScreenPos(line_start);ImGui::PushID(int(record.id));
     ImGui::Selectable("##trophy-line",false,ImGuiSelectableFlags_None,ImVec2(ImGui::GetContentRegionAvail().x,std::max(1.f,bottom_y-line_start.y)));
     ImGui::PopID();
     line_draw->ChannelsMerge();
    };
    if(secret){
     Muted(L("Conquista secreta","Secret achievement","Logro secreto"));
     selectable_line();
     continue;
    }
    if(texture_drawer_&&ImGui::IsRectVisible(ImVec2(44,44))){
     auto [icon,new_icon]=trophy_icons_.try_emplace(record.image_id);
     if(new_icon){
      const auto image=catalog.GetEntry(XdbfSection::kImage,record.image_id);
      if(image){
       int w=0,h=0;
       auto rgba=rex::ui::DecodeImageRGBA(image.buffer,image.size,w,h);
       if(!rgba.empty())icon->second=texture_drawer_->CreateTexture(w,h,rex::ui::ImmediateTextureFilter::kLinear,false,rgba.data());
      }
     }
     if(icon->second){
      ImGui::Image(reinterpret_cast<ImTextureID>(icon->second.get()),ImVec2(44,44));
      ImGui::SameLine();
     }
    }
    ImGui::BeginGroup();
    const auto* words=achievements::NewWords(record.id,Lang(),!original_);
    const std::string name=words?words->name:catalog.GetStringTableEntry(language,record.label_id);
    const std::string description=words?words->goal:catalog.GetStringTableEntry(language,unlocked?record.description_id:record.unachieved_id);
    ImGui::TextWrapped("%s  ·  %u G",name.c_str(),unsigned(record.gamerscore));
    if(!description.empty())Muted(description.c_str());
    if(unlocked&&entry->second){
     constexpr uint64_t epoch=11644473600;
     const uint64_t seconds=*entry->second/10000000;
     if(seconds>=epoch&&seconds-epoch<=253402300799){
      const auto time=std::chrono::sys_seconds(std::chrono::seconds(seconds-epoch));
      const auto date=std::chrono::year_month_day(std::chrono::floor<std::chrono::days>(time));
      ImGui::TextDisabled("%04d-%02u-%02u (UTC)",int(date.year()),unsigned(date.month()),unsigned(date.day()));
     }
    }
    ImGui::EndGroup();
    selectable_line();
   }
  }
  EndCard();
 }
 // Under "Set up game and DLC": a green check with the edition and whether the DLCs are in.
 void InstalledLine(){
  const bool ready=Ready(installation_);
  std::string line;
  if(ready){
   const int installed=dlc::kKnownCount-int(dlc_missing_.size());
   char text[160];
   if(dlc_missing_.empty())std::snprintf(text,sizeof text,"%s",L("jogo e todas as DLCs instalados","game and every DLC installed","juego y todos los DLC instalados"));
   else if(installed<=0)std::snprintf(text,sizeof text,"%s",L("jogo instalado, sem DLC","game installed, no DLC","juego instalado, sin DLC"));
   else std::snprintf(text,sizeof text,L("jogo e %d de %d DLCs instalados","game and %d of %d DLCs installed","juego y %d de %d DLC instalados"),installed,dlc::kKnownCount);
   line=std::string(original_?"Original":"Reborn")+": "+text;
  }else line=L("Nenhum jogo configurado.","No game set up yet.","Ningún juego configurado.");
  ImGui::Dummy(ImVec2(0,2));
  const ImVec2 p=ImGui::GetCursorScreenPos();
  auto* draw=ImGui::GetWindowDrawList();
  if(ready)FilledCheck(draw,ImVec2(p.x+8,p.y+9),8);else Warning(draw,ImVec2(p.x+8,p.y+9),8);
  ImGui::Indent(24);Muted(line.c_str());ImGui::Unindent(24);
 }
 void SettingsPage(){
  BeginCard("GameInstallation",ImVec2(0,0));
  CardTitle(L("Instalação e DLC","Installation and DLC","Instalación y DLC"),nullptr);
  ImGui::BeginDisabled(Busy());
  if(StyledButton(L("Configurar jogo e DLC","Set up game and DLC","Configurar juego y DLC"),ImVec2(0,38),!Ready(installation_)))
   OpenSetup(Ready(installation_));
  ImGui::EndDisabled();
  InstalledLine();
  EndCard();
  GameLanguage();
  BeginCard("LauncherBackground",ImVec2(0,0));
  CardTitle(L("Aparência do launcher","Launcher appearance","Apariencia del launcher"),nullptr);
  const char* backgrounds[]={L("Animado","Animated","Animado"),L("Estático","Static","Estático"),L("Leve","Light","Ligero")};
  if(graphics_options::Choice(L("Fundo da arena","Arena background","Fondo de la arena"),&settings_.launcher_background,backgrounds,3,220)){
   if(settings_.launcher_background!=0){fog_texture_.reset();tried_fog_=false;}
   if(settings_.launcher_background==2){arena_.reset();tried_arena_=false;}
  }
  EndCard();
  BeginCard("InputCard",ImVec2(0,0));
  CardTitle(L("Teclado e controle","Keyboard and controller","Teclado y mando"),nullptr);
  Keyboard();
  EndCard();
  BeginCard("SavesCard",ImVec2(0,0));
  CardTitle(L("Saves","Saves","Partidas"),nullptr);
  Saves();
  EndCard();
  BeginCard("SteamCard",ImVec2(0,0));
  CardTitle("Steam",nullptr);
  SteamButton();
  EndCard();
  Novidades();
 }
 // What changed in this version (Novidades tab).
 void Novidades(){
  BeginCard("UpdateCard",ImVec2(0,0));
  CardTitle(L("Atualizações","Updates","Actualizaciones"),
            L("Veja se há uma versão nova ou gerencie uma instalação em teste.","See if there is a new version or manage a trial installation.","Mira si hay una versión nueva o gestiona una instalación de prueba."));
  if(ManagedByRecompLauncher()){
   Muted(L("O RecompLauncher gerencia as atualizações desta instalação.",
           "RecompLauncher manages updates for this installation.",
           "RecompLauncher gestiona las actualizaciones de esta instalación."));
  }else{
   ImGui::BeginDisabled(Busy());
   if(StyledButton(L("Consultar atualização","Check for update","Buscar actualización"),ImVec2(0,0),false))
    Guard([&]{OpenUpdater(bundle_,installation_.game,kDisplayVersion,"check");});
   if(StyledButton(L("Instalar atualização","Install update","Instalar actualización"),ImVec2(0,0),false))
    Guard([&]{
#ifdef _WIN32
     if(CanWindowsInPlaceUpdate(bundle_)){update_result_="update ...";appimage_result_.clear();open_update_popup_=true;return;}
#else
     if(!RunningAppImage().empty()){update_result_="update ...";appimage_result_.clear();open_update_popup_=true;return;}
#endif
     OpenUpdater(bundle_,installation_.game,kDisplayVersion,"apply");
    });
   if(StyledButton(L("Confirmar instalação em teste","Confirm trial installation","Confirmar instalación de prueba"),ImVec2(0,0),false))
    Guard([&]{OpenUpdater(bundle_,installation_.game,kDisplayVersion,"accept");});
   if(StyledButton(L("Restaurar instalação anterior","Restore previous installation","Restaurar la instalación anterior"),ImVec2(0,0),false))
    Guard([&]{OpenUpdater(bundle_,installation_.game,kDisplayVersion,"recover");});
   ImGui::EndDisabled();
  }
  EndCard();
  BeginCard("NewsCard",ImVec2(0,0));
  CardTitle((std::string(L("Novidades da ","What's new in ","Novedades de "))+kDisplayVersion).c_str(),nullptr);
  ImGui::Spacing();
  struct Item{const char* pt;const char* en;const char* es;};
  static const Item items[]={
   {"Reborn: corrigida uma falha que podia fechar o jogo no começo de uma luta, e mais proteção contra o fechamento relatado em #43.","Reborn: fixed a fault that could close the game at the start of a fight, with more protection against the closing reported in #43.","Reborn: corregido un fallo que podía cerrar el juego al comienzo de una pelea, con más protección contra el cierre reportado en #43."},
   {"Proporções de tela: seleção de lutador, barras dos menus e placar da luta no lugar certo em 16:10, 4:3, 5:4, 21:9 e 32:9 (Vulkan Native).","Aspect ratios: fighter select, menu bars and the fight scoreboard in the right place in 16:10, 4:3, 5:4, 21:9 and 32:9 (Vulkan Native).","Relaciones de aspecto: selección de luchador, barras de los menús y marcador de la pelea en su lugar en 16:10, 4:3, 5:4, 21:9 y 32:9 (Vulkan Native)."},
   {"O mouse funciona no menu F1: abas, opções e botões respondem ao clique.","The mouse works in the F1 menu: tabs, options and buttons respond to clicks.","El ratón funciona en el menú F1: pestañas, opciones y botones responden al clic."},
   {"Pular música (R3) também funciona dentro do modo Carreira.","Skip music (R3) also works inside Career mode.","Saltar canción (R3) también funciona dentro del modo Carrera."},
   {"RecompLauncher: mods do jogo pelo carregador HMM (ModsDB.ini).","RecompLauncher: game mods through the HMM loader (ModsDB.ini).","RecompLauncher: mods del juego mediante el cargador HMM (ModsDB.ini)."},
  };


  for(auto& item:items){
   ImVec2 p=ImGui::GetCursorScreenPos();ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(p.x+6,p.y+ImGui::GetFontSize()*.55f),3.5f,ImGui::GetColorU32(kRed),12);
   ImGui::SetCursorScreenPos(ImVec2(p.x+18,p.y));ImGui::PushTextWrapPos(0);ImGui::TextWrapped("%s",L(item.pt,item.en,item.es));ImGui::PopTextWrapPos();ImGui::Spacing();
  }
  EndCard();
 }
 void LoadHeaderArt(){if(!tried_art_){tried_art_=true;logo_=LoadArt(bundle_/"ui/header-logo.png",logo_w_,logo_h_);}}
 static constexpr float kTopBar=60;
 // Branding, installed version and launcher language.
 void TopBar(ImGuiIO& io){
  auto* d=ImGui::GetWindowDrawList();auto o=ImGui::GetWindowPos();
  if(tab_!=LauncherTab::Home){
   d->AddRectFilled(o,ImVec2(o.x+io.DisplaySize.x,o.y+kTopBar),IM_COL32(14,15,18,255));
   d->AddLine(ImVec2(o.x,o.y+kTopBar),ImVec2(o.x+io.DisplaySize.x,o.y+kTopBar),IM_COL32(40,43,50,255));
  }
  LoadHeaderArt();
  // The UFC3MONS logo (ui/header-logo.png: "UFC3" white, "MONS" red, "UFC UNDISPUTED 3" under it).
  const float language_width=LanguageWidth();
  const float language_x=o.x+io.DisplaySize.x-language_width-16;
  const float update_size=ImGui::GetFrameHeight();
  const float update_x=language_x-update_size-14;
  const float version_x=update_x-ImGui::CalcTextSize(kDisplayVersion).x-8;
  const float logo_height=tab_==LauncherTab::Home?std::clamp(io.DisplaySize.x*.058f,46.f,76.f):kTopBar-14;
  if(logo_&&logo_h_>0&&logo_w_>0){
   const float scale=std::min(logo_height/logo_h_,std::max(1.f,version_x-o.x-32)/logo_w_);
   const float h=logo_h_*scale,w=logo_w_*scale,top=o.y+std::max(14.f,(kTopBar-h)*.5f);
   d->AddImage(reinterpret_cast<ImTextureID>(logo_.get()),ImVec2(o.x+16,top),ImVec2(o.x+16+w,top+h));
  }
  else{PushSize(2);d->AddText(ImVec2(o.x+22,o.y+(kTopBar-ImGui::GetFontSize())/2),IM_COL32(240,240,244,255),"UFC3MONS");ImGui::PopFont();}
  d->AddText(ImVec2(version_x,o.y+(kTopBar-ImGui::GetFontSize())*.5f),IM_COL32(235,236,240,255),kDisplayVersion);
  ImGui::SetCursorScreenPos(ImVec2(update_x,o.y+(kTopBar-update_size)*.5f));
  UpdateButton(update_size);
  ImGui::SetCursorScreenPos(ImVec2(language_x,o.y+(kTopBar-ImGui::GetFrameHeight())*.5f));
  LanguageCombo(language_width);
 }
 // Update button: one click checks; when there is a new version it asks, and on yes the updater installs it while the
 // launcher closes, then opens the new launcher.
 UpdateCheck update_check_;std::string update_result_;bool open_update_popup_=false;
 std::string crash_notice_path_,crash_notice_summary_;bool crash_notice_checked_=false;
 // Once, hidden, when the launcher opens (user, 11/12/2026): a new UFC3MONS (not under RecompLauncher, which updates
 // the game itself) and a new HD texture pack (only when one is installed). Nothing is downloaded without a click.
 UpdateCheck auto_update_,auto_textures_,appimage_update_,appimage_accept_;std::string appimage_result_;bool auto_started_=false;std::string new_version_;bool textures_new_=false;
 void AutoChecks(){
  if(!auto_started_&&prepared_){auto_started_=true;
   if(!std::getenv("UFC_TEST_LAUNCHER_TAB")&&!std::getenv("UFC_SHADERS_THEN_EXIT")){
    if(!ManagedByRecompLauncher())try{auto_update_.Start(bundle_,RegistryDirectory()/"config"/"update-auto.txt",kDisplayVersion);}catch(const std::exception&){}
#ifdef _WIN32
    // The first open of a version the launcher updated: confirms the new installation and deletes the old backup.
    if(!ManagedByRecompLauncher()&&fs::is_regular_file(bundle_.parent_path()/".ufc3mons-update"/"installed.json"))
     try{appimage_accept_.Run(bundle_,RegistryDirectory()/"config"/"update-accept.txt",{"accept-win-job",U8(bundle_.parent_path()),kDisplayVersion});}catch(const std::exception&){}
#else
    // The first open of a version the launcher updated: the old AppImage kept for going back is removed (accept-job).
    if(const auto image=RunningAppImage();!image.empty()&&fs::is_regular_file(image.parent_path()/".ufc3mons-update"/"installed.json"))
     try{appimage_accept_.Run(bundle_,RegistryDirectory()/"config"/"update-accept.txt",{"accept-job",U8(image.parent_path()),U8(image.filename()),kDisplayVersion});}catch(const std::exception&){}
#endif
    if(hd_textures::Installed(bundle_))try{auto_textures_.StartTextures(bundle_,hd_textures::Folder(bundle_),RegistryDirectory()/"config"/"textures-check.txt");}catch(const std::exception&){}
   }}
  if(auto_update_.Running()){const auto result=auto_update_.Poll();
   if(result.starts_with("update ")){new_version_=result.substr(7);
    status_.Set([v=new_version_]{char line[200];std::snprintf(line,sizeof line,L("Nova versão %s disponível: clique no botão ao lado da versão.","Version %s is available: click the button beside the version.","Nueva versión %s disponible: haz clic en el botón junto a la versión."),v.c_str());return std::string(line);});status_error_=false;}}
  if(auto_textures_.Running()){const auto result=auto_textures_.Poll();if(result=="update")textures_new_=true;}
  if(appimage_accept_.Running())appimage_accept_.Poll();
 }
 void UpdateButton(float size){
  const ImVec2 p=ImGui::GetCursorScreenPos();
  const bool checking=update_check_.Running();
  if(ImGui::InvisibleButton("##update",ImVec2(size,size))&&!checking&&!Busy())Guard([&]{
   if(ManagedByRecompLauncher()){update_result_="managed";open_update_popup_=true;return;}
   if(!new_version_.empty()){update_result_="update "+new_version_;open_update_popup_=true;return;}
   update_check_.Start(bundle_,RegistryDirectory()/"config"/"update-check.txt",kDisplayVersion);
  });
  const bool hovered=ImGui::IsItemHovered(),focused=ImGui::IsItemFocused();
  if(hovered){if(!new_version_.empty())ImGui::SetTooltip(L("Versão %s disponível","Version %s available","Versión %s disponible"),new_version_.c_str());
   else ImGui::SetTooltip("%s",checking?L("Procurando atualização...","Checking for updates...","Buscando actualizaciones..."):
                                       L("Procurar atualização","Check for updates","Buscar actualizaciones"));}
  auto* draw=ImGui::GetWindowDrawList();
  const ImVec2 c(p.x+size*.5f,p.y+size*.5f);
  draw->AddCircleFilled(c,size*.5f,hovered||focused?IM_COL32(60,22,28,235):IM_COL32(16,8,10,200),32);
  draw->AddCircle(c,size*.5f,IM_COL32(140,40,50,255),32,1.f);
  // Two arrows around a circle; they turn while the check runs.
  const float r=size*.27f,turn=checking?float(ImGui::GetTime())*5.f:0.f;
  const ImU32 ink=IM_COL32(236,236,240,255);
  for(int half=0;half<2;++half){
   const float a0=turn+half*3.14159265f+.35f,a1=a0+2.3f;
   draw->PathArcTo(c,r,a0,a1,16);draw->PathStroke(ink,0,1.8f);
   const ImVec2 tip(c.x+std::cos(a1)*r,c.y+std::sin(a1)*r);
   const ImVec2 along(-std::sin(a1),std::cos(a1)),out(std::cos(a1),std::sin(a1));
   draw->AddTriangleFilled(ImVec2(tip.x+along.x*4.5f,tip.y+along.y*4.5f),ImVec2(tip.x+out.x*3.5f-along.x*1.5f,tip.y+out.y*3.5f-along.y*1.5f),
                           ImVec2(tip.x-out.x*3.5f-along.x*1.5f,tip.y-out.y*3.5f-along.y*1.5f),ink);
  }
  if(!new_version_.empty())draw->AddCircleFilled(ImVec2(p.x+size*.86f,p.y+size*.14f),size*.17f,IM_COL32(226,35,52,255),16);  // a new version
  if(checking){const auto result=update_check_.Poll();if(!result.empty()){update_result_=result;open_update_popup_=true;}}
 }
 void AppImageUpdateBody(){
  if(appimage_update_.Running()){const auto done=appimage_update_.Poll();if(!done.empty())appimage_result_=done;}
  const std::string now=appimage_update_.Running()?appimage_update_.Peek():appimage_result_;
  if(now.empty()){
#ifdef _WIN32
   Muted(L("O launcher baixa a versão nova, extrai, confere tudo e abre o launcher novo sem abrir console. A versão antiga só é apagada depois que a nova abrir. Seus saves e preferências continuam.",
           "The launcher downloads the new version, extracts and verifies it, and opens the new launcher without a console window. The old version is only deleted after the new one opens. Your saves and preferences stay.",
           "El launcher descarga la versión nueva, la extrae, la comprueba y abre el launcher nuevo sin consola. La versión antigua solo se borra cuando abre la nueva. Tus partidas y preferencias se conservan."));
#else
   Muted(L("O launcher baixa a versão nova, confere, testa e troca o AppImage pelo novo com o mesmo nome (a Steam continua funcionando). Depois abre a versão nova. Seus saves e preferências continuam.",
           "The launcher downloads the new version, checks it, tests it and replaces the AppImage under the same name (Steam keeps working). Then the new version opens. Your saves and preferences stay.",
           "El launcher descarga la versión nueva, la comprueba, la prueba y reemplaza el AppImage con el mismo nombre (Steam sigue funcionando). Después abre la versión nueva. Tus partidas y preferencias se conservan."));
#endif
   return;}
  std::istringstream line(now);std::string stage;double done=0,total=0;line>>stage>>done>>total;
  ImGui::Spacing();
#ifdef _WIN32
  if(stage=="staged"){
   ImGui::TextWrapped("%s",L("Atualizado. Abrindo a versão nova...","Updated. Opening the new version...","Actualizado. Abriendo la versión nueva..."));
   static bool swap_started=false;
   if(!swap_started){
    swap_started=true;
    try{
     Save();
     const std::string ver=now.size()>7?Trim(now.substr(7)):"";
     LaunchWindowsSwap(bundle_,Ready(installation_)?installation_.game:fs::path{},ver);
     SDL_Event quit{};quit.type=SDL_EVENT_QUIT;SDL_PushEvent(&quit);
    }catch(const std::exception& e){
     swap_started=false;
     appimage_result_=std::string("error ")+e.what();
    }
   }
   return;}
#else
  if(stage=="ok"){
   ImGui::TextWrapped("%s",L("Atualizado. Abrindo a versão nova...","Updated. Opening the new version...","Actualizado. Abriendo la versión nueva..."));
   static bool relaunch_scheduled=false;
   if(!relaunch_scheduled){
    relaunch_scheduled=true;
    Save();
    ScheduleRelaunchAppImage(RunningAppImage());
    SDL_Event quit{};quit.type=SDL_EVENT_QUIT;SDL_PushEvent(&quit);
   }
   return;}
#endif
  if(stage=="current"){ImGui::TextWrapped(L("Você já está na versão mais recente (%s).","You have the latest version (%s).","Ya tienes la versión más reciente (%s)."),kDisplayVersion);return;}
  if(stage=="error"){
   ImGui::TextWrapped("%s",L("A atualização não terminou. Nada mudou: a versão atual continua instalada.","The update did not finish. Nothing changed: the current version is still installed.","La actualización no terminó. Nada cambió: la versión actual sigue instalada."));
   Muted(now.size()>6?now.substr(6).c_str():"");return;}
  char text[160];float fraction=0;
  if(stage=="download"&&total>0){std::snprintf(text,sizeof text,L("Baixando: %.0f / %.0f MB","Downloading: %.0f / %.0f MB","Descargando: %.0f / %.0f MB"),done/1048576,total/1048576);fraction=float(done/total);}
  else if(stage=="extract"&&total>0){std::snprintf(text,sizeof text,L("Extraindo: %.0f / %.0f","Extracting: %.0f / %.0f","Extrayendo: %.0f / %.0f"),done,total);fraction=float(done/total);}
  else if(stage=="verify"){std::snprintf(text,sizeof text,"%s",L("Conferindo os arquivos...","Verifying files...","Comprobando archivos..."));fraction=1;}
  else if(stage=="test"){std::snprintf(text,sizeof text,"%s",L("Testando a versão nova...","Testing the new version...","Probando la versión nueva..."));fraction=1;}
  else if(stage=="install"){std::snprintf(text,sizeof text,"%s",L("Instalando...","Installing...","Instalando..."));fraction=1;}
  else std::snprintf(text,sizeof text,"%s",L("Procurando a versão nova...","Looking for the new version...","Buscando la versión nueva..."));
  ImGui::ProgressBar(fraction,ImVec2(ImGui::GetFontSize()*24,0),text);
 }
 void UpdatePopup(){
  if(open_update_popup_){open_update_popup_=false;ImGui::OpenPopup("###update");}
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(18,14));
  ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(),ImGuiCond_Appearing,ImVec2(.5f,.5f));
  if(ImGui::BeginPopupModal(L("Atualização###update","Update###update","Actualización###update"),nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
   ImGui::PushTextWrapPos(ImGui::GetFontSize()*24);
   const bool available=update_result_.starts_with("update ");
   if(available){
    const auto version=update_result_.substr(7);
    if(version!="...")
     ImGui::TextWrapped(L("A versão %s está disponível. Você está na %s.","Version %s is available. You have %s.","La versión %s está disponible. Tienes la %s."),version.c_str(),kDisplayVersion);
#ifdef _WIN32
    if(CanWindowsInPlaceUpdate(bundle_)){AppImageUpdateBody();}else
#else
    if(!RunningAppImage().empty()){AppImageUpdateBody();}else
#endif
    Muted(L("Para atualizar, o launcher fecha e a atualização abre numa janela. Seus saves e preferências continuam.",
            "To update, the launcher closes and the update opens in a window. Your saves and preferences stay.",
            "Para actualizar, el launcher se cierra y la actualización se abre en una ventana. Tus partidas y preferencias se conservan."));
   }else if(update_result_=="current"){
    ImGui::TextWrapped(L("Você já está na versão mais recente (%s).","You have the latest version (%s).","Ya tienes la versión más reciente (%s)."),kDisplayVersion);
   }else if(update_result_=="managed"){
    ImGui::TextWrapped("%s",L("O RecompLauncher gerencia as atualizações desta instalação.","RecompLauncher manages updates for this installation.","RecompLauncher gestiona las actualizaciones de esta instalación."));
   }else{
    ImGui::TextWrapped("%s",L("Não foi possível procurar atualização agora. Confira a internet e tente de novo.","Could not check for updates right now. Check your connection and try again.","No se pudo buscar actualizaciones ahora. Revisa la conexión e inténtalo de nuevo."));
    if(update_result_.starts_with("error "))Muted(update_result_.substr(6).c_str());
   }
   ImGui::PopTextWrapPos();
   ImGui::Spacing();
   if(available){
    ImGui::BeginDisabled(Busy());
#ifdef _WIN32
    if(CanWindowsInPlaceUpdate(bundle_)){
     const bool working=appimage_update_.Running();
     const bool finishing=appimage_result_.starts_with("staged ");
     ImGui::BeginDisabled(working||finishing);
     if(StyledButton(appimage_result_.starts_with("error ")?L("Tentar de novo","Try again","Intentar de nuevo"):L("Atualizar agora","Update now","Actualizar ahora"),ImVec2(0,34),true))Guard([&]{
      Save();appimage_result_.clear();
      std::vector<std::string> args{"apply-win-stage",U8(bundle_.parent_path()),kDisplayVersion,U8(RegistryDirectory()/"config"/"update-apply.txt")};
      if(Ready(installation_))args.push_back(U8(Storage(installation_.game)/"game.lock"));
      appimage_update_.Run(bundle_,RegistryDirectory()/"config"/"update-apply.txt",args);
     });
     ImGui::EndDisabled();
     ImGui::SameLine();
     ImGui::BeginDisabled(working||finishing);
     if(StyledButton(L("Agora não","Not now","Ahora no"),ImVec2(0,34),false))ImGui::CloseCurrentPopup();
     ImGui::EndDisabled();
     ImGui::EndDisabled();
     ImGui::EndPopup();ImGui::PopStyleVar();return;
    }
#else
    if(const auto image=RunningAppImage();!image.empty()){
     // Linux AppImage (as SavageWindRecomp): the update runs hidden while this window shows it, then the new one opens.
     const bool working=appimage_update_.Running();
     ImGui::BeginDisabled(working||appimage_result_.starts_with("ok "));
     if(StyledButton(appimage_result_.starts_with("error ")?L("Tentar de novo","Try again","Intentar de nuevo"):L("Atualizar agora","Update now","Actualizar ahora"),ImVec2(0,34),true))Guard([&]{
      Save();appimage_result_.clear();
      std::vector<std::string> args{"apply-job",U8(image.parent_path()),U8(image.filename()),kDisplayVersion,U8(RegistryDirectory()/"config"/"update-apply.txt")};
      if(Ready(installation_))args.push_back(U8(Storage(installation_.game)/"game.lock"));
      appimage_update_.Run(bundle_,RegistryDirectory()/"config"/"update-apply.txt",args);
     });
     ImGui::EndDisabled();
     ImGui::SameLine();
     ImGui::BeginDisabled(working||appimage_result_.starts_with("ok "));
     if(StyledButton(L("Agora não","Not now","Ahora no"),ImVec2(0,34),false))ImGui::CloseCurrentPopup();
     ImGui::EndDisabled();
     ImGui::EndDisabled();
     ImGui::EndPopup();ImGui::PopStyleVar();return;
    }
#endif
    if(StyledButton(L("Atualizar agora","Update now","Actualizar ahora"),ImVec2(0,34),true))Guard([&]{
     Save();
     OpenUpdater(bundle_,Ready(installation_)?installation_.game:fs::path{},kDisplayVersion,"apply",true);
     ImGui::CloseCurrentPopup();
     SDL_Event quit{};quit.type=SDL_EVENT_QUIT;SDL_PushEvent(&quit);
    });
    ImGui::EndDisabled();
    ImGui::SameLine();
    if(StyledButton(L("Agora não","Not now","Ahora no"),ImVec2(0,34),false))ImGui::CloseCurrentPopup();
   }else if(StyledButton(L("Fechar","Close","Cerrar"),ImVec2(0,34),true))ImGui::CloseCurrentPopup();
   ImGui::EndPopup();
  }
  ImGui::PopStyleVar();
 }
 void SelectTab(LauncherTab tab){
  if(tab_==tab)return;
  tab_=tab;
  if(tab==LauncherTab::Mods)mods_loaded_=false;
  if(tab==LauncherTab::Cheats)save_loaded_=false;
  if(tab==LauncherTab::Trophies)LoadTrophies();
 }
 int NavigationColumns(float width)const{
  float minimum=0;
  for(const auto& entry:kLauncherTabs)
   minimum=std::max(minimum,ImGui::CalcTextSize(L(entry.pt,entry.en,entry.es)).x+12.f);
  const int all=int(std::size(kLauncherTabs));
  if(width>=all*minimum+(all-1)*6.f)return all;
  return width>=4*minimum+3*6.f?4:2;
 }
 void NavigationBar(ImGuiIO& io,int columns,float height){
  constexpr float margin=16,gap=6,row=38;
  auto* draw=ImGui::GetWindowDrawList();
  const auto origin=ImGui::GetWindowPos();
  const float y=origin.y+io.DisplaySize.y-height;
  draw->AddRectFilled(ImVec2(origin.x,y),ImVec2(origin.x+io.DisplaySize.x,y+height),IM_COL32(16,17,21,255));
  draw->AddLine(ImVec2(origin.x,y),ImVec2(origin.x+io.DisplaySize.x,y),IM_COL32(40,43,50,255));
  const float width=std::max(1.f,(io.DisplaySize.x-2*margin-(columns-1)*gap)/columns);
  for(int i=0;i<std::size(kLauncherTabs);++i){
   const auto& entry=kLauncherTabs[i];
   ImGui::SetCursorScreenPos(ImVec2(origin.x+margin+(i%columns)*(width+gap),y+8+(i/columns)*(row+gap)));
   ImGui::PushID(i);
   if(StyledButton(L(entry.pt,entry.en,entry.es),ImVec2(width,row),tab_==entry.tab))SelectTab(entry.tab);
   ImGui::PopID();
  }
 }
 float fog_phase_=0.f;
 std::unique_ptr<rex::ui::ImmediateTexture> fog_texture_;
 bool tried_fog_=false;
 void DrawHomeFog(ImGuiIO& io,ImDrawList* draw,ImVec2 origin,float height){
  if(!arena_||settings_.launcher_background!=0||session_.Running())return;
  auto* focused=SDL_GetKeyboardFocus();
  const bool animate=focused&&!io.AppFocusLost&&
                     !(SDL_GetWindowFlags(focused)&SDL_WINDOW_MINIMIZED);
  if(!tried_fog_){
   tried_fog_=true;
   constexpr int width=128,rows=32;
   std::array<uint8_t,width*rows*4> pixels{};
   for(int y=0;y<rows;++y)for(int x=0;x<width;++x){
    const float u=(x+.5f)/width,v=(y+.5f)/rows;
    const float fade=std::sin(u*3.14159265f)*std::sin(v*3.14159265f);
    const float folds=(.50f+.22f*std::sin(u*33.f+v*12.f)+.13f*std::sin(u*59.f-v*17.f))*
                      (.80f+.20f*std::sin(u*12.f-v*16.f));
    auto* pixel=pixels.data()+4*(y*width+x);
    pixel[0]=pixel[1]=pixel[2]=220;
    pixel[3]=uint8_t(255.f*fade*folds);
   }
   fog_texture_=texture_drawer_->CreateTexture(width,rows,rex::ui::ImmediateTextureFilter::kLinear,false,pixels.data());
  }
  if(!fog_texture_)return;
  if(animate)fog_phase_=std::fmod(fog_phase_+std::clamp(io.DeltaTime,0.f,.05f)/24.f,1.f);
  const float tick=std::floor(fog_phase_*720.f)/720.f;
  draw->PushClipRect(origin,ImVec2(origin.x+io.DisplaySize.x,origin.y+height),true);
  for(int layer=0;layer<3;++layer){
   const float phase=std::fmod(tick+float(layer)*.3333333f,1.f);
   const float fade=std::sin(phase*3.14159265f);
   const float width=io.DisplaySize.x*(.49f+.055f*layer);
   const float left=origin.x+io.DisplaySize.x*(-.62f+1.65f*phase);
   const float top=origin.y+height*(.64f+layer*.037f);
   const float thickness=height*(.10f+layer*.009f);
   draw->AddImage(reinterpret_cast<ImTextureID>(fog_texture_.get()),ImVec2(left,top),
                  ImVec2(left+width,top+thickness),ImVec2(0,0),ImVec2(1,1),
                  IM_COL32(212,219,229,int((115-14*layer)*fade*fade)));
  }
  draw->PopClipRect();
 }

 void HomeBackdrop(ImGuiIO& io,float bottom){
  if(!tried_arena_&&settings_.launcher_background!=2&&!session_.Running()){
   tried_arena_=true;
   arena_=LoadArt(bundle_/"ui/launcher-arena.png",arena_w_,arena_h_);
  }
  if(!tried_home_gpu_){
   tried_home_gpu_=true;
   try{
    std::istringstream report(diagnostic::DescribeVulkan());
    for(std::string line;std::getline(report,line);){
     constexpr std::string_view key="gpu_0_model=";
     if(line.starts_with(key)&&line.substr(key.size())!="unavailable")home_gpu_=line.substr(key.size());
    }
   }catch(const std::exception&){}
  }
  const ImVec2 origin=ImGui::GetWindowPos();
  const ImVec2 end(origin.x+io.DisplaySize.x,origin.y+bottom);
  auto* draw=ImGui::GetWindowDrawList();
  if(arena_&&io.DisplaySize.x>0&&bottom>0&&arena_w_>0&&arena_h_>0){
   const float view_aspect=io.DisplaySize.x/bottom,image_aspect=float(arena_w_)/float(arena_h_);
   const float half_u=.5f*std::min(1.f,view_aspect/image_aspect);
   const float half_v=.5f*std::min(1.f,image_aspect/view_aspect);
   draw->AddImage(reinterpret_cast<ImTextureID>(arena_.get()),origin,end,
                  ImVec2(.5f-half_u,.5f-half_v),ImVec2(.5f+half_u,.5f+half_v));
  }
  DrawHomeFog(io,draw,origin,bottom);
  const auto dark=IM_COL32(7,7,9,255);
  const auto clear=IM_COL32(7,7,9,0);
  draw->AddRectFilledMultiColor(origin,ImVec2(end.x,origin.y+118),
                               IM_COL32(7,7,9,202),IM_COL32(7,7,9,202),clear,clear);
  draw->AddRectFilledMultiColor(ImVec2(origin.x,origin.y+bottom*.55f),end,clear,clear,dark,dark);
 }

 bool HomePlayButton(const char* label,float width,bool enabled){
  constexpr float height=54.f,slant=16.f;
  auto* draw=ImGui::GetWindowDrawList();
  const ImVec2 p=ImGui::GetCursorScreenPos();
  ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(0,0,0,0));
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered,ImVec4(0,0,0,0));
  ImGui::PushStyleColor(ImGuiCol_ButtonActive,ImVec4(0,0,0,0));
  ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize,0);
  const bool pressed=ImGui::Button("###home-play",ImVec2(width,height));
  ImGui::PopStyleVar();
  ImGui::PopStyleColor(3);
  const auto color=!enabled?IM_COL32(109,20,25,255):
   ImGui::IsItemActive()?IM_COL32(156,5,13,255):
   ImGui::IsItemHovered()?IM_COL32(245,24,36,255):IM_COL32(204,10,20,255);
  const ImVec2 corners[]={ImVec2(p.x+slant,p.y),ImVec2(p.x+width,p.y),
                          ImVec2(p.x+width-slant,p.y+height),ImVec2(p.x,p.y+height)};
  draw->AddConvexPolyFilled(corners,4,color);
  if(ImGui::IsItemFocused())draw->AddPolyline(corners,4,IM_COL32_WHITE,ImDrawFlags_Closed,2.f);
  const auto size=ImGui::CalcTextSize(label);
  const float x=p.x+(width-size.x-22.f)*.5f,y=p.y+height*.5f;
  const auto ink=enabled?IM_COL32_WHITE:IM_COL32(206,187,189,255);
  draw->AddTriangleFilled(ImVec2(x,y-8),ImVec2(x+13,y),ImVec2(x,y+8),ink);
  draw->AddText(ImVec2(x+22,y-size.y*.5f),ink,label);
  return pressed;
 }

 void Footer(ImGuiIO& io,bool running,float top){
  auto* draw=ImGui::GetWindowDrawList();const auto window=ImGui::GetWindowPos();
  const ImVec2 origin=window;
  const bool ok=Ready(installation_)&&Missing().empty()&&!status_error_;
  const bool home=tab_==LauncherTab::Home;
  const float play_width=std::clamp(io.DisplaySize.x*.23f,110.f,245.f);
  const float play_x=io.DisplaySize.x-play_width-24;
  if(tab_==LauncherTab::Home){
   const bool ready=Ready(installation_);
   // The first game of a build compiles the shaders first (JOGAR, or Linux --play): said here too, with the count.
   const bool compiling=running&&precompiling_;
   if(compiling)PollPrecompile();
   const char* headline=compiling?L("Compilando os shaders para a sua placa","Compiling the shaders for your GPU","Compilando los shaders para tu tarjeta"):
     ok?L("Pronto para jogar","Ready to play","Listo para jugar"):
     (ready?L("Arquivos pendentes","Files needed","Archivos pendientes"):
            L("Instalação pendente","Set up the game","Configura el juego"));
   const float size=ImGui::GetFontSize();
   const float tw=ImGui::CalcTextSize(headline).x;
   const float cx=std::max(float(io.DisplaySize.x*.50f),float(33+tw*.5f));
   const float y=origin.y+top+4;
   if(ok)FilledCheck(draw,ImVec2(origin.x+cx-tw*.5f-16,y+size*.5f),9);
   else Warning(draw,ImVec2(origin.x+cx-tw*.5f-16,y+size*.5f),9);
   draw->AddText(ImVec2(origin.x+cx-tw*.5f,y),IM_COL32(245,245,247,255),headline);
   const auto output=NativeResolution(settings_.native_internal);
   std::string line=std::to_string(output.height)+"p  |  "+(settings_.game_build==1?"STANDARD":"PGO");
   if(compiling){char count[160];
    if(precompile_total_)std::snprintf(count,sizeof count,L("Só na primeira vez: %d de %d (%d%%)","First time only: %d of %d (%d%%)","Solo la primera vez: %d de %d (%d%%)"),precompile_done_,precompile_total_,precompile_done_*100/precompile_total_);
    else std::snprintf(count,sizeof count,"%s",L("Só na primeira vez...","First time only...","Solo la primera vez..."));
    line=count;}
   else if(!ready)line=L("Configurações > Instalação e DLC","Settings > Installation and DLC","Ajustes > Instalación y DLC");
   else if(!home_gpu_.empty())line+="  |  "+home_gpu_;
   const float sw=ImGui::CalcTextSize(line.c_str()).x;
   const float right=window.x+play_x-14;
   const float info_left=std::max(window.x+24.f,std::min(window.x+cx-sw*.5f,right-sw));
   draw->PushClipRect(ImVec2(info_left,y+size+6),ImVec2(right,y+size*2+9),true);
   draw->AddText(ImVec2(info_left,y+size+6),IM_COL32(209,209,216,255),line.c_str());
   draw->PopClipRect();
   if(status_error_&&ImGui::IsMouseHoveringRect(ImVec2(origin.x+cx-tw*.5f-25,y),
                                               ImVec2(origin.x+cx+tw*.5f,y+size)))ImGui::SetTooltip("%s",status_.c_str());
  }else{

   draw->AddLine(ImVec2(origin.x+24,origin.y+top),ImVec2(window.x+io.DisplaySize.x-24,origin.y+top),IM_COL32(40,43,50,255));
   if(ok)FilledCheck(draw,ImVec2(origin.x+34,origin.y+top+37),14);else Warning(draw,ImVec2(origin.x+34,origin.y+top+37),14);
  ImGui::SetCursorScreenPos(ImVec2(origin.x+58,origin.y+top+12));
  ImGui::BeginChild("Status",ImVec2(std::max(1.f,play_x-58-16),52),ImGuiChildFlags_None,ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoBackground);
  std::string compiling;
  if(running&&precompiling_){PollPrecompile();char line[240];
   if(precompile_total_)std::snprintf(line,sizeof line,L("Compilando os shaders para a sua placa (só na primeira vez): %d de %d.","Compiling the shaders for your GPU (first time only): %d of %d.","Compilando los shaders para tu tarjeta (solo la primera vez): %d de %d."),precompile_done_,precompile_total_);
   else std::snprintf(line,sizeof line,"%s",L("Compilando os shaders para a sua placa (só na primeira vez)...","Compiling the shaders for your GPU (first time only)...","Compilando los shaders para tu tarjeta (solo la primera vez)..."));
   compiling=line;}
  const std::string text=running&&precompiling_?compiling:running?L("Partida aberta. Ao terminar, feche a janela do jogo.","Match open. When you finish, close the game window.","Partida abierta. Al terminar, cierra la ventana del juego."):(status_.empty()&&!Ready(installation_)?std::string(SourcePrompt()):static_cast<const std::string&>(status_));
  // Centred on the status icon (top+37): the child spans top+12..top+64.
  {const float wrap=ImGui::GetContentRegionAvail().x;const float th=ImGui::CalcTextSize(text.c_str(),nullptr,false,wrap).y;ImGui::SetCursorPosY(std::max(0.f,(52-th)/2-1));}
  ImGui::TextWrapped("%s",text.c_str());ImGui::EndChild();
  }
  ImGui::SetCursorScreenPos(ImVec2(window.x+play_x,origin.y+top+8));
  const bool can_play=!running&&!Preparing()&&!DlcBusy()&&prepared_&&Ready(installation_)&&Missing().empty();
  ImGui::BeginDisabled(!can_play);
  if(home)PushDisplay(28.f);else PushSize(1);
  const char* play_label=L("JOGAR","PLAY","JUGAR");
  if(home?HomePlayButton(play_label,play_width,can_play):StyledButton(play_label,ImVec2(play_width,46),true))Guard([&]{StartGame();});
  ImGui::PopFont();ImGui::EndDisabled();
  ImGui::SetCursorScreenPos(ImVec2(window.x+play_x,origin.y+top+65));
  ImGui::PushTextWrapPos(play_x+play_width);
  Muted(L("No jogo: F1 ou Start + Select (3 s)",
          "In game: F1 or Start + Select (3 s)",
          "En el juego: F1 o Start + Select (3 s)"));
  ImGui::PopTextWrapPos();
 }
 void SyncLanguage(){
  UiEnglish()=Lang()!=0;
  if(Lang()!=saved_lang_){saved_lang_=Lang();settings_.ui_language=Lang()==0?0:1;Guard([&]{AtomicText(LanguageFile(),"language="+std::to_string(Lang())+"\n");});}
 }
#include "ufc_game_menu.h"
 void OnDraw(ImGuiIO& io)override{
  if(game_){GameMenu(io);return;}
  KeepLauncherOnScreen();
  io.ConfigFlags|=ImGuiConfigFlags_NavEnableKeyboard|ImGuiConfigFlags_NavEnableGamepad;
  // 05/12/2026: after minimizing and restoring, the buttons could stop answering. The click on the title bar
  // or taskbar reached ImGui as "button down" and the "up" was lost while the window was away, so ImGui kept
  // waiting for a release. Whenever the window loses or regains focus, every button and key starts released.
  {const bool focused=SDL_GetKeyboardFocus()!=nullptr&&!io.AppFocusLost;
   if(focused!=had_focus_){
    for(int button=0;button<ImGuiMouseButton_COUNT;++button)io.AddMouseButtonEvent(button,false);
    io.ClearInputKeys();
    had_focus_=focused;
   }}
  gamepad_.Update(io,!Busy()&&picking_source_==-1);
  SyncLanguage();
  // Test only (UFC_TEST_AUTOSTART_PRECOMPILE=1): start the pre-compile once, for screenshots without clicks.
  {static bool started=false;if(!started&&std::getenv("UFC_TEST_AUTOSTART_PRECOMPILE")&&Ready(installation_)&&prepared_&&!Busy()){started=true;Guard([&]{StartPrecompile();});}}
  AutoChecks();
  // Linux --play, first game of a build (launcher_entry.cpp): only the shaders, with this window's progress, then close.
  // Nothing to do, or not started within 30 s: close too, and the front door runs the hidden compile.
  if(static const bool shaders_only=std::getenv("UFC_SHADERS_THEN_EXIT")!=nullptr;shaders_only){
   static bool started=false;static const auto opened=std::chrono::steady_clock::now();
   if(!started&&Ready(installation_)&&prepared_&&!Busy()){started=true;Guard([&]{StartPrecompile();});if(!precompiling_)std::_Exit(0);}
   else if(!started&&std::chrono::steady_clock::now()-opened>std::chrono::seconds(30))std::_Exit(3);
  }
  if(Preparing()&&preparation_.wait_for(std::chrono::seconds(0))==std::future_status::ready){Guard([&]{auto game=preparation_.get();UseFolder(game);Prepare();});}
  if(picking_source_!=-1){
   std::string chosen;
   bool finished=false;
   {std::lock_guard lock(picker_->mutex);finished=picker_->finished;if(finished)chosen.swap(picker_->chosen);}
   if(finished){
    const int requested=picking_source_;
    picking_source_=-1;
    if(requested==source_index_&&!chosen.empty()&&!Busy())Guard([&]{SelectSource(Path(chosen));});
   }
  }
  {std::vector<std::string> files;{std::lock_guard lock(mod_picker_->mutex);files.swap(mod_picker_->files);}
   if(!files.empty()&&Ready(installation_)){std::string added;Guard([&]{for(auto& f:files){auto relative=AddMod(installation_.game,Path(f));if(!added.empty())added+=", ";added+=ModKey(relative);}status_.Set([&]{return std::string(std::string(L("Mod adicionado: ","Mod added: ","Mod añadido: "))+added);});});mods_loaded_=false;}}
  if(picking_dlc_){
   std::string chosen;
   {
    std::lock_guard lock(dlc_picker_->mutex);
    if(dlc_picker_->finished){
     dlc_picker_->finished=false;
     picking_dlc_=false;
     chosen.swap(dlc_picker_->chosen);
    }
   }
   if(!chosen.empty())Guard([&]{StartDlc(Path(chosen));});
  }
  {std::string chosen;{std::lock_guard lock(diagnostic_picker_->mutex);chosen.swap(diagnostic_picker_->chosen);}
   if(!chosen.empty()&&!Busy())Guard([&]{ExportDiagnostic(Path(chosen));});}
  if(DlcBusy()&&dlc_job_.wait_for(std::chrono::seconds(0))==std::future_status::ready){
   Guard([&]{auto report=dlc_job_.get();status_.Set([&]{char line[160];std::snprintf(line,sizeof line,L("DLC: %d instalada(s), %d já estava(m) instalada(s).","DLC: %d installed, %d already installed.","DLC: %d instalado(s), %d ya estaba(n) instalado(s)."),report.installed,report.already);return std::string(line);});});
   if(dlc_job_.valid())dlc_job_={};RefreshDlc();
  }
  bool running=session_.Running();
  if(previous_running_&&!running){
   if(tab_==LauncherTab::Trophies)LoadTrophies();
   last_session_=session_.Directory().empty()?std::string{}:U8(session_.Directory());
   double fps=session_.Directory().empty()?-1:MeasuredFps(session_.Directory());
   measured_.Set([&]{char line[200];
   if(fps>0)std::snprintf(line,sizeof line,L("Taxa recente registrada: %.1f FPS (pode incluir menus).","Recent logged rate: %.1f FPS (may include menus).","Tasa reciente registrada: %.1f FPS (puede incluir menús)."),fps);
   else std::snprintf(line,sizeof line,"%s",L("Ative os logs para registrar a próxima sessão. Cada sessão usa uma pasta separada.","Enable logs to record the next session. Each session uses a separate folder.","Activa los registros para guardar la próxima sesión. Cada sesión usa una carpeta separada."));
   return std::string(line);});
   if(precompiling_){precompiling_=false;
    // Stamped also when it failed: the game works without it, and the next JOGAR is not held up again.
    MarkShadersDone(bundle_,installation_.game);
    std::string state;int done=0,total=0;
    const bool ok=NativePrecompileProgress(installation_.game,done,total,state)&&state=="done";const int created=done;
    if(ok){status_.Set([&]{char line[220];std::snprintf(line,sizeof line,L("Shaders prontos: %d efeitos compilados para a sua placa.","Shaders ready: %d effects compiled for your GPU.","Shaders listos: %d efectos compilados para tu tarjeta."),created);return std::string(line);});status_error_=false;}
    else{status_.Set([&]{return std::string(L("A compilação dos shaders não terminou; o jogo funciona normalmente sem ela.","Compiling the shaders did not finish; the game works normally without it.","La compilación de los shaders no terminó; el juego funciona normalmente sin ella."));});status_error_=true;}
    if(std::getenv("UFC_SHADERS_THEN_EXIT"))std::_Exit(ok?0:4);
    if(play_after_precompile_){play_after_precompile_=false;Guard([&]{StartGame();});running=session_.Running();}
   }else if(session_.ExitCode()==NativeInitializationFailed){
    status_.Set([&]{return std::string(L("O Vulkan Native não iniciou. Atualize o driver da placa de vídeo ou use o modo seguro na aba Gráficos.",
              "Vulkan Native could not start. Update the graphics driver or use safe mode in the Graphics tab.",
              "Vulkan Native no pudo iniciar. Actualiza el controlador gráfico o usa el modo seguro en la pestaña Gráficos."));});
    status_error_=true;
   }else{
   // The in-game menu saves the same preferences.
   {Settings disk=settings_;
    try{disk.Load(installation_.game);if(disk.Text()!=saved_){settings_=disk;CopySettings();saved_=settings_.Text();saved_cheats_=CheatsText(settings_);}}catch(...){}}
   std::error_code restart_error;
   if(fs::remove(RestartFile(),restart_error)&&session_.ExitCode()==0){
    Guard([&]{session_.Start(bundle_,installation_,settings_);status_.Set([&]{return std::string(L("Jogo iniciado.","Game started.","Juego iniciado."));});});
    running=session_.Running();
   }else status_.Set([&]{return std::string(session_.ExitCode()==0?L("Jogo fechado.","Game closed.","Juego cerrado."):(session_.Directory().empty()?L("O jogo terminou com erro. Ative os logs para investigar uma próxima sessão.","The game ended with an error. Enable logs to investigate a future session.","El juego terminó con un error. Activa los registros para investigar una próxima sesión."):L("O jogo terminou com erro. Os registros foram preservados.","The game ended with an error. Logs were kept.","El juego terminó con un error. Los registros se conservaron.")));});
   }
  }
  previous_running_=running;
  // Autosave: any change is written at once, also while the game runs (Rog Ally test, 10/12/2026: changes made
  // with the game open were never written). The save merges with what the in-game menu wrote, and once a second
  // the launcher picks up what F1 saved, so the two never undo each other.
  SyncBinds();
  {auto now=settings_.Text();
   if(now!=saved_)Guard([&]{settings_.Save(installation_.game);if(settings_.Text()!=now)CopySettings();saved_=settings_.Text();});
   else if(ImGui::GetTime()-settings_checked_>1.0){
    settings_checked_=ImGui::GetTime();
    try{if(settings_.Refresh(installation_.game)){CopySettings();saved_=settings_.Text();}}catch(...){}
   }}
  // Cheats are read by the running game from cheats.ini, so they are written even while it runs.
  {auto cheats=CheatsText(settings_);if(cheats!=saved_cheats_){Guard([&]{AtomicText(CheatsFile(),cheats);saved_cheats_=cheats;});}}
  if(static const bool shaders_only=std::getenv("UFC_SHADERS_THEN_EXIT")!=nullptr;shaders_only){
   if(precompiling_)PollPrecompile();
   ImGui::SetNextWindowPos(ImVec2(0,0),ImGuiCond_Always);
   ImGui::SetNextWindowSize(io.DisplaySize,ImGuiCond_Always);
   ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,0);
   ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(0,0));
   ImGui::PushStyleColor(ImGuiCol_WindowBg,ImVec4(.055f,.063f,.078f,1));
   if(ImGui::Begin("##ShaderProgressOnly",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoSavedSettings)){
    auto* draw=ImGui::GetWindowDrawList();
    const float cw=std::min(620.f,io.DisplaySize.x-24.f),ch=166.f;
    const ImVec2 p((io.DisplaySize.x-cw)*.5f,(io.DisplaySize.y-ch)*.5f);
    draw->AddRectFilled(p,ImVec2(p.x+cw,p.y+ch),IM_COL32(19,22,26,255),4.f);
    draw->AddRect(p,ImVec2(p.x+cw,p.y+ch),IM_COL32(46,51,61,255),4.f);
    draw->AddRectFilled(ImVec2(p.x+1,p.y+1),ImVec2(p.x+cw-1,p.y+5),IM_COL32(226,35,52,255));
    ImGui::SetCursorScreenPos(ImVec2(p.x+28,p.y+22));
    PushSize(2);ImGui::TextColored(ImVec4(.96f,.96f,.97f,1),"UFC3MONS");ImGui::PopFont();
    ImGui::SetCursorScreenPos(ImVec2(p.x+28,p.y+56));
    ImGui::TextColored(ImVec4(.77f,.79f,.84f,1),"%s",L("Compilando os shaders para a sua placa (só na primeira vez)","Compiling the shaders for your GPU (first time only)","Compilando los shaders para tu tarjeta (solo la primera vez)"));
    const ImVec2 bar_min(p.x+28,p.y+96),bar_max(p.x+cw-28,p.y+114);
    draw->AddRectFilled(bar_min,bar_max,IM_COL32(28,32,42,255),3.f);
    const float bw=bar_max.x-bar_min.x;
    if(precompile_total_>0){
     const float frac=std::clamp(float(precompile_done_)/float(precompile_total_),0.f,1.f);
     draw->AddRectFilled(bar_min,ImVec2(bar_min.x+bw*frac,bar_max.y),IM_COL32(226,35,52,255),3.f);
    }else{
     const float seg=bw*.25f,pos=std::fmod(float(ImGui::GetTime())*220.f,bw+seg)-seg;
     const float x0=std::max(bar_min.x,bar_min.x+pos),x1=std::min(bar_max.x,bar_min.x+pos+seg);
     if(x1>x0)draw->AddRectFilled(ImVec2(x0,bar_min.y),ImVec2(x1,bar_max.y),IM_COL32(226,35,52,255),3.f);
    }
    char count[160];
    if(precompile_total_>0)std::snprintf(count,sizeof count,L("%d de %d (%d%%)","%d of %d (%d%%)","%d de %d (%d%%)"),precompile_done_,precompile_total_,precompile_done_*100/precompile_total_);
    else std::snprintf(count,sizeof count,"...");
    const float tw=ImGui::CalcTextSize(count).x;
    ImGui::SetCursorScreenPos(ImVec2(bar_max.x-tw,p.y+122));
    ImGui::TextColored(ImVec4(.60f,.64f,.70f,1),"%s",count);
   }
   ImGui::End();
   ImGui::PopStyleColor();
   ImGui::PopStyleVar(2);
   return;
  }
  // Ally fix: the launcher was laid out for ~1350x990; in a smaller window (Steam Deck/Ally game mode,
  // a small desktop window) the fixed 16/21/28 px fonts looked too big and text spilled out of the
  // boxes. Fonts now shrink with the window (never grow, never below 78%). Boxes keep their sizes, so
  // smaller text can only fit better.
  // 05/12/2026: never above 100% (maximized, the letters grew 35% and spilled out of the controls).
  ImGui::GetStyle().FontScaleMain=std::clamp(std::min(io.DisplaySize.x/1100.f,io.DisplaySize.y/720.f),.82f,1.f);
  g_sections=true;
  ImGui::SetNextWindowPos(ImVec2(0,0),ImGuiCond_Always);ImGui::SetNextWindowSize(io.DisplaySize,ImGuiCond_Always);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,0);ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(0,0));ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,ImVec2(10,8));
  ImGui::PushStyleColor(ImGuiCol_WindowBg,ImVec4(.047f,.051f,.063f,1));
  // Theme from the layout: dark fields, red accents (instead of ImGui's default blue).
  ImGui::PushStyleColor(ImGuiCol_FrameBg,ImVec4(.11f,.12f,.15f,1));ImGui::PushStyleColor(ImGuiCol_FrameBgHovered,ImVec4(.16f,.17f,.21f,1));ImGui::PushStyleColor(ImGuiCol_FrameBgActive,ImVec4(.20f,.21f,.26f,1));
  ImGui::PushStyleColor(ImGuiCol_TitleBgActive,ImVec4(.45f,.07f,.11f,1));ImGui::PushStyleColor(ImGuiCol_Header,ImVec4(.45f,.08f,.12f,1));ImGui::PushStyleColor(ImGuiCol_HeaderHovered,ImVec4(.60f,.11f,.16f,1));
  ImGui::PushStyleColor(ImGuiCol_SliderGrab,kRed);ImGui::PushStyleColor(ImGuiCol_PopupBg,ImVec4(.07f,.075f,.09f,.98f));ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg,ImVec4(0,0,0,.55f));
  ImGui::Begin("###ufc_setup",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse);
  ImGui::PushFont(nullptr,18.f);
  const int columns=NavigationColumns(std::max(1.f,io.DisplaySize.x-32));
  const float navigation_height=16+44*(8/columns)-6;
  const float footer_top=io.DisplaySize.y-navigation_height-102;
  HomeBackdrop(io,io.DisplaySize.y-(!setup_open_?navigation_height:0));
  if(!setup_open_)TopBar(io);
  const float side=std::clamp(io.DisplaySize.x*.027f,12.f,24.f);
  ImGui::SetCursorPos(ImVec2(side,kTopBar+18));
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,ImVec2(10,7));
  const bool showing_setup=setup_open_;
  if(showing_setup){SetupScreen(io);TopBar(io);}
  else if(tab_==LauncherTab::Home)Home(io,footer_top);
  else{
  ImGui::PushID(static_cast<int>(tab_));
  const float panel_width=std::max(1.f,std::min(io.DisplaySize.x-2*side,io.DisplaySize.x*.75f));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(18,14));
  ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding,8);
  ImGui::PushStyleColor(ImGuiCol_ChildBg,ImVec4(.035f,.038f,.045f,.98f));
  ImGui::BeginChild("LauncherBody",ImVec2(panel_width,std::max(1.f,footer_top-kTopBar-28)),
                    ImGuiChildFlags_AlwaysUseWindowPadding);
  ImGui::PopStyleColor();
  ImGui::PopStyleVar(2);
  const auto& caption=kLauncherTabs[static_cast<int>(tab_)];
  PushDisplay(28.f);
  ImGui::TextUnformatted(L(caption.pt,caption.en,caption.es));
  ImGui::PopFont();
  ImGui::Dummy(ImVec2(0,6));
  switch(tab_){
   case LauncherTab::Home:break;
   case LauncherTab::Graphics:Video();break;
   case LauncherTab::Cheats:Cheats();break;
   case LauncherTab::Trophies:Trophies();break;
   case LauncherTab::Mods:Mods();break;
   case LauncherTab::Settings:SettingsPage();break;
   case LauncherTab::Diagnostic:Registro();break;
  }
  ImGui::EndChild();
  ImGui::PopID();
  }
  if(!showing_setup&&!setup_open_){
   Footer(io,running,footer_top);
   NavigationBar(io,columns,navigation_height);
  }
  ImGui::PopStyleVar();
  NativeNotice();
  CrashNotice();
  UpdatePopup();
  ImGui::PopFont();
  ImGui::End();ImGui::PopStyleColor(10);ImGui::PopStyleVar(3);
 }
 public:
 ~Launcher()override{if(preparation_.valid())preparation_.wait();if(dlc_job_.valid())dlc_job_.wait();}
 Launcher(rex::ui::ImGuiDrawer* drawer,rex::ui::ImmediateDrawer* texture_drawer,fs::path bundle):ImGuiDialog(drawer),texture_drawer_(texture_drawer),bundle_(std::move(bundle)){
  SetInstallRoot(bundle_.parent_path());
  for(auto* font:drawer->GetIO().Fonts->Fonts){
   if(std::string_view(font->GetDebugName())=="UFC3MONS Display"){display_font_=font;break;}
  }
  try{settings_.Load({});}catch(...){}
  {auto ini=ReadIni(LanguageFile());int value=SystemLanguage();if(ini.contains("language")){try{value=std::clamp(std::stoi(ini["language"]),0,2);}catch(...){}}Lang()=value;saved_lang_=value;UiEnglish()=value!=0;}
  auto remembered=ReadIni(RegistryDirectory()/"sources.ini");
  setup_complete_=(remembered.contains("setup_complete")&&remembered["setup_complete"]=="1")||
                  !Trim(ReadText(RegistryDirectory()/"installation.txt")).empty();
  // Discover the default source without persisting an ISO before loading the other saved paths.
  try{
   const auto found=Discover(bundle_);
   if(!found.iso.empty()){
    source_index_=2;
    source_paths_[2]=found.iso;
   }else if(Ready(found)){
    UseFolder(found.game,found.legacy_data);
    source_index_=original_?1:0;
    source_paths_[source_index_]=found.game;
    prepared_=Missing().empty();
   }
  }catch(const std::exception& e){ShowError(e);}
  const auto path_base=InstallRoot().empty()?bundle_.parent_path():InstallRoot();
  for(int i=0;i<3;++i)if(remembered.contains("path"+std::to_string(i)))source_paths_[i]=ResolveStoredPath(remembered["path"+std::to_string(i)],path_base);
  int remembered_selection=source_index_;
  if(remembered.contains("selected")){
   try{remembered_selection=std::clamp(std::stoi(remembered["selected"]),0,2);}catch(...){}
  }
  original_source_=remembered_selection!=0?remembered_selection:
   (source_paths_[1].empty()&&!source_paths_[2].empty()?2:1);
  if(remembered.contains("original_source")){
   const auto& value=remembered["original_source"];
   if(value=="1"||value=="2")original_source_=value[0]-'0';
  }
  if(remembered.contains("selected")||source_index_==2)SwitchSource(remembered_selection);
  CopySettings();saved_=settings_.Text();saved_cheats_.clear();
  if(const char* t=std::getenv("UFC_TEST_LAUNCHER_TAB")){
   constexpr LauncherTab legacy_tabs[]={LauncherTab::Home,LauncherTab::Graphics,LauncherTab::Settings,
    LauncherTab::Settings,LauncherTab::Cheats,LauncherTab::Mods,LauncherTab::Diagnostic,
    LauncherTab::Settings,LauncherTab::Settings};
   try{SelectTab(legacy_tabs[std::clamp(std::stoi(t),0,8)]);}catch(...){}
  }
  if(Ready(installation_)&&!prepared_)Guard([&]{Prepare();});
  if(tab_==LauncherTab::Home&&!setup_complete_&&!Ready(installation_)){
   setup_first_=true;
   OpenSetup();
  }
 }
 bool Running()const{return Busy();}
};
void ConfigureLauncherDisplayFont(ImFontAtlas* atlas,const fs::path& ui_folder,bool keep_fonts){
 struct Variant{const char* file;const char* name;float size;};
 const auto regular=ui_folder/"Barlow-Regular.ttf";
 std::error_code error;
 if(keep_fonts){if(atlas->Fonts.empty())atlas->AddFontDefault();}
 else if(fs::is_regular_file(regular,error))atlas->ClearFonts();
 for(const auto& variant:std::array{
      Variant{"Barlow-Regular.ttf","UFC3MONS Body",20.f},
      Variant{"Barlow-SemiBold.ttf","UFC3MONS Controls",23.f},
      Variant{"Barlow-ExtraBoldItalic.ttf","UFC3MONS Display",28.f}}){
  const auto path=ui_folder/variant.file;
  if(!fs::is_regular_file(path,error))continue;
  if(atlas->Fonts.empty()&&path!=regular)atlas->AddFontDefault();
  ImFontConfig config;
  std::snprintf(config.Name,sizeof(config.Name),"%s",variant.name);
  atlas->AddFontFromFileTTF(U8(path).c_str(),variant.size,&config);
 }
}
std::shared_ptr<Launcher> CreateLauncher(rex::ui::ImGuiDrawer* drawer,rex::ui::ImmediateDrawer* texture_drawer,const fs::path& bundle){
#ifdef UFC_DLC_SELFTEST
 // Test-only build (never packaged): install DLC from UFC_DLC_TEST_SOURCE into the copy UFC_DLC_TEST_GAME,
 // write the outcome to UFC_DLC_TEST_RESULT and quit, without touching the user's launcher settings.
 if(auto* game=std::getenv("UFC_DLC_TEST_GAME")){
  std::string result;
  try{dlc::Progress progress;auto r=dlc::Install(Path(game),true,Path(std::getenv("UFC_DLC_TEST_SOURCE")),progress);result="OK installed="+std::to_string(r.installed)+" already="+std::to_string(r.already);}
  catch(const std::exception& e){result=std::string("ERROR ")+e.what();}
  AtomicText(Path(std::getenv("UFC_DLC_TEST_RESULT")),result+"\n");std::_Exit(0);
 }
#endif
 FitLauncherWindow();
 SDL_setenv_unsafe("UFC3MONS_LAUNCHER","1",1);
 {std::error_code stale;fs::remove(RestartFile(),stale);}
 return std::make_shared<Launcher>(drawer,texture_drawer,bundle);}
std::shared_ptr<Launcher> CreateGameMenu(rex::ui::ImGuiDrawer* drawer,rex::ui::ImmediateDrawer* texture_drawer,GameMenuHost host){
 auto menu=std::make_shared<Launcher>(drawer,texture_drawer,rex::filesystem::GetExecutableFolder());
 menu->OpenAsGameMenu(std::move(host));
 return menu;
}
void ShowGameMenu(Launcher* menu,bool visible){if(menu)menu->ShowGameMenu(visible);}
bool LauncherRunning(const Launcher* launcher){return launcher&&launcher->Running();}
void DestroyLauncher(std::shared_ptr<Launcher>& launcher){launcher.reset();}
}
