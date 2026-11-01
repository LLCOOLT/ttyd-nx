#pragma once

// gfx::DecalRenderer, gfx::DecalRendererOnShadow (RTTI names). Only the slot 2 override is decompiled so far; the members are not
// mapped yet.

#include "gfx/render_obj.h"
#include "gfx/util_mixin.h"

namespace gfx {

class DecalRenderer : public RenderObj, private UtilMixin {
public:
    // Nothing to wait for: the caller may delete the object at once (0x71003a57cc).
    bool destroy() override;
    // The "decal" parameters, with the "kururin" ones inside (0x71003a3e54).
    void exchangeParams(ParamArchive& archive) override;

    u8 pad_5b0[0xd610 - 0x5b0];
    f32 m_OnForwardShadowOpacity;  // 0xd610: "OnForward_ShadowOpacity"
    u8 pad_d614[0xd730 - 0xd614];
    f32 m_KururinEdgeColor;        // 0xd730: "kururin/EdgeColor"
};

class DecalRendererOnShadow : public RenderObj, private UtilMixin {
public:
    // Nothing to wait for: the caller may delete the object at once (0x71003a57d4).
    bool destroy() override;
};

}  // namespace gfx
