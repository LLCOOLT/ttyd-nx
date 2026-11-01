#pragma once

// gfx::TracingPaperObj (RTTI names). Only the slot 2 override is decompiled so far; the members are not
// mapped yet.

#include "gfx/screen_space_obj.h"
#include "gfx/util_mixin.h"

namespace gfx {

class TracingPaperObj : public ScreenSpaceObj, private UtilMixin {
public:
    // Nothing to wait for: the caller may delete the object at once (0x71009d2a44).
    bool destroy() override;
};

}  // namespace gfx
