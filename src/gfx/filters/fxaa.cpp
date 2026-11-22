// gfx::filters::Fxaa, the anti-aliasing pass (see include/gfx/script_targets.h).

#include "gfx/manager.h"
#include "gfx/script_targets.h"

namespace gfx {
namespace filters {

namespace {

// The constant buffer of the pass (0x30 bytes, the size bound in draw).
struct FxaaParams {
    f32 m_TexelSize[4];    // 0x00: x and y
    f32 m_LumaWeights[4];  // 0x10: r, g and b
    f32 m_Sepia[4];        // 0x20: the colour, then its alpha
};

}  // namespace

Fxaa::~Fxaa() {
    m_Sampler.Finalize(&m_Manager->m_Device);
    m_Uniform.finalize();
}

void Fxaa::calc() {
    ScreenSpaceObj::calc();
    m_Uniform.m_Current ^= 1;
    Manager* manager = m_Manager;
    bool is3840Wide = manager->m_Width == 3840;
    bool is2160High = manager->m_Height == 2160;
    bool docked = manager->m_IsDocked;
    bool is4k = is3840Wide && is2160High;
    FxaaParams* params = static_cast<FxaaParams*>(m_Uniform.m_Buffers[m_Uniform.m_Current].Map());
    params->m_TexelSize[0] = (is4k ? 1.0f / 3840.0f : (docked ? 1.0f / 1920.0f : 1.0f / 1280.0f)) * m_TexelScaleX;
    params->m_TexelSize[1] = (is4k ? 1.0f / 2160.0f : (docked ? 1.0f / 1080.0f : 1.0f / 720.0f)) * m_TexelScaleY;
    bool bt709 = m_UsesBt709Luma;
    f32 lumaR = bt709 ? 0.2126f : 0.299f;
    f32 lumaG = bt709 ? 0.7152f : 0.587f;
    f32 lumaB = bt709 ? 0.0722f : 0.114f;
    params->m_LumaWeights[0] = lumaR;
    params->m_LumaWeights[1] = lumaG;
    params->m_LumaWeights[2] = lumaB;
    params->m_Sepia[0] = m_SepiaColor.x;
    params->m_Sepia[1] = m_SepiaColor.y;
    params->m_Sepia[2] = m_SepiaColor.z;
    params->m_Sepia[3] = m_SepiaAlpha;
    m_Uniform.unmap();
}

}  // namespace filters
}  // namespace gfx
