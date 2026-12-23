#pragma once

// The texture file resources (BNTX) of the NintendoSDK's nn::gfx, as gfx::Manager reads them.
// Only the fields the manager uses are mapped.

// nn::gfx::ResTextureFile from the NintendoSDK (a .bntx texture file) and its textures. Only what
// the game's texture-file helpers use is declared; the offsets are read off their inlined copies.

#include "nn/g3d/g3d_SkeletonObj.h"
#include "nn/gfx/gfx_DescriptorSlot.h"
#include "nn/gfx/gfx_Texture.h"
#include "types.h"

namespace nn {
namespace gfx {

/** A dictionary of named resources (only its size is read). */
struct ResDicData {
    u32 signature;  // 0x00
    s32 count;      // 0x04
};
static_assert(offsetof(ResDicData, count) == 0x4, "ResDicData layout");

// ResTexture, ResTextureData and ResTextureFile are declared in nn/gfx/gfx_Texture.h (this header
// defined them a second time).

}  // namespace gfx
}  // namespace nn
