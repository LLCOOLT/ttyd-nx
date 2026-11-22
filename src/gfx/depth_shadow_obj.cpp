// gfx::DepthShadowObj.
//
// Lambda numbers: main numbers the element filters of _drawCommon $_0-$_3 and the constructor's
// state lambdas $_4-$_7, so
// the constructor comes after _drawCommon here. _drawBlur's pass helper is $_8 and its three
// constant buffer set-ups $_9-$_11.

#include "gfx/depth_shadow_obj.h"

#include "gfx/element.h"
#include "gfx/manager.h"
#include "gfx/shape.h"
#include "gfx/util/state.h"

namespace gfx {

static_assert(offsetof(DepthShadowObj, m_Elements) == 0x5c0, "");
static_assert(offsetof(DepthShadowObj, m_LightIdMap) == 0xff8, "");
static_assert(offsetof(DepthShadowObj, m_NoDepth) == 0x14b8, "");
static_assert(offsetof(DepthShadowObj, m_BorderPointSampler) == 0x1588, "");
static_assert(offsetof(DepthShadowObj, m_SkipsNegativeLayers) == 0x1639, "");

namespace {

// The depth map size of each cascade for each preset (0x7100d43968).
const s32 s_PresetMapSizes[12][3] = {
    {2048, 2048, 1024}, {2048, 1536, 1024}, {2048, 1024, 1024}, {1536, 1024, 1024},
    {1536, 1024, 768},  {1536, 768, 768},   {1024, 1024, 1024}, {1024, 768, 768},
    {1024, 512, 512},   {512, 512, 512},    {512, 256, 256},    {256, 256, 256},
};

// The GPU address of the buffer `buffer` wrote last.
nn::gfx::GpuAddress GetGpuAddress(const UniformBuffer& buffer) {
    nn::gfx::GpuAddress address;
    buffer.getGpuAddress(&address);
    return address;
}

}  // namespace

// Incomplete: only the element pickups and their draws are written; the cascade set-up, the
// blur passes and the statistics are not decompiled yet, so the function stays U.
void DepthShadowObj::_drawCommon(CommandBuffer& buffer, int index, bool, bool late) {
    element::Manager* elements = m_Elements[index];
    bool includesHidden = m_IncludesHiddenShapes;
    bool hasLate = false;
    if (!late) {
        elements->pickup(
            [this, includesHidden, &hasLate](const element::Element* e) {
                Shape* shape = e->m_Owner.get<Shape>();
                if (!includesHidden && shape != nullptr && shape->m_HidesDepthShadow) {
                    return false;
                }
                bool castsLate = shape != nullptr && shape->m_CastsLateDepthShadow;
                if ((m_SkipsNegativeLayers && e->m_Layer < 0) || castsLate) {
                    hasLate = true;
                    return false;
                }
                return true;
            },
            0);
        elements->drawPicked(buffer, 5, 2);
        if (hasLate) {
            elements->pickup(
                [this, includesHidden](const element::Element* e) {
                    Shape* shape = e->m_Owner.get<Shape>();
                    if (!includesHidden && shape != nullptr && shape->m_HidesDepthShadow) {
                        return false;
                    }
                    bool castsLate = shape != nullptr && shape->m_CastsLateDepthShadow;
                    return (m_SkipsNegativeLayers && e->m_Layer < 0) || castsLate;
                },
                0);
            elements->drawPicked(buffer, 5, 2);
        }
    } else {
        elements->pickup(
            [this, &hasLate](const element::Element* e) {
                Shape* shape = e->m_Owner.get<Shape>();
                bool castsLate = shape != nullptr && shape->m_CastsLateDepthShadow;
                if ((m_SkipsNegativeLayers && e->m_Layer < 0) || castsLate) {
                    hasLate = true;
                    return false;
                }
                return true;
            },
            0);
        elements->drawPicked(buffer, 5, 2);
        if (hasLate) {
            elements->pickup(
                [this](const element::Element* e) {
                    Shape* shape = e->m_Owner.get<Shape>();
                    bool castsLate = shape != nullptr && shape->m_CastsLateDepthShadow;
                    return (m_SkipsNegativeLayers && e->m_Layer < 0) || castsLate;
                },
                0);
            elements->drawPicked(buffer, 5, 2);
        }
    }
}

// Incomplete: only the light id map, the border samplers and the no-depth state are written; the
// cascades, shaders and element managers are not decompiled yet, so the function stays U.
DepthShadowObj::DepthShadowObj(Manager& manager, int preset) : RenderObj(manager) {
    m_Preset = preset;
    m_LightIdMap.initialize(s_PresetMapSizes[m_Preset][0], 1, nn::gfx::ImageFormat_R32_Float, nullptr, nullptr,
                            [](nn::gfx::SamplerInfo& info) {
                                info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint);
                                info.SetAddressU(nn::gfx::TextureAddressMode_ClampToEdge);
                                info.SetAddressV(nn::gfx::TextureAddressMode_ClampToEdge);
                                info.SetAddressW(nn::gfx::TextureAddressMode_ClampToEdge);
                            });
    m_BorderLinearSampler.initialize([](nn::gfx::SamplerInfo& info) {
        info.SetBorderColorType(nn::gfx::TextureBorderColorType_White);
        info.SetFilterMode(nn::gfx::FilterMode_MinLinear_MagLinear_MipLinear);
        info.SetAddressU(nn::gfx::TextureAddressMode_ClampToBorder);
        info.SetAddressV(nn::gfx::TextureAddressMode_ClampToBorder);
    });
    m_BorderPointSampler.initialize([](nn::gfx::SamplerInfo& info) {
        info.SetBorderColorType(nn::gfx::TextureBorderColorType_White);
        info.SetFilterMode(nn::gfx::FilterMode_MinPoint_MagPoint_MipPoint);
        info.SetAddressU(nn::gfx::TextureAddressMode_ClampToBorder);
        info.SetAddressV(nn::gfx::TextureAddressMode_ClampToBorder);
    });
    util::InitializeDepthStencilState(&m_NoDepth, [](nn::gfx::DepthStencilStateInfo& info) {
        info.SetDepthTestEnabled(false);
        info.SetDepthWriteEnabled(false);
    });
}

// Incomplete: only the passes' set-up is written; the choice of the blur targets and the
// statistics are not decompiled yet, so the function stays U (and so does the pass, 0x710091a87c).
void DepthShadowObj::_drawBlur(CommandBuffer& buffer, int index, bool drawn, bool late, bool) {
    if (!drawn) {
        return;
    }
    auto drawPass = [this](CommandBuffer& buffer, const std::function<void(CommandBuffer&)>& setup) {
        buffer.current().SetDepthStencilState(&m_NoDepth);
        buffer.current().SetRasterizerState(&m_BlurRasterizer);
        setup(buffer);
    };
    if (late) {
        drawPass(buffer, [this](CommandBuffer& buffer) {
            UniformBuffer& params = m_GaussianFilter->m_ParamBuffer;
            buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, GetGpuAddress(params), params.m_Size);
            buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Compute, GetGpuAddress(params), params.m_Size);
        });
        return;
    }
    drawPass(buffer, [this](CommandBuffer& buffer) {
            UniformBuffer& params = m_GaussianFilter->m_ParamBuffer;
            buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, GetGpuAddress(params), params.m_Size);
            buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Compute, GetGpuAddress(params), params.m_Size);
        });
    drawPass(buffer, [this](CommandBuffer& buffer) {
            UniformBuffer& params = m_GaussianFilter->m_LateParamBuffer;
            buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, GetGpuAddress(params), params.m_Size);
            buffer.current().SetConstantBuffer(4, nn::gfx::ShaderStage_Compute, GetGpuAddress(params), params.m_Size);
        });
}

bool DepthShadowObj::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

}  // namespace gfx
