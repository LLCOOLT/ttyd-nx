#pragma once

// gfx::DepthShadowObj (RTTI names): the cascaded depth shadow of the dynamic objects. Only the
// members the decompiled code reads are mapped; their names are invented (NAME_PROVENANCE.md).

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "gfx/gaussian_filter.h"
#include "gfx/render_obj.h"
#include "gfx/uniform_buffer.h"
#include "gfx/util/sampler.h"
#include "nn/gfx/gfx_DepthStencilState.h"
#include "nn/gfx/gfx_State.h"
#include "nn/util/util_Vector.h"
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

    void exchangeParams(ParamArchive& archive) override;  // 0x710091af44

    // Takes the settings of the preset m_Params.m_CascadePreset names: automatic splits over its
    // range. Only inlined copies exist (exchangeParams, changePreset).
    void applyCascadePreset();

    // The distances between which the cascades are split automatically.
    struct SplitRange {
        f32 m_Near;
        f32 m_Far;
    };

    // The cascade settings of a "flags" preset (the table at 0x7100d43a1c).
    struct CascadePreset {
        char m_Name[16];              // 0x00
        f32 m_VolumeExtrudeDist;      // 0x10
        SplitRange m_CascadeAutoSplit;  // 0x14
        f32 m_CascadeAutoSplitRate;   // 0x1c
        bool m_UsesReceiverBias;      // 0x20
        bool m_FitsSceneAabb;         // 0x21
        bool m_FitsCasterAabb;        // 0x22
        bool m_UsesMapAabbForSceneAabb;  // 0x23
    };

    struct Aabb {
        nn::util::Vector3fType m_Center;  // 0x00
        nn::util::Vector3fType m_Size;    // 0x10
    };

    // A box the cascades cover in place of the scene's (s_FixedSceneAabbs).
    struct FixedSceneAabb {
        std::string m_Name;  // 0x00
        Aabb m_Aabb;         // 0x20
    };

    // The cascade parameters ("flags", "params" and the scene box of "depthShadow"): the ones
    // being set and the ones applied.
    struct Params {
        f32 m_VolumeExtrudeDist;      // 0x00: "params" w
        bool m_SplitsManually;        // 0x04: "flags" y (provisional name)
        bool m_AutoSplitsCascade;     // 0x05: "flags" z
        SplitRange m_CascadeAutoSplit;  // 0x08: "params" x and y
        f32 m_CascadeAutoSplitRate;   // 0x10: "params" z (provisional name)
        bool m_UsesReceiverBias;      // 0x14: "bias3" w (provisional name)
        bool m_FitsSceneAabb;         // 0x15 (provisional name)
        bool m_FitsCasterAabb;        // 0x16 (provisional name)
        bool m_UsesMapAabbForSceneAabb;  // 0x17
        bool m_UsesFixedSceneAabb;    // 0x18
        s32 m_FixedSceneAabbPreset;   // 0x1c: index into s_FixedSceneAabbs
        s32 m_CascadePreset;          // 0x20: "flags" w, index into the preset table (0 is manual)
    };

    // The boxes "fixedSceneAabbPreset" picks: "Manual" and "Battle" (0x7102603560).
    static std::vector<FixedSceneAabb> s_FixedSceneAabbs;

    u8 pad_598[0x5c0 - 0x598];
    element::Manager* m_Elements[2];  // 0x5c0: what each cascade draws
    u8 pad_5d0[0x5e0 - 0x5d0];
    s32 m_UseCascadeCount;            // 0x5e0
    bool m_IncludesHiddenShapes;      // 0x5e4: also draws the shapes that hide their depth shadow ("ignoreNonBase")
    bool m_DisablesBase;              // 0x5e5
    bool m_DisablesNonBase;           // 0x5e6
    u8 pad_5e7[0x9f0 - 0x5e7];
    // The cascades' far distances ("far"); the natives set them one by one.
    union {
        nn::util::Vector4fType m_CascadeFar;  // 0x9f0
        struct {
            f32 m_CascadeSplitNearMiddle;   // 0x9f0
            f32 m_CascadeSplitMiddleFar;    // 0x9f4
            u8 pad_9f8[0x9fc - 0x9f8];
            f32 m_CascadeSplitFarFadeOut;   // 0x9fc
        };
    };
    u8 pad_a00[0xa10 - 0xa00];
    nn::util::Vector4fType m_Bias;  // 0xa10: "bias3"; w is read as m_UsesReceiverBias
    u8 pad_a20[0xb80 - 0xa20];
    // Gives the box the shadow cascades cover (wld::GfxObj sets one from the map's collision).
    std::function<bool(nn::util::Vector3f&, nn::util::Vector3f&)> m_GetCastBox;  // 0xb80
    u8 pad_bb0[0xbe0 - 0xbb0];
    // Draw other shadow casters into the map, true when something was drawn (wld::GfxObj sets
    // the effects' (0), the grass's (1 and 4)).
    std::function<bool(CommandBuffer&)> m_ExtraCasters[5];  // 0xbe0
    u8 pad_cd0[0xe20 - 0xcd0];
    // The natives set the members of m_Params by these names.
    union {
        Params m_Params;  // 0xe20
        struct {
            f32 m_VolumeExtrudeDist;        // 0xe20
            u8 pad_e24[0xe25 - 0xe24];
            bool m_AutoSplitsCascade;       // 0xe25
            u8 pad_e26[0xe28 - 0xe26];
            f32 m_CascadeAutoSplitNear;     // 0xe28
            f32 m_CascadeAutoSplitFar;      // 0xe2c
        };
    };
    Params m_AppliedParams;         // 0xe44: m_Params as last read
    u8 pad_e68[0xe8d - 0xe68];
    bool m_UsesChangedPreset;       // 0xe8d: changePreset replaced the cascade settings read (provisional name)
    u8 pad_e8e[0xe90 - 0xe8e];
    bool m_UsesCustomLightDir;      // 0xe90
    f32 m_CustomLightAzimuth;       // 0xe94
    f32 m_CustomLightAltitude;      // 0xe98
    bool m_UsesExtNewMethod;        // 0xe9c
    f32 m_ShadowCloseReceiverOffset;  // 0xea0
    u8 pad_ea4[0xea8 - 0xea4];
    f32 m_ExtShadowBias;            // 0xea8
    u8 pad_eac[0xeb0 - 0xeac];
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
    s32 m_BlurSamplingCount;        // 0x1610: "vsmBlurParams" x (provisional name)
    f32 m_BlurIntensity;            // 0x1614
    f32 m_BlurBias;                 // 0x1618
    f32 m_CascadeBorderBlendBand;   // 0x161c
    f32 m_DepthDiffDarknessThresholdMin;     // 0x1620
    f32 m_DepthDiffDarknessThresholdMax;     // 0x1624
    f32 m_DepthDiffDarknessDepthCorrection;  // 0x1628
    f32 m_LightBlindingAmount;      // 0x162c
    u8 pad_1630[0x1634 - 0x1630];
    s32 m_UseUpScale;               // 0x1634
    u8 pad_1638[0x1639 - 0x1638];
    bool m_SkipsNegativeLayers;     // 0x1639: elements of a negative layer cast no shadow ("baseMeshIsReceiver")
    u8 pad_163a[0x1640 - 0x163a];
    Aabb m_FixedShadowVolume;       // 0x1640: the box the cascades cover with m_UsesFixedSceneAabb
};

}  // namespace gfx
