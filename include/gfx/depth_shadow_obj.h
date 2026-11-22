#pragma once

// gfx::DepthShadowObj (RTTI names): the cascaded depth shadow of the dynamic objects. Only the
// members the decompiled code reads are mapped; their names are invented (NAME_PROVENANCE.md).

#include <functional>
#include <memory>

#include "gfx/gaussian_filter.h"
#include "gfx/render_obj.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "types.h"

namespace gfx {

namespace element {
class Manager;
}

class DepthShadowObj : public RenderObj {
public:
    // Hands the object to the manager's delayed deletion (0x710091a028).
    bool destroy() override;

    DepthShadowObj(Manager& manager, int preset);  // 0x7100915f00

    // Draws the shadow casters of cascade `index` into its depth map (0x7100919248).
    void _drawCommon(CommandBuffer& buffer, int index, bool, bool);
    // Blurs the depth map of cascade `index` once something was drawn into it (0x710091a280).
    void _drawBlur(CommandBuffer& buffer, int index, bool drawn, bool late, bool);

    // Switches to the shadow preset `name` (0x710091aae8).
    void changePreset(const char* name);

    u8 pad_598[0x5c0 - 0x598];
    element::Manager* m_Elements[2];  // 0x5c0: what each cascade draws
    u8 pad_5d0[0x5e4 - 0x5d0];
    bool m_IncludesHiddenShapes;      // 0x5e4: also draws the shapes that hide their depth shadow
    // Set by the *_DynamicObjShadow natives.
    u8 pad_5e5[0x9f0 - 0x5e5];
    f32 m_CascadeSplitNearMiddle;   // 0x9f0
    f32 m_CascadeSplitMiddleFar;    // 0x9f4
    u8 pad_9f8[0x9fc - 0x9f8];
    f32 m_CascadeSplitFarFadeOut;   // 0x9fc
    u8 pad_a00[0xb80 - 0xa00];
    // Gives the box the shadow cascades cover (wld::GfxObj sets one from the map's collision).
    std::function<bool(nn::util::Vector3f&, nn::util::Vector3f&)> m_GetCastBox;  // 0xb80
    u8 pad_bb0[0xbe0 - 0xbb0];
    // Draw other shadow casters into the map, true when something was drawn (wld::GfxObj sets
    // the effects' (0), the grass's (1 and 4)).
    std::function<bool(CommandBuffer&)> m_ExtraCasters[5];  // 0xbe0
    u8 pad_cd0[0xe20 - 0xcd0];
    f32 m_VolumeExtrudeDist;        // 0xe20
    u8 pad_e24[0xe25 - 0xe24];
    bool m_AutoSplitsCascade;       // 0xe25
    u8 pad_e26[0xe28 - 0xe26];
    f32 m_CascadeAutoSplitNear;     // 0xe28
    f32 m_CascadeAutoSplitFar;      // 0xe2c
    u8 pad_e30[0xe90 - 0xe30];
    bool m_UsesCustomLightDir;      // 0xe90
    f32 m_CustomLightAzimuth;       // 0xe94
    f32 m_CustomLightAltitude;      // 0xe98
    u8 pad_e9c[0xeb0 - 0xe9c];
    std::unique_ptr<GaussianFilter> m_GaussianFilter;  // 0xeb0
    u8 pad_eb8[0xff8 - 0xeb8];
    util::TextureSet m_LightIdMap;  // 0xff8: one row as wide as the first cascade's map
    u8 pad_1090[0x14b8 - 0x1090];
    nn::gfx::DepthStencilState m_NoDepth;  // 0x14b8: no depth test or write
    nn::gfx::RasterizerState m_BlurRasterizer;  // 0x14d4
    u8 pad_1504[0x1508 - 0x1504];
    util::Sampler m_BorderLinearSampler;  // 0x1508
    util::Sampler m_BorderPointSampler;   // 0x1588
    u8 pad_1608[0x160c - 0x1608];
    s32 m_Preset;                   // 0x160c: the row of the map size table
    u8 pad_1610[0x1614 - 0x1610];
    f32 m_BlurIntensity;            // 0x1614
    f32 m_BlurBias;                 // 0x1618
    u8 pad_161c[0x1639 - 0x161c];
    bool m_SkipsNegativeLayers;     // 0x1639: elements of a negative layer cast no shadow
};

}  // namespace gfx
