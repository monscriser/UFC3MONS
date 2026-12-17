// NativeXRenderer (UFC3MONS) - see hd_textures.h.

#include "hd_textures.h"

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/hash.h>
#include <rex/logging.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <unordered_map>
#include <unordered_set>

REXCVAR_DEFINE_STRING(native_x_renderer_hd_textures, "", "NativeXRenderer",
                      "UFC3MONS: folder of an HD texture pack (empty: the game's own textures)");
REXCVAR_DEFINE_STRING(native_x_renderer_button_icons, "", "NativeXRenderer",
                      "UFC3MONS: folder of replacement button icons, read before the HD texture pack (empty: the game's own)");
REXCVAR_DEFINE_STRING(native_x_renderer_aspect_textures, "", "NativeXRenderer",
                      "UFC3MONS: folder of aspect-ratio replacement textures (subfolders 21x9, 32x9)");
REXCVAR_DEFINE_STRING(native_x_renderer_dump_textures, "", "NativeXRenderer",
                      "UFC3MONS: folder that receives the game's textures as DDS files (empty: none)");

namespace native_x_renderer {

using namespace Diligent;

namespace {

constexpr uint32_t FourCC(const char (&text)[5]) {
  return uint32_t(uint8_t(text[0])) | uint32_t(uint8_t(text[1])) << 8 | uint32_t(uint8_t(text[2])) << 16 |
         uint32_t(uint8_t(text[3])) << 24;
}

std::filesystem::path Folder(const std::string& utf8) { return std::filesystem::path(std::u8string(utf8.begin(), utf8.end())); }

std::string g_aspect_profile;
std::unordered_set<std::string> g_aspect_names;

std::filesystem::path ResolveAspectFolder() {
  if (g_aspect_profile.empty()) return {};
  std::error_code ec;
  const std::string cvar_dir = REXCVAR_GET(native_x_renderer_aspect_textures);
  if (!cvar_dir.empty()) {
    const auto p = Folder(cvar_dir) / g_aspect_profile;
    if (std::filesystem::is_directory(p, ec)) return p;
  }
  const auto exe_dir = rex::filesystem::GetExecutableFolder();
  for (const auto& candidate : {exe_dir / "aspect-textures" / g_aspect_profile,
                                exe_dir / "assets" / "aspect-textures" / g_aspect_profile}) {
    if (std::filesystem::is_directory(candidate, ec)) return candidate;
  }
  return {};
}

// The pack's files by texture name, listed once.
const std::unordered_map<std::string, std::filesystem::path>& Pack() {
  static const auto pack = [] {
    std::unordered_map<std::string, std::filesystem::path> files;
    if (const auto aspect_dir = ResolveAspectFolder(); !aspect_dir.empty()) {
      std::error_code error;
      for (std::filesystem::recursive_directory_iterator it(aspect_dir, error), end; !error && it != end;
           it.increment(error)) {
        if (it->path().extension() == ".dds") {
          const std::string stem = it->path().stem().string();
          if (files.emplace(stem, it->path()).second) g_aspect_names.insert(stem);
        }
      }
      if (!g_aspect_names.empty()) {
        REXLOG_INFO("[nxr-hd] {} aspect-ratio ({}) textures loaded from {}", g_aspect_names.size(), g_aspect_profile,
                    aspect_dir.string());
      }
    }
    for (const std::string& folder : {REXCVAR_GET(native_x_renderer_button_icons), REXCVAR_GET(native_x_renderer_hd_textures)}) {
      if (folder.empty()) continue;
      std::error_code error;
      for (std::filesystem::recursive_directory_iterator it(Folder(folder), error), end; !error && it != end;
           it.increment(error)) {
        if (it->path().extension() == ".dds") files.emplace(it->path().stem().string(), it->path());
      }
    }
    REXLOG_INFO("[nxr-hd] {} textures in the pack", files.size());
    return files;
  }();
  return pack;
}

RefCntAutoPtr<ITexture> LoadDds(IRenderDevice* device, const std::vector<char>& data, uint64_t& size) {
  auto word = [&](size_t offset) {
    uint32_t value;
    std::memcpy(&value, data.data() + offset, 4);
    return value;
  };
  if (data.size() < 128 || word(0) != FourCC("DDS ") || word(4) != 124) return {};
  size_t offset = 128;
  TEXTURE_FORMAT format = TEX_FORMAT_UNKNOWN;
  const bool plain = !word(84) && word(88) == 32 && word(92) == 0xFF;  // RGBA, 8 bits each: the launcher's button icons
  if (plain) format = TEX_FORMAT_RGBA8_UNORM;
  if (word(84) == FourCC("DXT1")) format = TEX_FORMAT_BC1_UNORM;
  if (word(84) == FourCC("DXT5")) format = TEX_FORMAT_BC3_UNORM;
  if (word(84) == FourCC("DX10") && data.size() >= 148) {
    offset = 148;
    if (word(128) == 71) format = TEX_FORMAT_BC1_UNORM;  // DXGI_FORMAT values
    if (word(128) == 77) format = TEX_FORMAT_BC3_UNORM;
    if (word(128) == 98) format = TEX_FORMAT_BC7_UNORM;
  }
  const uint32_t height = word(12), width = word(16), levels = std::max(word(28), 1u);
  if (format == TEX_FORMAT_UNKNOWN || !width || !height || width > 8192 || height > 8192 || (width | height) & 3 ||
      levels > 14 || std::max(width, height) >> (levels - 1) == 0) {
    return {};
  }
  std::vector<TextureSubResData> sources;
  const size_t first = offset;
  for (uint32_t i = 0; i < levels; ++i) {
    const uint64_t columns = std::max(width >> i, 1u), rows = std::max(height >> i, 1u);
    const uint64_t pitch = plain ? columns * 4 : (columns + 3) / 4 * (format == TEX_FORMAT_BC1_UNORM ? 8 : 16);
    const uint64_t bytes = pitch * (plain ? rows : (rows + 3) / 4);
    if (bytes > data.size() - offset) return {};
    sources.emplace_back(data.data() + offset, pitch);
    offset += size_t(bytes);
  }
  TextureDesc desc;
  desc.Name = "NativeXRenderer HD texture";
  desc.Type = RESOURCE_DIM_TEX_2D_ARRAY;  // what the translated shaders sample
  desc.Width = width;
  desc.Height = height;
  desc.ArraySize = 1;
  desc.MipLevels = levels;
  desc.Format = format;
  desc.Usage = USAGE_IMMUTABLE;
  desc.BindFlags = BIND_SHADER_RESOURCE;
  TextureData initial{sources.data(), levels};
  RefCntAutoPtr<ITexture> texture;
  device->CreateTexture(desc, &initial, &texture);
  size = offset - first;
  return texture;
}

void Dump(const std::filesystem::path& folder, const std::string& name, bool bc3, uint32_t width, uint32_t height,
          const std::vector<uint64_t>& blocks) {
  const std::filesystem::path path = folder / (name + ".dds");
  std::error_code error;
  if (std::filesystem::exists(path, error)) return;
  std::filesystem::create_directories(folder, error);
  std::array<uint32_t, 32> header{};
  header[0] = FourCC("DDS ");
  header[1] = 124;
  header[2] = 0x81007;  // caps, height, width, pixel format, linear size
  header[3] = height;
  header[4] = width;
  header[5] = uint32_t(blocks.size() * 8);
  header[7] = 1;
  header[19] = 32;
  header[20] = 4;  // FourCC
  header[21] = bc3 ? FourCC("DXT5") : FourCC("DXT1");
  header[27] = 0x1000;  // texture
  std::ofstream file(path, std::ios::binary);
  file.write(reinterpret_cast<const char*>(header.data()), sizeof(header));
  file.write(reinterpret_cast<const char*>(blocks.data()), std::streamsize(blocks.size() * 8));
}

}  // namespace

void SetAspectTextureProfile(const std::string& profile) { g_aspect_profile = profile; }

bool IsAspectTextureName(const std::string& name) { return !name.empty() && g_aspect_names.contains(name); }

bool HdTexturesOn() {
  static const bool on =
      !REXCVAR_GET(native_x_renderer_hd_textures).empty() || !REXCVAR_GET(native_x_renderer_button_icons).empty() ||
      !REXCVAR_GET(native_x_renderer_dump_textures).empty() || !ResolveAspectFolder().empty();
  return on;
}

std::string HdName(bool bc3, uint32_t width, uint32_t height,
                   const std::function<BcBlock(uint32_t x, uint32_t y)>& block) {
  std::vector<uint64_t> blocks;
  const uint32_t columns = (width + 3) / 4, rows = (height + 3) / 4;
  blocks.reserve(size_t(columns) * rows * (bc3 ? 2 : 1));
  for (uint32_t y = 0; y < rows; ++y) {
    for (uint32_t x = 0; x < columns; ++x) {
      const BcBlock b = block(x, y);
      if (bc3) blocks.push_back(b.alpha);
      blocks.push_back(b.color);
    }
  }
  const std::string name =
      fmt::format("{:016x}_{}x{}_{}", XXH3_64bits(blocks.data(), blocks.size() * 8), width, height, bc3 ? "bc3" : "bc1");
  const std::string folder = REXCVAR_GET(native_x_renderer_dump_textures);
  if (!folder.empty()) Dump(Folder(folder), name, bc3, width, height, blocks);
  return Pack().contains(name) ? name : std::string();
}

std::future<std::vector<char>> ReadHdFile(const std::string& name) {
  return std::async(std::launch::async, [path = Pack().at(name)] {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    std::vector<char> data(file ? size_t(file.tellg()) : 0);
    file.seekg(0);
    if (!file.read(data.data(), std::streamsize(data.size()))) data.clear();
    return data;
  });
}

RefCntAutoPtr<ITexture> CreateHdTexture(IRenderDevice* device, const std::string& name, const std::vector<char>& data,
                                        uint64_t& size) {
  RefCntAutoPtr<ITexture> texture = LoadDds(device, data, size);
  if (texture) {
    REXLOG_INFO("[nxr-hd] {} replaced by {}x{}", name, texture->GetDesc().Width, texture->GetDesc().Height);
  } else {
    REXLOG_WARN("[nxr-hd] {} could not be read: the game's own texture stays", name);
  }
  return texture;
}

}  // namespace native_x_renderer
