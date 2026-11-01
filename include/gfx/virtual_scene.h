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

    u8 pad_700[0xa80 - 0x700];
    nn::util::Vector3fType m_CaptureRangeScale;   // 0xa80
    nn::util::Vector3fType m_CaptureRangeOffset;  // 0xa90
    u8 pad_aa0[0xac1 - 0xaa0];
    bool m_EnablesPostEffect;                     // 0xac1
    u8 pad_ac2[0xad4 - 0xac2];
    s32 m_BlurSamplingCount;                      // 0xad4
    f32 m_BlurIntensity;                          // 0xad8
    f32 m_BlurBias;                               // 0xadc
};

}  // namespace gfx
