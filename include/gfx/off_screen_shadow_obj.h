#pragma once

// gfx::OffScreenShadowObj (RTTI name; gfx::ScreenSpaceObj, private gfx::UtilMixin at 0x618): the
// drop shadow drawn from an off-screen view. Only the parameters are decompiled so far; their
// names come from the property set ("drop_shadow"), the rest of the members are not mapped yet.

#include "gfx/screen_space_obj.h"
#include "gfx/util_mixin.h"
#include "nn/util/util_Vector.h"

namespace gfx {

class OffScreenShadowObj : public ScreenSpaceObj, private UtilMixin {
public:
    // The "drop_shadow" parameters.
    struct Params {
        // FAKE: a user-provided constructor makes Params non-POD, so its assignment copies only
        // the data size; the original's probably had default member initialisers.
        Params() {}

        s32 m_BlurSamplingCount;           // 0x00
        u8 pad_04[0x0c - 0x04];
        f32 m_BlurIntensity;               // 0x0c
        f32 m_BlurBias;                    // 0x10
        s32 m_ResolutionLevel;             // 0x14
        f32 m_Azimuth;                     // 0x18: "m_azimuth"
        f32 m_Altitude;                    // 0x1c: "m_altitude"
        f32 m_DropShadowDarkness;          // 0x20
        f32 m_MaxShadowDarknessCorrection; // 0x24
        f32 m_DropShadowAmount;            // 0x28
        f32 m_Near;                        // 0x2c
        f32 m_Far;                         // 0x30
        bool m_UsesDistanceFade;           // 0x34: "useDistanceFade"
        f32 m_FadeStartDistance;           // 0x38
        f32 m_FadeEndDistance;             // 0x3c
        f32 m_LightingBlendRate;           // 0x40
        f32 m_CameraOffset;                // 0x44
        bool m_UsesSceneShadowOffset;      // 0x48: "useSceneShadowOffset"
        u8 pad_49[0x50 - 0x49];
        nn::util::Vector3fType m_ShadowColor;  // 0x50
        bool m_UsesDistanceBlurFade;       // 0x60: "useDistanceBlurFade"
        f32 m_BlurFadeStartDistance;       // 0x64
        f32 m_BlurFadeEndDistance;         // 0x68
        f32 m_MaxBlurIntensity;            // 0x6c
        f32 m_MaxBlurBias;                 // 0x70
        bool m_EnablesShadow;              // 0x74: "enableShadow"
        bool m_EnablesFrameBufferShadow;   // 0x75: "enableFrameBufferShadow"
        bool m_UsesRangeCheck;             // 0x76: "useRangeCheck"
        bool m_UsesHalfBlur;               // 0x77: "useHalfBlur"
    };

    // The "drop_shadow" parameters, then applies them (0x71009d9c94).
    void exchangeParams(ParamArchive& archive) override;

    u8 pad_630[0x6c0 - 0x630];
    Params m_Params;         // 0x6c0
    Params m_AppliedParams;  // 0x740: the parameters the object draws with
    u8 pad_7c0[0x844 - 0x7c0];
    bool m_ReversesLightDir;  // 0x844: the OffscreenShadow_SetReverseLightDir native
    u8 pad_845[0xbc8 - 0x845];
    bool m_IsEnabled;         // 0xbc8: OffscreenShadow_SetEnabled
    bool m_OverwritesParams;  // 0xbc9: OffscreenShadow_EnableOverwriteParams
    bool m_TightClipsFar;     // 0xbca: OffscreenShadow_TightClipFar
};

}  // namespace gfx
