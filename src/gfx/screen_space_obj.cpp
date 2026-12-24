// gfx::ScreenSpaceObj: a render object that draws one full-screen triangle with its own blend, depth-stencil
// and rasterizer states.

#include "gfx/screen_space_obj.h"

#include "gfx/manager.h"
#include "gfx/util/state.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

ScreenSpaceObj::ScreenSpaceObj(Manager& manager, const InitArg& arg) : RenderObj(manager) {
    {
        nn::gfx::Device* device = &g_Manager->m_Device;
        nn::gfx::RasterizerStateInfo info = {};
        info.SetDefault();
        info.SetFillMode(nn::gfx::FillMode_Solid);
        info.SetCullMode(nn::gfx::CullMode_Back);
        info.SetPrimitiveTopologyType(nn::gfx::PrimitiveTopologyType_Triangle);
        info.SetDepthClipEnabled(true);
        info.SetScissorEnabled(true);
        m_Rasterizer.Initialize(device, info);
    }
    util::InitializeDepthStencilState(&m_DepthStencil, [&arg](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(false);
        info.SetDepthWriteEnabled(false);
        if (arg.m_Stencil.m_StencilTest) {
            info.SetStencilTestEnabled(true);
            info.SetStencilReadMask(arg.m_Stencil.m_StencilReadMask);
            info.SetStencilWriteMask(arg.m_Stencil.m_StencilWriteMask);
            nn::gfx::StencilStateInfo& front = info.EditFrontStencilStateInfo();
            front.SetStencilRef(arg.m_Stencil.m_StencilRef);
            front.SetComparisonFunction(arg.m_Stencil.m_StencilFunction);
            if (arg.m_Stencil.m_ClearsStencil) {
                front.SetDepthPassOperation(nn::gfx::StencilOperation_Zero);
            }
        }
    });
    util::InitializeBlendState(&m_Blend, arg.m_BlendMode, 1, 0xf, false);
}

ScreenSpaceObj::~ScreenSpaceObj() {
    nn::gfx::Device* device = &g_Manager->m_Device;
    m_Rasterizer.Finalize(device);
    m_DepthStencil.Finalize(&g_Manager->m_Device);
    util::FinalizeBlendState(&m_Blend);
}

/** Hands the object to the manager's delayed deletion. */
bool ScreenSpaceObj::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

/** Takes over the manager's screen size. */
void ScreenSpaceObj::calc() {
    s32 width = g_Manager->m_Width;
    s32 height = g_Manager->m_Height;
    if (width != m_Width || height != m_Height) {
        m_Width = width;
        m_Height = height;
    }
}

/** Covers the screen with one triangle, using the pass's states and whatever shader is loaded. */
void ScreenSpaceObj::draw(CommandBuffer& buffer) {
    buffer.current().SetBlendState(&m_Blend);
    buffer.current().SetDepthStencilState(&m_DepthStencil);
    buffer.current().SetRasterizerState(&m_Rasterizer);
    nvnCommandBufferDrawArrays(buffer.currentNvn(), NVN_DRAW_PRIMITIVE_TRIANGLES, 0, 3);
}

}  // namespace gfx
