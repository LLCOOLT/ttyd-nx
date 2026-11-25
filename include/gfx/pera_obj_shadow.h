#pragma once

// gfx::PeraObjShadow (RTTI names). Only the delayed deletion is decompiled so far; the members are not
// mapped yet.

#include "gfx/render_obj.h"
#include "gfx/texture.h"
#include "gfx/util/sampler.h"
#include "gfx/util_mixin.h"

namespace gfx {

class PeraObjShadow : public RenderObj, private UtilMixin {
public:
    // Hands the object to the manager's delayed deletion (0x71009e43a0).
    bool destroy() override;
    void draw(CommandBuffer& buffer) override;                   // 0x71009e6ed0
    bool drawMain(CommandBuffer& buffer, int taskIndex) override;  // 0x71009e8288
    // Binds the shadow texture and its sampler to texture slot 11 of the pixel and compute stages
    // (0x71009e82a4, provisional name).
    void bindShadowTexture(CommandBuffer& buffer);
    // The "pera_shadow" parameters (0x71009e8374).
    void exchangeParams(ParamArchive& archive) override;
    // Draws the shadows (0x71009e6f10; name from its lambdas, the flag is not traced).
    void _drawCore(CommandBuffer& buffer, s32 taskIndex, bool afterReflection);

    // The shadow settings of one channel (the pera shadow natives' `channel`).
    struct Channel {
        u8 pad_0[0x04];
        f32 m_ShadowMappingNear;            // 0x04
        u8 pad_8[0x0c - 0x08];
        f32 m_DarknessMappingMin;           // 0x0c
        bool m_UsesDarkness;                // 0x10: "usePeraShadowDarkness"
        s32 m_Darkness;                     // 0x14: "peraShadowDarkness"
        u8 pad_18[0x1c - 0x18];
        f32 m_SunShadowToOcclusion;         // 0x1c
        bool m_UseOffsetLightDir;           // 0x20
        f32 m_ThresholdAngleDeg;            // 0x24
        bool m_EnableBlurFade;              // 0x28
        f32 m_BlurMinRate;                  // 0x2c
        f32 m_BlurMaxRate;                  // 0x30
        bool m_UsesDir;                     // 0x34: "usePeraShadowLightDir"
        f32 m_Azimuth;                      // 0x38
        f32 m_Altitude;                     // 0x3c
        u8 pad_40[0x50 - 0x40];
        bool m_EnableDarknessFade;          // 0x50
        f32 m_DarknessMinRate;              // 0x54
        f32 m_DarknessMaxRate;              // 0x58
        bool m_EnableCutY;                  // 0x5c
        f32 m_ThresholdCutY;                // 0x60
        bool m_IgnoreMinimumVariance;       // 0x64
        u8 pad_65[0x70 - 0x65];
    };

    u8 pad_5b0[0xf10 - 0x5b0];
    util::Sampler m_ShadowSampler;          // 0xf10 (provisional name)
    u8 pad_f90[0x1090 - 0xf90];
    s32 m_BlurSamplingCount;                // 0x1090
    f32 m_BlurIntensity;                    // 0x1094
    f32 m_BlurBias;                         // 0x1098
    u8 pad_109c[0x88a0 - 0x109c];
    Texture* m_ShadowTexture;               // 0x88a0 (provisional name)
    u8 pad_88a8[0x8910 - 0x88a8];
    s32 m_MaxChannelCount;                  // 0x8910
    u8 pad_8914[0x8920 - 0x8914];
    static const s32 CHANNEL_COUNT = 2;
    Channel m_Channels[CHANNEL_COUNT];      // 0x8920
    u8 pad_8a00[0x8a12 - 0x8a00];
    bool m_LimitBreakMode;                  // 0x8a12
    u8 pad_8a13[0x8a16 - 0x8a13];
    bool m_UsesHighQualityForNpc;           // 0x8a16: "useHighLevelShadowTexForNPC"
    u8 pad_8a17[0x8a18 - 0x8a17];
    bool m_DisableScaleOffsetVolumeForNpc;  // 0x8a18
};

}  // namespace gfx
