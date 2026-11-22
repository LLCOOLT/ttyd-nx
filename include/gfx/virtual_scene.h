#pragma once

// gfx::VirtualScene (RTTI: `gfx::VirtualScene : gfx::SceneObj, private gfx::UtilMixin`). Only the
// parameters are decompiled so far; their names come from the property set ("virtual_scene"), the
// rest of the members are not mapped yet.

#include "gfx/scene_obj.h"
#include "gfx/util_mixin.h"
#include "nn/util/util_Vector.h"

namespace gfx {

class VirtualScene : public SceneObj, private UtilMixin {
public:
    // The "virtual_scene" parameters (0x71009dc728).
    void exchangeParams(ParamArchive& archive) override;

    // The camera kinds of SetVirtualSceneCamera and SetVirtualSceneCameraOrtho.
    static const s32 CAMERA_PERSPECTIVE = 4;
    static const s32 CAMERA_ORTHO = 5;

    u8 pad_700[0x8d0 - 0x700];
    s32 m_ResolutionType;                         // 0x8d0
    u8 pad_8d4[0x928 - 0x8d4];
    f32 m_CameraAspect;                           // 0x928
    u8 pad_92c[0xa30 - 0x92c];
    bool m_IsResolutionChanged;                   // 0xa30
    u8 pad_a31[0xa70 - 0xa31];
    s32 m_CameraType;                             // 0xa70
    u8 pad_a74[0xa80 - 0xa74];
    nn::util::Vector3fType m_CaptureRangeScale;   // 0xa80
    nn::util::Vector3fType m_CaptureRangeOffset;  // 0xa90
    u8 pad_aa0[0xab0 - 0xaa0];
    nn::util::Vector3fType m_CameraPos;           // 0xab0
    bool m_IsBegun;                               // 0xac0: between Begin- and EndVirtualScene
    bool m_EnablesPostEffect;                     // 0xac1
    bool m_UsesScreenAspect;                      // 0xac2
    u8 pad_ac3[0xad0 - 0xac3];
    s32 m_MonitorCount;                           // 0xad0
    s32 m_BlurSamplingCount;                      // 0xad4
    f32 m_BlurIntensity;                          // 0xad8
    f32 m_BlurBias;                               // 0xadc
    u8 pad_ae0[0xc00 - 0xae0];
    bool m_ClearsAlphaZero;                       // 0xc00
};

}  // namespace gfx
