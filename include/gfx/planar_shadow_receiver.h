#pragma once

// gfx::PlanarShadowReceiver (RTTI names). Only the delayed deletion is decompiled so far; the members are not
// mapped yet.

#include "gfx/screen_space_obj.h"
#include "gfx/util_mixin.h"

namespace gfx {

class PlanarShadowReceiver : public ScreenSpaceObj, private UtilMixin {
public:
    // Hands the object to the manager's delayed deletion (0x71009f8118).
    bool destroy() override;
};

}  // namespace gfx
