#pragma once

// gfx::EffectDrawObj, gfx::EffectDrawObjFakeShadow (RTTI names). Only the delayed deletion is decompiled so far; the members are not
// mapped yet.

#include "gfx/render_obj.h"
#include "gfx/util_mixin.h"

namespace gfx {

class EffectDrawObj : public RenderObj, private UtilMixin {
public:
    // Hands the object to the manager's delayed deletion (0x7100256c24).
    bool destroy() override;
};

class EffectDrawObjFakeShadow : public RenderObj, private UtilMixin {
public:
    // Hands the object to the manager's delayed deletion (0x7100258090).
    bool destroy() override;
};

}  // namespace gfx
