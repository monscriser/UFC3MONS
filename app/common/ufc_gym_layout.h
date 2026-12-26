#pragma once
#if __has_include("ufc_gym_patch.h")
#include "ufc_gym_patch.h"
#define UFC_HAS_GYM_PATCH 1
#else
#define UFC_HAS_GYM_PATCH 0
#endif
#include "ufc_library.h"
#include <rex/cvar.h>
#include <rex/runtime.h>
#include <rex/filesystem/vfs.h>
#include <rex/filesystem/devices/host_path_entry.h>
#include <rex/logging.h>
#include <cstring>

REXCVAR_DEFINE_BOOL(ufc_reborn_gym_layout,true,"UFC","Restore the Reborn UFC arena/referee carousel layout; preserves mod texture payloads");
REXCVAR_DEFINE_BOOL(ufc_reborn_gym_signature_positive,false,"Tests","Alter the expected patch signature only; must refuse every write and preserve the source");

namespace ufc_gym_state {
inline rex::filesystem::HostPathEntry* entry = nullptr;
inline std::filesystem::path orig_path;
inline std::filesystem::path carousel_path;
inline std::filesystem::path single_arena_ref_carousel_path;
inline bool reborn12_dynamic = false;
}  // namespace ufc_gym_state

inline void BuildSingleArenaRefCarousel(std::string& data){
 // Zero the 8 non-center Arena scroll-strip slots (Slots 0..7 at y=+-288,+-216,+-144,+-72 in [96+0x2d08..96+0x6200)),
 // keeping center unfocused Slot 8 (0x644c, y=0), center focused box (0x6a10+), and all 9 Referee slots (0x7684+) intact.
 const size_t start=96u+0x02d08u, end=96u+0x06200u;
 if(data.size()<end)return;
 const uint8_t p70[8]={0x42,0x8C,0x00,0x00,0x42,0x8C,0x00,0x00};
 const uint8_t p62[8]={0x42,0x78,0x00,0x00,0x42,0x78,0x00,0x00};
 for(size_t i=start;i+8<=end;i+=4){
  if(std::memcmp(data.data()+i,p70,8)==0||std::memcmp(data.data()+i,p62,8)==0){
   std::memset(data.data()+i,0,8);
   i+=4;
  }
 }
}

inline void MountUfcGymLayout(rex::Runtime* runtime,const std::filesystem::path& game){
#if !UFC_HAS_GYM_PATCH
 (void)runtime;(void)game;
 REXLOG_INFO("[ufc-gym-layout] enabled=false applied=false reason=no_patch_data");
 return;
#else
 if(!REXCVAR_GET(ufc_reborn_gym_layout)){REXLOG_INFO("[ufc-gym-layout] enabled=false applied=false reason=disabled");return;}
 try{
  const auto source=game/"DAT/menu/mad/EXH_stgref.pac";
  const auto src_hash=ufc::Hash(source);
  const bool is_r12=(src_hash==ufc_gym_patch::SourceSha12);
  if(src_hash!=ufc_gym_patch::SourceSha&&!is_r12){REXLOG_WARN("[ufc-gym-layout] enabled=true applied=false reason=unrecognized_source preserving=true");return;}
  std::ifstream in(source,std::ios::binary);std::string content((std::istreambuf_iterator<char>(in)),{});
  if(!ufc_gym_patch::Apply(content,REXCVAR_GET(ufc_reborn_gym_signature_positive))){REXLOG_ERROR("[ufc-gym-layout] enabled=true applied=false reason=patch_signature_mismatch positive={} preserving=true",REXCVAR_GET(ufc_reborn_gym_signature_positive));return;}
  const auto target=ufc::Storage(game)/"compatibility/gym-layout-v3"/(std::string(ufc_gym_patch::TargetSha)+".pac");
  if(std::filesystem::exists(target)){
   if(!std::filesystem::is_regular_file(target)||ufc::Hash(target)!=ufc_gym_patch::TargetSha){REXLOG_ERROR("[ufc-gym-layout] enabled=true applied=false reason=cache_signature_mismatch preserving=true");return;}
  }else{
   ufc::AtomicText(target,content);
   if(ufc::Hash(target)!=ufc_gym_patch::TargetSha){REXLOG_ERROR("[ufc-gym-layout] enabled=true applied=false reason=generated_signature_mismatch preserving=true");return;}
  }
  auto* entry=dynamic_cast<rex::filesystem::HostPathEntry*>(runtime->file_system()->ResolvePath("game:\\DAT\\menu\\mad\\EXH_stgref.pac"));
  if(!entry||!entry->OverrideReadOnlyFile(target)){REXLOG_ERROR("[ufc-gym-layout] enabled=true applied=false reason=override_failed preserving=true");return;}
  if(is_r12){
   const auto wec_target=ufc::Storage(game)/"compatibility/gym-layout-v3"/(std::string(ufc_gym_patch::TargetSha)+"-refonly-v3.pac");
   if(!std::filesystem::exists(wec_target)){
    std::string hybrid=content;
    BuildSingleArenaRefCarousel(hybrid);
    ufc::AtomicText(wec_target,hybrid);
   }
   ufc_gym_state::entry=entry;
   ufc_gym_state::orig_path=source;
   ufc_gym_state::carousel_path=target;
   ufc_gym_state::single_arena_ref_carousel_path=wec_target;
   ufc_gym_state::reborn12_dynamic=true;
  }
  REXLOG_INFO("[ufc-gym-layout] enabled=true applied=true dynamic_r12={} asset=EXH_stgref.pac source_sha256={} output_sha256={} cache={}",is_r12,src_hash,ufc_gym_patch::TargetSha,ufc::U8(target));
  // EXH_stgref_pr.pac is left alone on purpose: PRIDE has one arena and one referee, and wheels would only repeat them.
 }catch(const std::exception& e){REXLOG_ERROR("[ufc-gym-layout] enabled=true applied=false reason=exception preserving=true error={}",e.what());}
#endif
}

// Reborn 1.2: UFC (promo 0) has multiple arenas (full arena + referee carousel), while WEC (promo 6)
// has only 1 arena (JOBING.COM ARENA) and uses the hybrid layout (single arena + full referee carousel).
inline void OnOpenUfcGymLayout(const std::string& lower,uint8_t* base){
 if(!ufc_gym_state::reborn12_dynamic||!ufc_gym_state::entry)return;
 if(!lower.ends_with("exh_stgref.pac"))return;
 uint32_t promo_be=0;
 std::memcpy(&promo_be,base+0x83DC0000u,4);
 const uint32_t promo=__builtin_bswap32(promo_be);
 const bool use_full_carousel=(promo==0u);
 const auto& want=use_full_carousel?ufc_gym_state::carousel_path:ufc_gym_state::single_arena_ref_carousel_path;
 ufc_gym_state::entry->OverrideReadOnlyFile(want);
 REXLOG_INFO("[ufc-gym-layout] dynamic EXH_stgref.pac promo={} mode={}",promo,use_full_carousel?"carousel":"single_arena_ref_carousel");
}
