#pragma once

// gfx::OmniShadow (RTTI name): the shadows of point and spot lights. Only the delayed deletion
// and the parameters are decompiled so far; parameter names come from its property set
// ("omni_shadow"), the rest of the members are not mapped yet.

#include "gfx/render_obj.h"
#include "gfx/util_mixin.h"

namespace gfx {

class OmniShadow : public RenderObj, private UtilMixin {
public:
    // Hands the object to the manager's delayed deletion (0x7100392238).
    bool destroy() override;
    // The "omni_shadow" parameters (0x7100392300).
    void exchangeParams(ParamArchive& archive) override;

    u8 pad_5b0[0x7ec - 0x5b0];
    f32 m_SpotLightShadowDarkness;  // 0x7ec: "spotLightShdowDarkness"
    f32 m_OmniShadowBias;           // 0x7f0
    f32 m_ClipDistance;             // 0x7f4
    bool m_OffsetsOmniCameraDir;    // 0x7f8: "offsetOmniCameraDir"
};

}  // namespace gfx
