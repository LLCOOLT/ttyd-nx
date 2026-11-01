#pragma once

// gfx::CaptureFloor (RTTI names). Only the slot 2 override is decompiled so far; the members are not
// mapped yet.

#include "gfx/render_obj.h"
#include "gfx/util_mixin.h"

namespace gfx {

class CaptureFloor : public RenderObj, private UtilMixin {
public:
    // Nothing to wait for: the caller may delete the object at once (0x710094cbc0).
    bool destroy() override;
};

}  // namespace gfx
