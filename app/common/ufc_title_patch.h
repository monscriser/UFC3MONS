#pragma once

#include "ufc_library.h"
#include <rex/logging.h>
#include <fstream>
#include <iterator>

namespace ufc_title_patch {
template <typename Variant>
inline std::filesystem::path Prepare(const std::filesystem::path& game, const Variant& v,
                                     const unsigned char* blob, uint32_t offset_shift = 0) {
  const auto source = game / "DAT/hud" / v.file;
  if (!std::filesystem::is_regular_file(source) || ufc::Hash(source) != v.source) {
    REXLOG_WARN("[ufc-titles] file={} variant={} applied=false reason=unrecognized_source preserving=true", v.file, v.name);
    return {};
  }
  const auto target = ufc::Storage(game) / "compatibility/titles-v1" / (std::string(v.target) + ".pac");
  if (!std::filesystem::exists(target)) {
    std::ifstream in(source, std::ios::binary);
    std::string bytes((std::istreambuf_iterator<char>(in)), {});
    if (bytes.size() != v.file_size) return {};
    for (size_t i = 0; i < v.run_count; ++i) {
      const auto& r = v.runs[i];
      bytes.replace(r.offset + offset_shift, r.size, reinterpret_cast<const char*>(blob + r.blob), r.size);
    }
    ufc::AtomicText(target, bytes);
  }
  if (!std::filesystem::is_regular_file(target) || ufc::Hash(target) != v.target) {
    REXLOG_ERROR("[ufc-titles] file={} variant={} applied=false reason=signature_mismatch", v.file, v.name);
    return {};
  }
  return target;
}

}  // namespace ufc_title_patch
