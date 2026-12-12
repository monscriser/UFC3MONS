#include "ufc_display_units.h"
#include "ufc3_init.h"
#include "ufc_qa_events.h"
#include "ufc_button_fonts.h"
#include "ufc_localization.h"
#include "ufc_original_titles_data.h"
#include "ufc_title_patch.h"
#include <rex/cvar.h>
#include <rex/runtime.h>
#include <rex/filesystem/vfs.h>
#include <rex/filesystem/devices/host_path_entry.h>
#include <rex/logging.h>
extern "C" void __real___imp__XGetLanguage(PPCContext&,uint8_t*);
extern "C" void __wrap___imp__XGetLanguage(PPCContext& ctx,uint8_t* base){
 __real___imp__XGetLanguage(ctx,base);
 // Reborn's executable also branches on the console language when selecting
 // roster records. Keep that branch English; localize its text files below.
 ctx.r3.u64=uint32_t(std::stoi(rex::cvar::GetFlagByName("user_language")));
}

void MountUfcLocalizedNames(rex::Runtime* runtime,const std::filesystem::path& game){MountUfcButtonFonts(runtime,game);int language=0;for(int i=0;i<6;++i)if(rex::cvar::GetFlagByName("user_language")==std::to_string(ufc::LanguageIds[i]))language=i;if(!language)return;
 auto file=ufc::PrepareLocalizedNames(game,language);
 unsigned mounted=0;
 auto english=game/"DAT/ytx/EN";auto translated=game/"DAT/ytx"/ufc::LanguageCodes[language];
 for(const auto& source:std::filesystem::directory_iterator(english)){
  if(!source.is_regular_file()||source.path().extension()!=".ytx")continue;
  auto target=source.path().filename()=="generic.ytx"?file:translated/source.path().filename();
  if(!std::filesystem::is_regular_file(target))throw std::runtime_error("Tabela de idioma ausente: "+ufc::U8(target));
  for(const auto* alias:{"EN",ufc::LanguageCodes[language]}){
  auto path=std::string("game:\\DAT\\ytx\\")+alias+"\\"+ufc::U8(source.path().filename());
  auto* entry=dynamic_cast<rex::filesystem::HostPathEntry*>(runtime->file_system()->ResolvePath(path));
  if(!entry||!entry->OverrideReadOnlyFile(target))throw std::runtime_error("Nao foi possivel carregar os textos traduzidos.");
  ++mounted;
  }
 }
 REXLOG_INFO("[ufc-language] console=EN translated_tables={}",mounted);
 REXLOG_INFO("[ufc-language] selected={} roster=EN localized_generic_sha256={}",ufc::LanguageCodes[language],ufc::Hash(file));
}

#include <rex/system/xio.h>
#include <rex/system/kernel_state.h>
#include <chrono>
#include <mutex>
void UfcLoadUncapNoteOpen(const std::string& lower);  // fps_overlay.cpp (1.11 match-load uncap)
// Mount the corrected Portuguese labels before the game opens its first language table.
static void MountUfcOriginalPortugueseLabels(){
 if(rex::cvar::GetFlagByName("user_language")!="9")return;
 const auto game=std::filesystem::u8path(rex::cvar::GetFlagByName("game_data_root"));
 auto* filesystem=REX_KERNEL_STATE()->emulator()->file_system();
 for (const auto& variant : ufc_original_titles_data::Variants) {
  try {
   const auto guest = std::string("game:\\DAT\\hud\\") + variant.file;
   auto* entry = dynamic_cast<rex::filesystem::HostPathEntry*>(filesystem->ResolvePath(guest));
   const auto target = entry ? ufc_title_patch::Prepare(game, variant, ufc_original_titles_data::Blob)
                             : std::filesystem::path{};
   const bool mounted = entry && !target.empty() && entry->OverrideReadOnlyFile(target);
   REXLOG_INFO("[ufc-titles] original file={} variant=PT applied={}", variant.file, mounted);
  } catch (const std::exception& e) {
   REXLOG_WARN("[ufc-titles] original file={} variant=PT error={}", variant.file, e.what());
  }
 }
 const auto mount = [&](const char* name) {
  try{
   const auto guest_path=std::string("game:\\DAT\\ytx\\PT\\")+name;
   auto* entry=dynamic_cast<rex::filesystem::HostPathEntry*>(filesystem->ResolvePath(guest_path));
   if(!entry){
    REXLOG_WARN("[ufc-language] original PT table not found path={}",guest_path);
    return;
   }
   // Resolve the source through the guest filesystem, including on case-sensitive disks.
   const auto file=ufc::PreparePortugueseLabels(game,name,entry->host_path(),false);
   if(entry->OverrideReadOnlyFile(file))REXLOG_INFO("[ufc-language] original PT labels mounted table={} sha256={}",name,ufc::Hash(file));
   else REXLOG_WARN("[ufc-language] original PT labels not mounted table={}",name);
  }catch(const std::exception& e){REXLOG_WARN("[ufc-language] original PT labels skipped table={}: {}",name,e.what());}
 };
 for(const char* name:{"generic.ytx","career.ytx","exhibition.ytx"})mount(name);
 for(const char* name:ufc::ytx::PortugueseSupplementalAwardTables)mount(name);
 for(const char* name:ufc::ytx::PortugueseWeightClassTables)mount(name);
 for(const char* name:{"on_comm.ytx","on_exhi.ytx"})mount(name);
}
// 1.13: the created fighter's photo on the Original (Reborn: ufc_language.cpp, ufc_caf_readback). The CAF editor
// (DAT\menu\mad\caf_*.pac) renders the fighter, resolves it, and the CPU reads the resolve to save the photo
// (CAFTEX.DAT). The Original runs with readback_resolve=full, but the native renderer writes resolves back into
// guest memory only with native_x_renderer_resolve_readback, off by default (it costs about 24 ms per frame): on
// Native the photo was saved as stale bytes (black on My Fighter > Attributes, garbage on the hub's thumbnail).
// The write-back is turned on while the editor is open and restored at the first non-CAF menu package opened 15 s
// or more after the last CAF one (or after 10 minutes), as on Reborn.
REXCVAR_DEFINE_BOOL(ufc_caf_readback,true,"UFC","Read back GPU results while the created-fighter editor is open (its photo)");
namespace {
std::mutex caf_readback_mutex;
bool caf_readback_active=false;
std::string caf_readback_previous;  // native_x_renderer_resolve_readback before the window ("" if absent)
std::chrono::steady_clock::time_point caf_readback_until{},caf_readback_min{};
void CafReadbackOnOpen(const std::string& lower){
 if(!REXCVAR_GET(ufc_caf_readback))return;
 const bool package=lower.find("\\menu\\mad\\")!=std::string::npos&&lower.ends_with(".pac");
 if(!package)return;
 const bool caf=lower.find("\\menu\\mad\\caf_")!=std::string::npos;
 std::lock_guard<std::mutex> lock(caf_readback_mutex);
 const auto now=std::chrono::steady_clock::now();
 if(caf){
  if(!caf_readback_active){
   caf_readback_previous=rex::cvar::GetFlagByName("native_x_renderer_resolve_readback");
   caf_readback_active=true;
   if(!caf_readback_previous.empty()&&caf_readback_previous!="true")
    rex::cvar::SetFlagByName("native_x_renderer_resolve_readback","true");
   REXLOG_INFO("[ufc-magazine] CAF editor (original): native resolve write-back {} -> {}",
               caf_readback_previous.empty()?"(absent)":caf_readback_previous,
               rex::cvar::GetFlagByName("native_x_renderer_resolve_readback"));
  }
  caf_readback_until=now+std::chrono::minutes(10);
  caf_readback_min=now+std::chrono::seconds(15);
  return;
 }
 if(caf_readback_active&&(now>=caf_readback_min||now>=caf_readback_until)){
  if(!caf_readback_previous.empty())
   rex::cvar::SetFlagByName("native_x_renderer_resolve_readback",caf_readback_previous.c_str());
  caf_readback_active=false;
  REXLOG_INFO("[ufc-magazine] CAF editor (original) closed: native resolve write-back -> {}",
              rex::cvar::GetFlagByName("native_x_renderer_resolve_readback"));
 }
}
}  // namespace
REXCVAR_DEFINE_BOOL(ufc_language_diagnostics,false,"Tests","Trace bounded YTX guest opens to identify the active language alias");
REXCVAR_DECLARE(bool, ufc_cutscene_60_log);
void UfcPrepareAutosaveNotice();
extern "C" void __real___imp__NtCreateFile(PPCContext&,uint8_t*);
extern "C" void __wrap___imp__NtCreateFile(PPCContext& ctx,uint8_t* base){
 UfcPrepareAutosaveNotice();
 static std::once_flag portuguese_labels;
 ufc_qa_events::OnOpen(base,ctx.r5.u32);  // 1.10: QA runner events (ufc_qa_events.h)
 if(ctx.r5.u32){
  const auto* attr=reinterpret_cast<const rex::system::X_OBJECT_ATTRIBUTES*>(base+ctx.r5.u32);
  if(attr->name_ptr){const auto* name=reinterpret_cast<const rex::system::X_ANSI_STRING*>(base+attr->name_ptr);
   if(name->pointer&&name->length>4&&name->length<4096){std::string_view path(reinterpret_cast<const char*>(base+name->pointer),name->length);
    if(path.size()>4&&(path.ends_with(".ytx")||path.ends_with(".YTX")))std::call_once(portuguese_labels,MountUfcOriginalPortugueseLabels);
    {std::string lower(path);for(auto& c:lower)c=char(std::tolower(static_cast<unsigned char>(c)));
     if(lower.ends_with(".pac")||lower.ends_with(".bik"))UfcLoadUncapNoteOpen(lower);
     CafReadbackOnOpen(lower);}}}  // 1.11 match-load uncap (fps_overlay.cpp)
 }
 const bool language_trace=REXCVAR_GET(ufc_language_diagnostics);
 const bool presentation_trace=REXCVAR_GET(ufc_cutscene_60_log);
 if((language_trace||presentation_trace)&&ctx.r5.u32){
  const auto* attr=reinterpret_cast<const rex::system::X_OBJECT_ATTRIBUTES*>(base+ctx.r5.u32);
  const uint32_t name_addr=attr->name_ptr;
  if(name_addr){const auto* name=reinterpret_cast<const rex::system::X_ANSI_STRING*>(base+name_addr);
   const uint32_t data=name->pointer;const uint16_t length=name->length;
   if(data&&length>0&&length<4096){std::string path(reinterpret_cast<char*>(base+data),length);std::string lower=path;std::transform(lower.begin(),lower.end(),lower.begin(),[](unsigned char c){return char(std::tolower(c));});
    if(presentation_trace&&(lower.ends_with(".bik")||lower.ends_with(".wmv")))
     REXLOG_INFO("[ufc-presentation] video path={}",path);
    if(language_trace&&(lower.ends_with(".ytx")||lower.find("\\fonts\\")!=std::string::npos||lower.ends_with("\\fontinfo.mtt"))){
     REXLOG_INFO("[ufc-language-open] root={:08X} path={}",uint32_t(attr->root_directory),path);
     if(lower.starts_with("game:\\") &&
        (lower.ends_with(".xpr") || lower.ends_with("\\fontinfo.mtt") || lower.find("\\ytx\\pt\\")!=std::string::npos)){
      auto* filesystem=REX_KERNEL_STATE()->emulator()->file_system();
      const auto* entry=dynamic_cast<const rex::filesystem::HostPathEntry*>(filesystem->ResolvePath(path));
      if(entry){
       const auto& host=entry->host_path();
       try{
        REXLOG_INFO("[ufc-language-asset] path={} file={} bytes={} sha256={}",
                    path,ufc::U8(host.filename()),std::filesystem::file_size(host),ufc::Hash(host));
       }catch(const std::exception& e){
        REXLOG_WARN("[ufc-language-asset] path={} skipped: {}",path,e.what());
       }
      }
     }
    }
    // L2 diagnostic: files opened outside the game disc (e.g. DLC content roots).
    else if(language_trace&&lower.find(':')!=std::string::npos&&!lower.starts_with("game:")&&!lower.starts_with("d:")){static int logged=0;if(logged++<300)REXLOG_INFO("[ufc-content-open] path={}",path);}
   }
  }
 }
 __real___imp__NtCreateFile(ctx,base);
}

extern "C" void __imp__sub_8230F170(PPCContext&, uint8_t*);

REX_HOOK_RAW(sub_8230F170) {
  if (!ufc_display_units::ReplaceWide(ctx, base)) __imp__sub_8230F170(ctx, base);
}

extern "C" void __imp__sub_827A0878(PPCContext&, uint8_t*);

REX_HOOK_RAW(sub_827A0878) {
  if (!ufc_display_units::ReplaceNarrow(ctx, base)) __imp__sub_827A0878(ctx, base);
}

extern "C" void __imp__sub_828FF8B0(PPCContext&, uint8_t*);

REX_HOOK_RAW(sub_828FF8B0) {
  if (!ufc_display_units::ReplaceCareerWeight(ctx, base)) __imp__sub_828FF8B0(ctx, base);
}
