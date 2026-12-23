#pragma once

// gfx::util helpers for the texture files (.bntx) of model files and the render targets.

#include <functional>

#include "nn/g3d/g3d_ResFile.h"
#include "nn/g3d/g3d_ResShader.h"
#include "nn/gfx/gfx_CommandBuffer.h"
#include "nn/gfx/gfx_ResTexture.h"
#include "types.h"

namespace gfx {
class ColorBuffer;
class CommandBuffer;
class DepthBuffer;
class Texture;
namespace util {
class Sampler;

/** Builds the textures and views of `file` and registers them with the manager. */
void InitializeTextureFile(nn::gfx::ResTextureFile* file);
/** Unregisters and destroys them. */
void FinalizeTextureFile(nn::gfx::ResTextureFile* file);
/**
 * Sets up the texture files embedded in a model file ("<name>.bntx" and the language's "<name>.<lang>.bntx")
 * and binds the materials' textures to them, the texture library standing in for the names they lack.
 */
void InitializeResFileTextures(nn::g3d::ResFile* file);
/** Finalizes those texture files (fs::ResFile's destructor). */
void FinalizeResFileTextures(nn::g3d::ResFile* file);
/**
 * Copies the image of each texture of `src` into the texture of `dst` with its name, format and size, on a
 * command buffer of its own.
 */
void CopyTextureMemory(nn::gfx::ResTextureFile* dst, nn::gfx::ResTextureFile* src);

/** Binds `texture` and `sampler` at every stage the program samples sampler `samplerIndex` in. */
void SetTextureAndSampler(nn::gfx::CommandBuffer* buffer, const nn::gfx::DescriptorSlot& texture,
                          const nn::gfx::DescriptorSlot& sampler, const nn::g3d::ResShaderProgram* program,
                          int samplerIndex);

/**
 * Makes `color` and `depth` (either may be null) the render targets; with `setViewport`, the viewport takes
 * the size of the first.
 */
void SetRenderTargets(CommandBuffer& buffer, ColorBuffer* color, DepthBuffer* depth, bool setViewport);

/**
 * Draws a screen-filling triangle into `target`: `setup` gets the target's view first, then `source` is bound
 * with `sampler` at pixel slot 0.
 */
void DrawFullScreen(CommandBuffer& buffer, Texture* source, ColorBuffer* target, const Sampler& sampler,
                    std::function<void(CommandBuffer&, nn::gfx::ColorTargetView*)> setup);

}  // namespace util
}  // namespace gfx
