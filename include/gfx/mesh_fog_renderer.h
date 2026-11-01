#pragma once

// gfx::MeshFogRenderer (RTTI names). Only the slot 2 override is decompiled so far; the members are not
// mapped yet.

#include "gfx/render_obj.h"
#include "gfx/util_mixin.h"

namespace gfx {

class MeshFogRenderer : public RenderObj, private UtilMixin {
public:
    // Nothing to wait for: the caller may delete the object at once (0x7100946b20).
    bool destroy() override;
};

}  // namespace gfx
