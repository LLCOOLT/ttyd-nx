#pragma once

// gfx::DepthShadowObj (RTTI names). Only the delayed deletion is decompiled so far; the members are not
// mapped yet.

#include "gfx/render_obj.h"

namespace gfx {

class DepthShadowObj : public RenderObj {
public:
    // Hands the object to the manager's delayed deletion (0x710091a028).
    bool destroy() override;
};

}  // namespace gfx
