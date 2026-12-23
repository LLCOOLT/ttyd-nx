#pragma once

// gfx::SsaoObj, the screen-space ambient occlusion pass (RTTI: gfx::ScreenSpaceObj, private
// gfx::UtilMixin at 0x618). Parameter names come from its property set ("ssao": "radius",
// "bias", "power_exponent", "applyOnlyChara", "applyOnlyAR"); the other member names are invented
// (NAME_PROVENANCE.md).

#include <memory>

#include "gfx/screen_space_obj.h"
#include "gfx/shader.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "gfx/util_mixin.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "types.h"

namespace gfx {

class Camera;

class SsaoObj : public ScreenSpaceObj, private UtilMixin {
public:
    // The constant buffer of the shaders.
    struct Params {
        f32 m_ScreenSize[2];      // 0x00
        f32 m_DepthScale[2];      // 0x08: from the camera's near and far planes
        f32 m_ViewScale[2];       // 0x10: from the projection's diagonal
        f32 m_ViewOffset[2];      // 0x18
        f32 m_Radius;             // 0x20
        f32 m_Bias;               // 0x24
        f32 m_PowerExponent;      // 0x28
        f32 m_Intensity;          // 0x2c
    };

    explicit SsaoObj(Manager& manager);  // 0x710037fbcc
    ~SsaoObj() override;                 // 0x7100380410

    void calc() override;                       // 0x710038062c
    void draw(CommandBuffer& buffer) override;  // 0x7100380770
    // Draws the pass; draw passes false, the after-reflection copy true (0x7100380778; provisional
    // name, the flag is not traced).
    void drawEx(CommandBuffer& buffer, bool afterReflection);
    // Event 0 resizes the occlusion texture to the screen size in `arg` (two floats); event 1
    // resets the intensity (0x7100380f20).
    bool onEvent(s32 event, const void* arg) override;
    // The "ssao" parameters (0x7100380ffc).
    void exchangeParams(ParamArchive& archive) override;

    void* pad_630 = nullptr;          // 0x630: zeroed, not read by the object's functions
    const Camera* m_Camera = nullptr;  // 0x638
    std::shared_ptr<Shader> m_Shader;             // 0x640
    std::shared_ptr<Shader> m_CharaShader;        // 0x650: the variation for characters only
    std::shared_ptr<Shader> m_ClearShader;        // 0x660
    util::TextureSet m_Occlusion;                 // 0x670: the occlusion, before the blur
    bool m_IsOcclusionCleared = true;             // 0x708
    UniformBuffer m_UniformBuffer;                // 0x710
    util::Sampler m_PointSampler;                 // 0x7b0
    util::Sampler m_LinearSampler;                // 0x830
    nn::gfx::DepthStencilState m_StencilTests[2];  // 0x8b0: stencil reference 0x40 and 0x48
    nn::gfx::DepthStencilState m_CharaStencilTest;  // 0x8e8
    nn::gfx::DepthStencilState m_ARStencilTest;     // 0x904
    bool m_IsHidden = false;            // 0x920: the inverse of the "visible" property
    f32 m_Radius = 2.0f;                // 0x924
    f32 m_Bias = 0.5f;                  // 0x928
    f32 m_PowerExponent = 5.0f;         // 0x92c
    f32 m_Intensity = 1.0f;             // 0x930
    bool m_AppliesOnlyToChara = false;  // 0x934
    bool m_UsesStencil = true;          // 0x935
    bool m_AppliesOnlyToAR = false;     // 0x936
};
static_assert(sizeof(SsaoObj) == 0x940, "SsaoObj layout");
static_assert(offsetof(SsaoObj, m_Camera) == 0x638, "SsaoObj layout");
static_assert(offsetof(SsaoObj, m_IsOcclusionCleared) == 0x708, "SsaoObj layout");
static_assert(offsetof(SsaoObj, m_IsHidden) == 0x920, "SsaoObj layout");
static_assert(offsetof(SsaoObj, m_AppliesOnlyToAR) == 0x936, "SsaoObj layout");
static_assert(sizeof(SsaoObj::Params) == 0x30, "SsaoObj::Params layout");
static_assert(offsetof(SsaoObj::Params, m_Intensity) == 0x2c, "SsaoObj::Params layout");

}  // namespace gfx
