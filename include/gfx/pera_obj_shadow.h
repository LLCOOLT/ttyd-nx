#pragma once

// gfx::PeraObjShadow (RTTI names). Only the delayed deletion is decompiled so far; the members are not
// mapped yet.

#include "gfx/render_obj.h"
#include "gfx/util_mixin.h"

namespace gfx {

class PeraObjShadow : public RenderObj, private UtilMixin {
public:
    // Hands the object to the manager's delayed deletion (0x71009e43a0).
    bool destroy() override;
};

}  // namespace gfx
