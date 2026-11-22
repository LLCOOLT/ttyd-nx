#pragma once

// gfx::ShadowReceiver (RTTI: `gfx::ShadowReceiver : gfx::ScreenSpaceObj, private
// gfx::UtilMixin`): applies the shadows to the scene. Only the parameters are decompiled so far;
// their names come from the property set ("receiveShadow"), the rest of the members are not mapped
// yet.

#include "gfx/screen_space_obj.h"
#include "gfx/util_mixin.h"

namespace gfx {

class ShadowReceiver : public ScreenSpaceObj, private UtilMixin {
public:
    // The "receiveShadow" parameters (0x7100963a78). Three of them are the renderer's.
    void exchangeParams(ParamArchive& archive) override;
    // Draws the receivers' shadows; draw passes -1 and false, drawMain its task index and false,
    // the after-reflection copy -1 and true (0x710096280c; provisional name).
    void drawEx(CommandBuffer& buffer, s32 taskIndex, bool afterReflection);

    u8 pad_630[0x8a91 - 0x630];
    bool m_UsesDisableSunShadowMask;          // 0x8a91
    s32 m_SunShadowDarkness;                  // 0x8a94
    s32 m_PointLightShadowDarkness;           // 0x8a98
    f32 m_OmniShadowBias;                     // 0x8a9c
    s32 m_SunShadowToOcclusion;               // 0x8aa0
    bool m_ReversesPeraCharaNormalOffset;     // 0x8aa4
    bool m_ReceivesSunDynamicOnBase;          // 0x8aa5
    // "normalOffsetScaleParams": x is 1 to scale, y and z the scales, w the bias less 0.2.
    bool m_ScalesNormalOffset;                // 0x8aa6
    f32 m_NormalOffsetScale[2];               // 0x8aa8
    f32 m_NormalOffsetBias;                   // 0x8ab0
};

}  // namespace gfx
