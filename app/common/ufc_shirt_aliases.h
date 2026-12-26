#pragma once
#if __has_include("ufc_shirt_alias_data.h")
#include "ufc_shirt_alias_data.h"
#define UFC_HAS_SHIRT_ALIAS_DATA 1
#else
#define UFC_HAS_SHIRT_ALIAS_DATA 0
#endif
#include "ufc_shirt_org.h"
#include "ufc_shirt_org_data.h"
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <vector>
#include <algorithm>
#include <cstring>
#include "ufc_library.h"
#include <rex/cvar.h>
#include <rex/runtime.h>
#include <rex/filesystem/vfs.h>
#include <rex/filesystem/devices/host_path_entry.h>
#include <rex/logging.h>
REXCVAR_DEFINE_BOOL(ufc_reborn_shirt_aliases,false,"UFC","Experimental frozen varied shirt assignments for all Reborn fighter models");
REXCVAR_DEFINE_BOOL(ufc_shirt_by_organization,true,"UFC","Reborn: UFC fights use UFC/neutral shirts and PRIDE fights PRIDE/neutral shirts (needs ufc_reborn_shirt_aliases)");
REXCVAR_DEFINE_BOOL(ufc_shirt_alias_signature_positive,false,"Tests","Refuse shirt alias signatures without modifying source or cache");

namespace ufc_shirt_alias_r12 {
inline constexpr const char* Before0 = "0c5a69aa5b84aac19d4cb6e109e04924d03ccf9654be36d0ba0c2b15888ad45b";
inline constexpr const char* Before1 = "dbf586be134d7609a75002dc0536fdad173db5f772b3413dc2679d3ea46b658b";
inline constexpr const char* After0  = "d59614cdc49e46654943eb8386d680bcebdae979cc45047b3bb420c993ddb82c";
inline constexpr const char* After1  = "92f58126a192522c063509aa240005a142be92f60f762a9b4575e44e76a7811a";

struct AliasPair { uint16_t fid, donor; };
inline constexpr AliasPair kAliasPairs[] = {
  {440,88},{441,298},{442,262},{443,81},{444,24},{445,137},{446,204},{447,324},{448,256},{449,284},
  {450,180},{451,30},{452,40},{453,288},{454,230},{455,286},{456,249},{457,119},{458,131},{459,80},
  {460,316},{461,11},{462,124},{463,207},{464,88},{465,319},{466,64},{467,403},{468,188},{469,305},
  {480,113},{481,190},{482,340},{483,201},{495,315}
};
inline constexpr uint16_t kAddPof0[] = {
  6014,6018,6027,6029,6030,6037,6040,6041,6043,6046,6049,6050,6051,6052,6053,6055,6056,6058,6059,6061,
  6065,6066,6070,6071,6075,6076,6078,6080,6082,6083,6085,6086,6088,6090,6173,6176,6177,6178,6179,6180,
  6181,6182,6183,6184,6185,6186,6187,6188,6189,6190,6191,6192,6193,6194,6195,6196,6197,6198,6199,6201,
  6202,6203,6204,6205,6206,6207,6208,6209,6210,6211,6212,6213,6214,6215,6216,6217,6218,6219,6220,6221,
  6222,6223,6224,6225,6226,6227,6228,6229,6230,6231,6232,6233,6234,6235,6236,6237,6238,6239,6240,6241,
  6242,6243,6244,6245,6246,6247,6248,6249,6250,6251,6252,6253,6254,6255,6256,6257,6258,6259,6260,6261,
  6262,6263,6264,6265,6266,6267,6268,6269,6270,6271,6272,6273,6274,6275,6276,6277,6278,6279,6280,6281,
  6282,6283,6284,6285,6286,6287,6288,6289,6290,6291,6292,6293,6294,6295,6296,6297,6298,6299,6334,6335,
  6336,6337,6338,6339,6340,6341,6342,6343,6344,6345,6346,6401,6402,6403,6404,6405,6406,6407,6408,6409,
  6410,6411,6412,6413,6414,6415,6416,6417,6418,6419,6420,6421,6422,6423,6424,6425,6426,6427,6428,6429,
  6430,6431,6432,6433,6434,6435,6436,6437,6438,6439,6440,6441,6442,6443,6444,6445,6446,6447,6448,6449,
  6450,6451,6452,6453,6454,6455,6456,6457,6458,6459,6460,6461,6462,6463,6464,6465,6466,6467,6468,6469,
  6480,6481,6482,6483,6495
};

inline uint32_t U32(const std::string& b, size_t o) {
  return (uint32_t(uint8_t(b[o])) << 24) | (uint32_t(uint8_t(b[o + 1])) << 16) |
         (uint32_t(uint8_t(b[o + 2])) << 8) | uint32_t(uint8_t(b[o + 3]));
}
inline uint16_t U16(const std::string& b, size_t o) {
  return uint16_t((uint16_t(uint8_t(b[o])) << 8) | uint8_t(b[o + 1]));
}
inline void PutU32(std::string& b, size_t o, uint32_t v) {
  b[o + 0] = char((v >> 24) & 0xFF); b[o + 1] = char((v >> 16) & 0xFF);
  b[o + 2] = char((v >> 8) & 0xFF);  b[o + 3] = char(v & 0xFF);
}
inline void PutU16(std::string& b, size_t o, uint16_t v) {
  b[o + 0] = char((v >> 8) & 0xFF); b[o + 1] = char(v & 0xFF);
}

inline bool PatchFigacce(std::string& fig) {
  if (fig.size() < 0x100) return false;
  const uint32_t isz = U32(fig, 0), doff = U32(fig, 12);
  if (isz < 0x1C || doff > fig.size()) return false;
  const size_t nrecs = (isz - 0x1C) / 40;
  struct Rec { uint32_t a, b; char name[32]; };
  std::vector<Rec> recs(nrecs);
  for (size_t i = 0; i < nrecs; ++i) {
    const size_t o = 0x1C + i * 40;
    recs[i].a = U32(fig, o); recs[i].b = U32(fig, o + 4);
    std::memcpy(recs[i].name, fig.data() + o + 8, 32);
  }
  size_t ts1_i = nrecs, first_6 = nrecs;
  for (size_t i = 0; i < nrecs; ++i) {
    if (ts1_i == nrecs && std::strncmp(recs[i].name, "ts1", 4) == 0) ts1_i = i;
    if (first_6 == nrecs && recs[i].name[0] == '6' && recs[i].b <= 64) first_6 = i;
  }
  if (ts1_i == nrecs || first_6 == nrecs) return false;
  const size_t block_end = first_6 + recs[ts1_i].b;
  if (block_end > nrecs) return false;
  std::map<uint16_t, std::pair<uint32_t, uint32_t>> existing;
  for (size_t i = first_6; i < block_end; ++i) {
    if (recs[i].name[0] == '6' && recs[i].name[4] == '\0' && recs[i].b <= 64) {
      const uint16_t fid = uint16_t((recs[i].name[1] - '0') * 100 + (recs[i].name[2] - '0') * 10 + (recs[i].name[3] - '0'));
      existing[fid] = {recs[i].a, recs[i].b};
    }
  }
  const uint32_t delta_recs = uint32_t(std::size(kAliasPairs));
  for (auto& r : recs)
    if ((r.b & 0xFF000000u) == 0 && r.a >= block_end) r.a += delta_recs;
  std::vector<Rec> added;
  added.reserve(delta_recs);
  for (const auto& p : kAliasPairs) {
    auto it = existing.find(p.donor);
    if (it == existing.end()) return false;
    Rec r{};
    r.a = it->second.first >= block_end ? it->second.first + delta_recs : it->second.first;
    r.b = it->second.second;
    std::snprintf(r.name, sizeof(r.name), "6%03u", unsigned(p.fid));
    added.push_back(r);
  }
  recs[ts1_i].b += delta_recs;
  recs.insert(recs.begin() + ptrdiff_t(block_end), added.begin(), added.end());
  const uint32_t new_isz = uint32_t(0x1C + recs.size() * 40);
  const uint32_t new_doff = (new_isz + 0x7FFu) & ~0x7FFu;
  std::string out(new_doff, '\0');
  std::memcpy(out.data(), fig.data(), 28);
  PutU32(out, 0, new_isz);
  PutU32(out, 12, new_doff);
  for (size_t i = 0; i < recs.size(); ++i) {
    const size_t o = 0x1C + i * 40;
    PutU32(out, o, recs[i].a); PutU32(out, o + 4, recs[i].b);
    std::memcpy(out.data() + o + 8, recs[i].name, 32);
  }
  out.append(fig.data() + doff, fig.size() - doff);
  fig = std::move(out);
  return true;
}

inline bool PatchStaticX(std::string& stx) {
  if (stx.size() < 0x100) return false;
  const uint32_t isz = U32(stx, 0), dsz = U32(stx, 4), doff = U32(stx, 12);
  if (isz < 0x1C || doff > stx.size()) return false;
  const size_t nrecs = (isz - 0x1C) / 40;
  struct Rec { uint32_t a, b; char name[32]; };
  std::vector<Rec> recs(nrecs);
  size_t fig_i = nrecs;
  std::vector<size_t> leaf_starts;
  for (size_t i = 0; i < nrecs; ++i) {
    const size_t o = 0x1C + i * 40;
    recs[i].a = U32(stx, o); recs[i].b = U32(stx, o + 4);
    std::memcpy(recs[i].name, stx.data() + o + 8, 32);
    if ((recs[i].b & 0xFF000000u) == 0xFF000000u) leaf_starts.push_back(doff + recs[i].a);
    if (std::strncmp(recs[i].name, "figacce", 8) == 0) fig_i = i;
  }
  if (fig_i == nrecs) return false;
  std::sort(leaf_starts.begin(), leaf_starts.end());
  const size_t fig_start = doff + recs[fig_i].a;
  auto it = std::upper_bound(leaf_starts.begin(), leaf_starts.end(), fig_start);
  const size_t next_start = (it != leaf_starts.end()) ? *it : stx.size();
  const std::string entry = stx.substr(fig_start, next_start - fig_start);

  const size_t ref_pos = entry.find(std::string_view("refname\0", 8));
  if (ref_pos == std::string::npos) return false;
  const size_t dumy_off = entry.rfind("DUMY", ref_pos);
  if (dumy_off == std::string::npos) return false;
  const size_t pof0_off = dumy_off + 24;
  const uint32_t nrows = U32(entry, pof0_off + 16), data_off = U32(entry, pof0_off + 24);
  const size_t row_start = pof0_off + 8 + data_off;
  struct Row { uint16_t cat, no; std::string str; };
  std::vector<Row> rows;
  std::set<uint16_t> existing_no;
  for (uint32_t i = 0; i < nrows; ++i) {
    const uint16_t cat = U16(entry, row_start + i * 8);
    const uint16_t no = U16(entry, row_start + i * 8 + 2);
    const uint32_t roff = U32(entry, row_start + i * 8 + 4);
    const char* s = entry.c_str() + pof0_off + 8 + roff;
    rows.push_back({cat, no, std::string(s)});
    existing_no.insert(no);
  }
  for (uint16_t no : kAddPof0) {
    if (!existing_no.count(no)) { rows.push_back({0, no, "shirt"}); existing_no.insert(no); }
  }
  std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) {
    return a.cat != b.cat ? a.cat < b.cat : a.no < b.no;
  });
  const uint32_t new_nrows = uint32_t(rows.size());
  std::vector<std::string> uniq;
  std::map<std::string, uint32_t> str_offs;
  std::string str_blob;
  const uint32_t new_str_base = data_off + new_nrows * 8;
  for (const auto& r : rows) {
    if (!str_offs.count(r.str)) {
      str_offs[r.str] = new_str_base + uint32_t(str_blob.size());
      str_blob.append(r.str); str_blob.push_back('\0');
    }
  }
  std::string pof0_hdr = entry.substr(pof0_off, row_start - pof0_off);
  PutU32(pof0_hdr, 4, new_str_base + uint32_t(str_blob.size()));
  PutU32(pof0_hdr, 16, new_nrows);
  std::string row_blob(new_nrows * 8, '\0');
  for (uint32_t i = 0; i < new_nrows; ++i) {
    PutU16(row_blob, i * 8, rows[i].cat);
    PutU16(row_blob, i * 8 + 2, rows[i].no);
    PutU32(row_blob, i * 8 + 4, str_offs[rows[i].str]);
  }
  std::string reloc("POF0\0\0\0\0", 8);
  PutU32(reloc, 4, new_nrows);
  reloc.push_back(char(0x55));
  reloc.append(new_nrows - 1, char(0x42));
  std::string new_entry = entry.substr(0, pof0_off) + pof0_hdr + row_blob + str_blob + reloc;
  while (new_entry.size() % 0x20 != 0) new_entry.push_back('\0');
  const int64_t delta = int64_t(new_entry.size()) - int64_t(entry.size());
  if (delta % 0x20 != 0) return false;
  for (size_t i = 0; i < nrecs; ++i) {
    if ((recs[i].b & 0xFF000000u) == 0xFF000000u) {
      if (i == fig_i) {
        const uint32_t sz_units = uint32_t(int64_t(recs[i].b & 0x00FFFFFFu) + delta / 0x20);
        recs[i].b = (recs[i].b & 0xFF000000u) | (sz_units & 0x00FFFFFFu);
      } else if (doff + recs[i].a > fig_start) {
        recs[i].a = uint32_t(int64_t(recs[i].a) + delta);
      }
    }
  }
  std::string out = stx.substr(0, doff);
  PutU32(out, 4, uint32_t(int64_t(dsz) + delta));
  for (size_t i = 0; i < nrecs; ++i) {
    const size_t o = 0x1C + i * 40;
    PutU32(out, o, recs[i].a); PutU32(out, o + 4, recs[i].b);
    std::memcpy(out.data() + o + 8, recs[i].name, 32);
  }
  out.append(stx.data() + doff, fig_start - doff);
  out.append(new_entry);
  out.append(stx.data() + next_start, stx.size() - next_start);
  stx = std::move(out);
  return true;
}

inline bool TryMount(rex::Runtime* runtime, const std::filesystem::path& game,
                     std::array<rex::filesystem::HostPathEntry*, 2>& entries,
                     const std::array<std::filesystem::path, 2>& source,
                     const std::array<std::string, 2>& hashes) {
  if (hashes[0] != Before0 || hashes[1] != Before1) return false;
  if (REXCVAR_GET(ufc_shirt_alias_signature_positive)) {
    REXLOG_INFO("[ufc-shirt-aliases] r12 enabled=true applied=false reason=positive_signature_refused preserving=true");
    return true;
  }
  namespace fs = std::filesystem;
  const char* after[] = {After0, After1};
  std::array<fs::path, 2> target{};
  for (unsigned i = 0; i < 2; ++i) {
    target[i] = ufc::Storage(game) / "compatibility/shirt-alias-r12-v1" / (std::string(after[i]) + ".mpc");
    if (fs::exists(target[i])) {
      if (!fs::is_regular_file(target[i]) || ufc::Hash(target[i]) != after[i]) {
        REXLOG_ERROR("[ufc-shirt-aliases] r12 applied=false reason=cache_signature_mismatch preserving=true");
        return true;
      }
    } else {
      std::ifstream input(source[i], std::ios::binary);
      std::string bytes((std::istreambuf_iterator<char>(input)), {});
      const bool ok = (i == 0) ? PatchFigacce(bytes) : PatchStaticX(bytes);
      if (!ok) {
        REXLOG_ERROR("[ufc-shirt-aliases] r12 applied=false reason=patch_failed index={} preserving=true", i);
        return true;
      }
      ufc::AtomicText(target[i], bytes);
      if (ufc::Hash(target[i]) != after[i]) {
        REXLOG_ERROR("[ufc-shirt-aliases] r12 applied=false reason=generated_hash_mismatch index={}", i);
        return true;
      }
    }
  }
  if (!entries[0]->OverrideReadOnlyFile(target[0])) return true;
  if (!entries[1]->OverrideReadOnlyFile(target[1])) {
    entries[0]->OverrideReadOnlyFile(source[0]);
    return true;
  }
  REXLOG_INFO("[ufc-shirt-aliases] r12 enabled=true applied=true new_aliases=35 pof0_added=245 covered_models=395 files=2 source_unchanged=true");
  return true;
}
}  // namespace ufc_shirt_alias_r12

inline void MountUfcShirtAliases(rex::Runtime* runtime,const std::filesystem::path& game){
 if(!REXCVAR_GET(ufc_reborn_shirt_aliases)){REXLOG_INFO("[ufc-shirt-aliases] enabled=false applied=false");return;}
 namespace fs=std::filesystem;
 try{
  const char* relative[]={"DAT/chara/figacce.mpc","DAT/static_x.mpc"};
  const char* guest[]={"game:\\DAT\\chara\\figacce.mpc","game:\\DAT\\static_x.mpc"};
  std::array<rex::filesystem::HostPathEntry*,2> entries{};std::array<fs::path,2> source{},target{};
  std::array<std::string,2> hashes{};
  // Validate the pair before creating or mounting either output.
  for(unsigned i=0;i<2;++i){entries[i]=dynamic_cast<rex::filesystem::HostPathEntry*>(runtime->file_system()->ResolvePath(guest[i]));if(!entries[i]){REXLOG_WARN("[ufc-shirt-aliases] enabled=true applied=false reason=missing_entry");return;}source[i]=entries[i]->host_path();hashes[i]=ufc::Hash(source[i]);}
  if(ufc_shirt_alias_r12::TryMount(runtime,game,entries,source,hashes))return;
#if !UFC_HAS_SHIRT_ALIAS_DATA
  REXLOG_INFO("[ufc-shirt-aliases] enabled=true applied=false reason=no_r11_patch_data");
  return;
#else
  const char* before[]={ufc_shirt_alias::Before0,ufc_shirt_alias::Before1};
  const char* after[]={ufc_shirt_alias::After0,ufc_shirt_alias::After1};
  for(unsigned i=0;i<2;++i){if(hashes[i]!=before[i]){REXLOG_WARN("[ufc-shirt-aliases] enabled=true applied=false reason=unrecognized_source asset={} preserving=true",relative[i]);return;}}
  if(REXCVAR_GET(ufc_shirt_alias_signature_positive)){REXLOG_INFO("[ufc-shirt-aliases] enabled=true applied=false reason=positive_signature_refused preserving=true");return;}
  for(unsigned i=0;i<2;++i){
   target[i]=ufc::Storage(game)/"compatibility/shirt-alias-v3-variety"/(std::string(after[i])+".mpc");
   if(fs::exists(target[i])){if(!fs::is_regular_file(target[i])||ufc::Hash(target[i])!=after[i]){REXLOG_ERROR("[ufc-shirt-aliases] enabled=true applied=false reason=cache_signature_mismatch preserving=true");return;}}
   else{std::ifstream input(source[i],std::ios::binary);std::string bytes((std::istreambuf_iterator<char>(input)),{});if(!ufc_shirt_alias::Apply(bytes,i)){REXLOG_ERROR("[ufc-shirt-aliases] enabled=true applied=false reason=patch_signature_mismatch preserving=true");return;}ufc::AtomicText(target[i],bytes);if(ufc::Hash(target[i])!=after[i])throw std::runtime_error("Generated shirt alias hash mismatch");}
  }
  if(!entries[0]->OverrideReadOnlyFile(target[0])){REXLOG_ERROR("[ufc-shirt-aliases] enabled=true applied=false reason=first_override_failed");return;}
  if(!entries[1]->OverrideReadOnlyFile(target[1])){const bool restored=entries[0]->OverrideReadOnlyFile(source[0]);REXLOG_ERROR("[ufc-shirt-aliases] enabled=true applied=false reason=second_override_failed rollback={}",restored);return;}
  REXLOG_INFO("[ufc-shirt-aliases] enabled=true applied=true new_aliases=192 covered_models=342 assigned_variants=114 assignment_version=1 files=2 source_unchanged=true visual_validation=pending");
  // 1.9: shirts by organization (ufc_shirt_org.h). Built from the v3 archive just mounted; on any problem the v3
  // archive stays mounted (previous behaviour).
  if(REXCVAR_GET(ufc_shirt_by_organization)){
   if(ufc_shirt_org::SourceSize!=fs::file_size(target[0])||std::string(after[0])!=ufc_shirt_org::SourceHash){REXLOG_WARN("[ufc-shirt-org] enabled=true applied=false reason=unexpected_v3_source");return;}
   const auto dir=ufc::Storage(game)/"compatibility/shirt-org-v1";
   const fs::path ufc_path=dir/(std::string(ufc_shirt_org::UfcHash)+".mpc"),pride_path=dir/(std::string(ufc_shirt_org::PrideHash)+".mpc");
   std::string v3;
   auto build=[&](const fs::path& path,const char* hash,const auto& patches)->bool{
    if(fs::exists(path))return fs::is_regular_file(path)&&ufc::Hash(path)==hash;
    if(v3.empty()){std::ifstream input(target[0],std::ios::binary);v3.assign((std::istreambuf_iterator<char>(input)),{});}
    if(v3.size()!=ufc_shirt_org::SourceSize)return false;
    std::string bytes=v3;
    for(const auto& p:patches){if(p.pos+8>bytes.size())return false;const uint32_t v[2]={p.first,p.count};for(int k=0;k<2;++k)for(int b=0;b<4;++b)bytes[p.pos+4*k+b]=char((v[k]>>(24-8*b))&0xFF);}
    ufc::AtomicText(path,bytes);return ufc::Hash(path)==hash;
   };
   if(!build(ufc_path,ufc_shirt_org::UfcHash,ufc_shirt_org::UfcPatches)||!build(pride_path,ufc_shirt_org::PrideHash,ufc_shirt_org::PridePatches)){REXLOG_ERROR("[ufc-shirt-org] enabled=true applied=false reason=variant_signature_mismatch preserving=true");return;}
   if(!entries[0]->OverrideReadOnlyFile(ufc_path)){entries[0]->OverrideReadOnlyFile(target[0]);REXLOG_ERROR("[ufc-shirt-org] enabled=true applied=false reason=override_failed");return;}
   ufc_shirt_org::Register(entries[0],ufc_path,pride_path);
   REXLOG_INFO("[ufc-shirt-org] enabled=true applied=true ufc_patches={} pride_patches={} initial=UFC",std::size(ufc_shirt_org::UfcPatches),std::size(ufc_shirt_org::PridePatches));
  }
#endif
 }catch(const std::exception& e){REXLOG_ERROR("[ufc-shirt-aliases] enabled=true applied=false reason=exception preserving=true error={}",e.what());}
}
