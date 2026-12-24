#pragma once

// gfx::SharpenShaders: five shaders kept together, the "filter" copy shader and the four "correct" shaders of
// the sharpen variations (PreHUD keeps one, and gfx::OffscreenComponent one with its own five).

#include <memory>

#include "types.h"

namespace gfx {

class Shader;

/** The shaders of the sharpening of the picture, and the one that copies it. */
struct SharpenShaders {
    ~SharpenShaders();

    static const s32 SHADER_COUNT = 5;
    std::shared_ptr<Shader> m_Shaders[SHADER_COUNT];  // 0x00
    std::shared_ptr<Shader>& copy() { return m_Shaders[0]; }                  // "filter"/"copy"
    std::shared_ptr<Shader>& sharpen(s32 i) { return m_Shaders[1 + i]; }       // "sharpen" 0 to 3
};
static_assert(sizeof(SharpenShaders) == 0x50, "SharpenShaders layout");

}  // namespace gfx
