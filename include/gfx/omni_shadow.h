#pragma once

// gfx::OmniShadow (RTTI names). Only the delayed deletion is decompiled so far; the members are not
// mapped yet.

#include "gfx/render_obj.h"
#include "gfx/util_mixin.h"

namespace gfx {

class OmniShadow : public RenderObj, private UtilMixin {
public:
    // Hands the object to the manager's delayed deletion (0x7100392238).
    bool destroy() override;
};

}  // namespace gfx
