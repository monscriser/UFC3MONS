// NativeXRenderer (UFC3MONS) - extraction and replacement of the game's textures, for the optional HD texture pack.
//
// A texture is named after its own contents, so a pack works wherever the game keeps the texture in memory and whichever
// file it came from. Both folders are empty by default: nothing is hashed, read or written then.

#pragma once

#include "bc1_mips.h"

#include "RefCntAutoPtr.hpp"
#include "RenderDevice.h"
#include "Texture.h"

#include <future>
#include <string>
#include <vector>

namespace native_x_renderer {

bool HdTexturesOn();
void SetAspectTextureProfile(const std::string& profile);
bool IsAspectTextureName(const std::string& name);

// Writes the texture (BC1, or BC3 with `bc3`) to the extraction folder, and returns its name if the pack replaces it, or
// an empty string.
std::string HdName(bool bc3, uint32_t width, uint32_t height,
                   const std::function<BcBlock(uint32_t x, uint32_t y)>& block);

// The replacement's file, read on another thread.
std::future<std::vector<char>> ReadHdFile(const std::string& name);

// The texture a replacement's file holds, ready to sample, or null. `size` receives its bytes.
Diligent::RefCntAutoPtr<Diligent::ITexture> CreateHdTexture(Diligent::IRenderDevice* device, const std::string& name,
                                                            const std::vector<char>& data, uint64_t& size);

}  // namespace native_x_renderer
