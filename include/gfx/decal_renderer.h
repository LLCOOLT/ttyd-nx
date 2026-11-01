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
};

class DecalRendererOnShadow : public RenderObj, private UtilMixin {
public:
    // Nothing to wait for: the caller may delete the object at once (0x71003a57d4).
    bool destroy() override;
};

}  // namespace gfx
