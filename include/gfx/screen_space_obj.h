#pragma once

// gfx::ScreenSpaceObj: a render object that draws one full-screen triangle with its own blend,
// depth-stencil and rasterizer states (RTTI name; gfx::ExponentialFog and gfx::FinalObj derive
// from it). Member names are invented (NAME_PROVENANCE.md).

#include "gfx/render_obj.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "types.h"

namespace gfx {

class ScreenSpaceObj : public RenderObj {
public:
    // How the object blends and tests the stencil (RTTI gfx::ScreenSpaceObj::InitArg).
    struct InitArg {
        InitArg() = default;
        // Only the blend mode: the stencil settings are cleared as a whole and given their
        // defaults, then the mode is set (CaptureImage and others).
        explicit InitArg(s32 mode) : m_Stencil() { m_BlendMode = mode; }
        InitArg(s32 mode, bool test, u8 ref, u8 readMask, u8 writeMask, nn::gfx::ComparisonFunction function,
                bool clears)
            : m_BlendMode(mode), m_Stencil{test, ref, readMask, writeMask, function, clears} {}
        // Stencil settings over an argument cleared as a whole (blend mode 0, no stencil clear).
        // FAKE: invented constructor (docs/FAKES.md): main clears the 16 bytes in place and then
        // stores these five fields (gfx::post::Dof).
        InitArg(bool test, u8 ref, u8 readMask, u8 writeMask, nn::gfx::ComparisonFunction function) {
            std::memset(this, 0, sizeof(*this));
            m_Stencil.m_StencilTest = test;
            m_Stencil.m_StencilRef = ref;
            m_Stencil.m_StencilReadMask = readMask;
            m_Stencil.m_StencilWriteMask = writeMask;
            m_Stencil.m_StencilFunction = function;
        }

        s32 m_BlendMode;                                  // 0x00: see util::InitializeBlendState
        struct StencilArg {
            bool m_StencilTest = false;                                              // 0x04
            u8 m_StencilRef = 0;                                                     // 0x05
            u8 m_StencilReadMask = 0xff;                                             // 0x06
            u8 m_StencilWriteMask = 0xff;                                            // 0x07
            nn::gfx::ComparisonFunction m_StencilFunction = nn::gfx::ComparisonFunction_Equal;  // 0x08
            bool m_ClearsStencil = false;  // 0x0c: zero the stencil where the depth test passes
        } m_Stencil;  // 0x04
    };

    ScreenSpaceObj(Manager& manager, const InitArg& arg);  // 0x710090df14
    ~ScreenSpaceObj() override;                            // 0x710090e114

    // Hands the object to the manager's delayed deletion (0x710090e304).
    bool destroy() override;
    // Follows the manager's screen size (0x710090e3cc).
    void calc() override;
    void draw(CommandBuffer& buffer) override;  // 0x710090e404

    nn::gfx::BlendState m_Blend;                // 0x598
    nn::gfx::DepthStencilState m_DepthStencil;  // 0x5c0: no depth test
    nn::gfx::RasterizerState m_Rasterizer;      // 0x5dc
    s32 m_Width = 0;                            // 0x60c
    s32 m_Height = 0;                           // 0x610
};

}  // namespace gfx
