#pragma once

// gfx::SharpenShaders (the name is invented): five shaders kept together, the "filter" copy shader
// and the four "correct" shaders of the sharpen variations (PreHUD keeps one at 0x630,
// gfx::OffscreenComponent one at 0x1b0, with its own five). Its destructor is the only code of
// its own (0x7100385a9c).

#include <memory>

#include "types.h"

namespace gfx {

class Shader;

struct SharpenShaders {
    ~SharpenShaders();

    static const s32 SHADER_COUNT = 5;
    std::shared_ptr<Shader> m_Shaders[SHADER_COUNT];  // 0x00
    std::shared_ptr<Shader>& copy() { return m_Shaders[0]; }                  // "filter"/"copy"
    std::shared_ptr<Shader>& sharpen(s32 i) { return m_Shaders[1 + i]; }       // "sharpen" 0 to 3
};
static_assert(sizeof(SharpenShaders) == 0x50, "SharpenShaders layout");

}  // namespace gfx
