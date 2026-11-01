#pragma once

// gfx::DecalRendererOnOcclusion (RTTI names). Only the slot 2 override and the parameters are
// decompiled so far; their names come from the property sets ("occlusiondecal",
// "occlusiondecal_postlighting"), the rest of the members are not mapped yet.

#include "gfx/render_obj.h"

namespace gfx {

class DecalRendererOnOcclusion : public RenderObj {
public:
    // When the decals are drawn; picks the property set of the "visible" parameter.
    enum Pass {
        PASS_OCCLUSION = 1,     // "occlusiondecal"
        PASS_POST_LIGHTING = 2, // "occlusiondecal_postlighting"
    };

    // Nothing to wait for: the caller may delete the object at once (0x71003a57dc).
    bool destroy() override;
    // "visible" in the property set of the pass, and the shared "occlusiondecal/opacity", which
    // a renderer drawing with another's opacity does not write (0x71003a54cc).
    void exchangeParams(ParamArchive& archive) override;

    u8 pad_598[0x5a0 - 0x598];
    // The renderer whose opacity this one draws with, if not its own.
    DecalRendererOnOcclusion* m_OpacitySource;  // 0x5a0
    u8 pad_5a8[0x650 - 0x5a8];
    s32 m_Pass;      // 0x650: a Pass
    u8 pad_654[0x828 - 0x654];
    f32 m_Opacity;   // 0x828
};

}  // namespace gfx
