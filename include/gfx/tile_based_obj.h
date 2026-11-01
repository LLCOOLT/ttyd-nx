#pragma once

// gfx::TileBasedObj (RTTI names). Only the delayed deletion is decompiled so far; the members are not
// mapped yet.

#include "gfx/render_obj.h"
#include "gfx/util_mixin.h"

namespace gfx {

class TileBasedObj : public RenderObj, private UtilMixin {
public:
    // Hands the object to the manager's delayed deletion (0x710037bf14).
    bool destroy() override;
};

}  // namespace gfx
