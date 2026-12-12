#pragma once
// UFC3MONS 1.13: Career save editor for the launcher (Cheats tab, "Save Editor" card).
// Port of bancada/save-editor/ufc3_save_editor.py (tested in game on the ROG Ally, 09/12/2026).
//
// Every save file starts with a 32-byte digest the game checks on load (sub_82265B70):
//     digest = SHA256( SHA256(hashed bytes) || key16 )
//     layout   files                            hashed bytes                                          key
//     whole    CAFGEAR CAFTEX CAFTML lists SEQ  f[0x20:]                                              GEN
//     prm      CAFPRM.DAT                       f[0x20:0x40] + f[0x80:n-576] + f[n-512:]              PRM
//     system   SYSTEM.DAT                       f[0x20:0x40] + f[0x80:n-1096] + f[n-1032:]            SYS
//     roster   CARO001.DAT (Career roster)      f[0x20:0x40] + f[0x80:n-72] + f[n-8:]                 GEN
// CAFPRM, SYSTEM and CARO carry a second digest, the same formula over f[0:0x40] (first digest included) + the same
// body + the same trailer, hidden in the two 64-byte gaps the hashes skip (0x40 and n-trailer-64): byte j sits in
// the big-endian word j%16 of gap j/16, at byte TABLE[j%4] counted from the low end (TABLE = 2,3,0,1). The rest of
// each gap is filler. Order when writing: fields, first digest, second digest. Game errors: 12 digest, 11 version,
// 13 size.
// CAFPRM fields (big-endian): credits u32 at 0x9C; 22 attributes (one byte, 0-100) at 0xAC, repeated at 0xC4 and
// 0x2BC90 (kept equal); Career actions left at 0x1D1E9; record W/L/D at 0x53C/0x53D/0x53E (the game derives the
// ranking from it).
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace ufc::save_editor {
namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;
using Digest = std::array<uint8_t, 32>;

// Plain SHA-256 (FIPS 180-4), so Windows and Linux share one implementation.
class Sha256 {
 public:
  Sha256() { Reset(); }
  void Reset() {
    static constexpr uint32_t init[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                         0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::memcpy(h_, init, sizeof h_);
    length_ = 0;
    used_ = 0;
  }
  void Update(const uint8_t* data, size_t size) {
    length_ += uint64_t(size) * 8;
    while (size) {
      const size_t take = std::min(size, sizeof block_ - used_);
      std::memcpy(block_ + used_, data, take);
      used_ += take;
      data += take;
      size -= take;
      if (used_ == sizeof block_) {
        Block(block_);
        used_ = 0;
      }
    }
  }
  Digest Final() {
    const uint64_t bits = length_;
    const uint8_t one = 0x80, zero = 0;
    Update(&one, 1);
    while (used_ != 56) Update(&zero, 1);
    uint8_t tail[8];
    for (int i = 0; i < 8; ++i) tail[i] = uint8_t(bits >> (56 - 8 * i));
    Update(tail, 8);
    Digest out{};
    for (int i = 0; i < 8; ++i)
      for (int b = 0; b < 4; ++b) out[i * 4 + b] = uint8_t(h_[i] >> (24 - 8 * b));
    Reset();
    return out;
  }

 private:
  static uint32_t Rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
  void Block(const uint8_t* p) {
    static constexpr uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t w[64];
    for (int i = 0; i < 16; ++i)
      w[i] = uint32_t(p[i * 4]) << 24 | uint32_t(p[i * 4 + 1]) << 16 | uint32_t(p[i * 4 + 2]) << 8 | p[i * 4 + 3];
    for (int i = 16; i < 64; ++i) {
      const uint32_t s0 = Rotr(w[i - 15], 7) ^ Rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
      const uint32_t s1 = Rotr(w[i - 2], 17) ^ Rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
      w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = h_[0], b = h_[1], c = h_[2], d = h_[3], e = h_[4], f = h_[5], g = h_[6], h = h_[7];
    for (int i = 0; i < 64; ++i) {
      const uint32_t t1 = h + (Rotr(e, 6) ^ Rotr(e, 11) ^ Rotr(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
      const uint32_t t2 = (Rotr(a, 2) ^ Rotr(a, 13) ^ Rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
      h = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    h_[0] += a; h_[1] += b; h_[2] += c; h_[3] += d; h_[4] += e; h_[5] += f; h_[6] += g; h_[7] += h;
  }
  uint32_t h_[8];
  uint64_t length_;
  uint8_t block_[64];
  size_t used_;
};

enum class Layout { Whole, Prm, System, Roster };
inline constexpr uint8_t KeyGen[16] = {0x5d, 0x33, 0x40, 0x56, 0x43, 0xe0, 0x3a, 0xe7,
                                       0x1a, 0x5d, 0x8b, 0xe9, 0x91, 0x27, 0x40, 0xad};
inline constexpr uint8_t KeyPrm[16] = {0x71, 0x57, 0xdf, 0x0a, 0x96, 0x6b, 0xbb, 0xdd,
                                       0x18, 0x0c, 0x92, 0xa4, 0xf5, 0x7a, 0xf3, 0xc2};
inline constexpr uint8_t KeySys[16] = {0x1d, 0xdb, 0x0a, 0xa9, 0xe9, 0xba, 0x59, 0x4a,
                                       0x5e, 0xb7, 0xf8, 0x6e, 0x82, 0x7a, 0x15, 0x20};
inline constexpr int GapTable[4] = {2, 3, 0, 1};  // the game's table at 0x820040B8
inline constexpr size_t Credits = 0x9C, Actions = 0x1D1E9, Wins = 0x53C, Losses = 0x53D, Draws = 0x53E;
inline constexpr size_t AttrCopies[3] = {0xAC, 0xC4, 0x2BC90};
inline constexpr int AttrCount = 22;
// The fighter's full name, UTF-16BE, as the game shows it (checked on five Original saves: first and last name).
inline constexpr size_t Name = 0x30CA4, NameChars = 32;
inline constexpr uint32_t MaxCredits = 999999;

inline std::string Upper(std::string s) {
  for (auto& c : s) c = char(c >= 'a' && c <= 'z' ? c - 32 : c);
  return s;
}
inline Layout LayoutOf(const fs::path& file) {
  const auto name = Upper(file.filename().string());
  if (name == "CAFPRM.DAT") return Layout::Prm;
  if (name == "SYSTEM.DAT") return Layout::System;
  // CARO<digits>.DAT, not CAROLIST.DAT (a whole-file list): found by search over the layouts, both digests checked on
  // three Original saves the game loads.
  if (name.size() > 8 && name.rfind("CARO", 0) == 0 && name.compare(name.size() - 4, 4, ".DAT") == 0 &&
      std::all_of(name.begin() + 4, name.end() - 4, [](char c) { return c >= '0' && c <= '9'; }))
    return Layout::Roster;
  return Layout::Whole;
}
inline size_t TrailerOf(Layout l) {
  return l == Layout::Prm ? 512 : l == Layout::System ? 1032 : l == Layout::Roster ? 8 : 0;
}
inline const uint8_t* KeyOf(Layout l) { return l == Layout::Prm ? KeyPrm : l == Layout::System ? KeySys : KeyGen; }
// Smallest size each layout can hold: the header, both gaps and the trailer (and, for CAFPRM, every field above).
inline size_t MinimumSize(Layout l) {
  if (l == Layout::Roster) return 0x80 + 64 + 8;
  return l == Layout::Whole ? 0x81 : l == Layout::System ? 0x80 + 64 + 1032 : std::max<size_t>(0x80 + 64 + 512, Actions + 1);
}

inline Digest Keyed(const Digest& inner, const uint8_t* key) {
  Sha256 outer;
  outer.Update(inner.data(), inner.size());
  outer.Update(key, 16);
  return outer.Final();
}
// first: hashes f[0x20:0x40] (prm/system) or f[0x20:] (whole); second (prm/system): f[0:0x40]. Both then add the
// body f[0x80:n-trailer-64] and the trailer f[n-trailer:].
inline Digest FileDigest(const Bytes& f, Layout l, bool second) {
  Sha256 inner;
  if (l == Layout::Whole) {
    inner.Update(f.data() + 0x20, f.size() - 0x20);
  } else {
    const size_t n = f.size(), trailer = TrailerOf(l);
    if (second) inner.Update(f.data(), 0x40);
    else inner.Update(f.data() + 0x20, 0x20);
    inner.Update(f.data() + 0x80, n - trailer - 64 - 0x80);
    inner.Update(f.data() + n - trailer, trailer);
  }
  return Keyed(inner.Final(), KeyOf(l));
}
inline size_t HiddenPos(size_t n, Layout l, int j) {
  const size_t start = j < 16 ? 0x40 : n - TrailerOf(l) - 64;
  return start + size_t(j % 16) * 4 + size_t(3 - GapTable[j % 4]);
}
inline Digest ReadHidden(const Bytes& f, Layout l) {
  Digest out{};
  for (int j = 0; j < 32; ++j) out[j] = f[HiddenPos(f.size(), l, j)];
  return out;
}
inline void WriteHidden(Bytes& f, Layout l, const Digest& d) {
  for (int j = 0; j < 32; ++j) f[HiddenPos(f.size(), l, j)] = d[j];
}

inline bool Valid(const Bytes& f, Layout l) {
  if (f.size() < MinimumSize(l)) return false;
  if (!std::equal(f.begin(), f.begin() + 32, FileDigest(f, l, false).begin())) return false;
  return l == Layout::Whole || ReadHidden(f, l) == FileDigest(f, l, true);
}
inline void Sign(Bytes& f, Layout l) {
  if (f.size() < MinimumSize(l)) throw std::runtime_error("save file too small");
  const auto first = FileDigest(f, l, false);
  std::copy(first.begin(), first.end(), f.begin());
  if (l != Layout::Whole) WriteHidden(f, l, FileDigest(f, l, true));
}

inline Bytes ReadFile(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) throw std::runtime_error("cannot read " + path.filename().string());
  return Bytes(std::istreambuf_iterator<char>(in), {});
}
inline bool ValidFile(const fs::path& path) {
  try {
    return Valid(ReadFile(path), LayoutOf(path));
  } catch (...) {
    return false;
  }
}
// Writes next to the file and renames over it, so a failed write never leaves half a save.
inline void WriteFileAtomic(const fs::path& path, const Bytes& data) {
  auto tmp = path;
  tmp += ".tmp";
  {
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
    out.flush();
    if (!out) {
      std::error_code ignored;
      fs::remove(tmp, ignored);
      throw std::runtime_error("cannot write " + path.filename().string());
    }
  }
  fs::rename(tmp, path);
}

struct Fighter {
  fs::path folder;   // .../UFC2012_CAF_00N
  std::string label; // "<edition folder> / UFC2012_CAF_00N"
  bool valid = false;
  uint32_t credits = 0;
  int attrs[AttrCount] = {};
  bool attrs_differ = false;  // the three copies disagree (the editor writes them equal)
  std::string name;           // UTF-8, empty if the slot has none
  bool career = false;        // any attribute above 0: unused slots keep a default name with every attribute at 0
  int actions = 0, wins = 0, losses = 0, draws = 0;
};

inline uint32_t ReadU32(const Bytes& f, size_t at) {
  return uint32_t(f[at]) << 24 | uint32_t(f[at + 1]) << 16 | uint32_t(f[at + 2]) << 8 | f[at + 3];
}
inline std::string NameOf(const Bytes& f) {
  std::string out;
  for (size_t i = 0; i < NameChars && Name + 2 * i + 1 < f.size(); ++i) {
    uint32_t c = uint32_t(f[Name + 2 * i]) << 8 | f[Name + 2 * i + 1];
    if (c == 0) break;
    if (c >= 0xD800 && c <= 0xDFFF) c = '?';  // the game's keyboard has no characters outside the BMP
    if (c < 0x80) out += char(c);
    else if (c < 0x800) { out += char(0xC0 | c >> 6); out += char(0x80 | (c & 0x3F)); }
    else { out += char(0xE0 | c >> 12); out += char(0x80 | (c >> 6 & 0x3F)); out += char(0x80 | (c & 0x3F)); }
  }
  return out;
}
inline Fighter Load(const fs::path& folder) {
  Fighter out;
  out.folder = folder;
  out.label = folder.filename().string();
  const auto f = ReadFile(folder / "CAFPRM.DAT");
  out.valid = Valid(f, Layout::Prm);
  if (f.size() < MinimumSize(Layout::Prm)) return out;
  out.credits = ReadU32(f, Credits);
  for (int i = 0; i < AttrCount; ++i) {
    out.attrs[i] = f[AttrCopies[0] + i];
    if (f[AttrCopies[1] + i] != f[AttrCopies[0] + i] || f[AttrCopies[2] + i] != f[AttrCopies[0] + i]) out.attrs_differ = true;
  }
  out.actions = f[Actions];
  out.wins = f[Wins];
  out.losses = f[Losses];
  out.draws = f[Draws];
  out.name = NameOf(f);
  out.career = std::any_of(std::begin(out.attrs), std::end(out.attrs), [](int v) { return v > 0; });
  return out;
}
// Folders and files under the user folder, depth-first with an explicit stack: a failing folder is skipped instead of
// ending the walk (the recursive iterator also returned the last folder twice on WSL's drvfs).
template <class Visit>
inline void Walk(const fs::path& user, int max_depth, Visit visit) {
  std::vector<std::pair<fs::path, int>> stack{{user, 0}};
  while (!stack.empty()) {
    auto [folder, depth] = stack.back();
    stack.pop_back();
    std::error_code ec;
    for (fs::directory_iterator it(folder, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end;
         it.increment(ec)) {
      std::error_code type;
      const bool directory = it->is_directory(type);
      if (visit(it->path(), directory) && directory && depth < max_depth) stack.push_back({it->path(), depth + 1});
    }
  }
}
// "<edition folder> / <profile> / UFC2012_CAF_00N": the user folder holds both editions and every profile.
inline std::string LabelOf(const fs::path& folder, const fs::path& user) {
  std::error_code ec;
  const auto relative = fs::relative(folder, user, ec);
  if (ec) return folder.filename().string();
  std::vector<std::string> parts;
  for (const auto& part : relative) parts.push_back(part.string());
  std::string label = parts.empty() ? folder.filename().string() : parts.front();
  if (parts.size() > 2) label += " / " + parts[1].substr(0, 8);
  return label + " / " + folder.filename().string();
}
// The Career fighters of every profile and edition under the installation's user folder.
inline std::vector<Fighter> List(const fs::path& user) {
  std::vector<Fighter> out;
  std::error_code ec;
  if (!fs::is_directory(user, ec)) return out;
  Walk(user, 5, [&](const fs::path& path, bool directory) {
    if (!directory) return false;
    if (Upper(path.filename().string()).rfind("UFC2012_CAF_", 0) != 0) return true;
    std::error_code file;
    if (fs::is_regular_file(path / "CAFPRM.DAT", file)) {
      try {
        auto fighter = Load(path);
        fighter.label = LabelOf(path, user);
        out.push_back(std::move(fighter));
      } catch (...) {
      }
    }
    return false;
  });
  std::sort(out.begin(), out.end(), [](const Fighter& a, const Fighter& b) { return a.label < b.label; });
  return out;
}

inline std::string Stamp() {
  const auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
  std::tm tm{};
#ifdef _WIN32
  localtime_s(&tm, &now);
#else
  localtime_r(&now, &tm);
#endif
  char text[32];
  std::strftime(text, sizeof text, "%Y%m%d-%H%M%S", &tm);
  return text;
}

// Writes the edited fields into CAFPRM.DAT and signs it again. Refuses a file whose digest is already wrong, copies
// the fighter's folder to backups/save-editor-<stamp>/ first, and reads the file back before reporting success.
// Only the attributes that differ from `loaded` are written (to the three copies, as tested in game): the copy at 0xC4
// holds other values in untouched saves (e.g. 78 for a cardio of 77), so it is left alone otherwise.
// Returns the backup folder.
inline fs::path Write(const Fighter& edited, const Fighter& loaded, const fs::path& backups) {
  const auto file = edited.folder / "CAFPRM.DAT";
  auto f = ReadFile(file);
  if (!Valid(f, Layout::Prm)) throw std::runtime_error("CAFPRM.DAT digest already wrong");
  if (edited.credits > MaxCredits) throw std::runtime_error("credits out of range");
  for (int v : edited.attrs) if (v < 0 || v > 100) throw std::runtime_error("attribute out of range");
  for (int v : {edited.actions, edited.wins, edited.losses, edited.draws})
    if (v < 0 || v > 255) throw std::runtime_error("value out of range");
  const auto backup = backups / ("save-editor-" + Stamp()) / edited.folder.filename();
  fs::create_directories(backup.parent_path());
  fs::copy(edited.folder, backup, fs::copy_options::recursive);
  for (int b = 0; b < 4; ++b) f[Credits + b] = uint8_t(edited.credits >> (24 - 8 * b));
  for (int i = 0; i < AttrCount; ++i)
    if (edited.attrs[i] != loaded.attrs[i])
      for (size_t copy : AttrCopies) f[copy + i] = uint8_t(edited.attrs[i]);
  f[Actions] = uint8_t(edited.actions);
  f[Wins] = uint8_t(edited.wins);
  f[Losses] = uint8_t(edited.losses);
  f[Draws] = uint8_t(edited.draws);
  Sign(f, Layout::Prm);
  WriteFileAtomic(file, f);
  if (ReadFile(file) != f || !ValidFile(file)) throw std::runtime_error("CAFPRM.DAT did not read back signed");
  return backup.parent_path();
}

struct Check {
  int files = 0;
  std::vector<fs::path> bad;
};
// Both digests of every .DAT in the game's save containers (UFC2012_* folders) under the user folder: diagnoses saves
// the game calls corrupted. Downloaded content (ban_*.dat in hash-named folders) has no digest and is left out.
inline Check VerifyAll(const fs::path& user) {
  Check out;
  std::error_code ec;
  if (!fs::is_directory(user, ec)) return out;
  Walk(user, 6, [&](const fs::path& path, bool directory) {
    if (directory) return true;
    if (Upper(path.extension().string()) != ".DAT" ||
        Upper(path.parent_path().filename().string()).rfind("UFC2012_", 0) != 0)
      return false;
    ++out.files;
    if (!ValidFile(path)) out.bad.push_back(path);
    return false;
  });
  std::sort(out.bad.begin(), out.bad.end());
  return out;
}
}  // namespace ufc::save_editor
