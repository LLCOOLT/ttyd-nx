#pragma once

// gfx::Env2dObj (RTTI names). Only the delayed deletion is decompiled so far; the members are not
// mapped yet.

#include "gfx/render_obj.h"

namespace gfx {

class Env2dObj : public RenderObj {
public:
    // Hands the object to the manager's delayed deletion (0x71009f0258).
    bool destroy() override;
};

}  // namespace gfx
