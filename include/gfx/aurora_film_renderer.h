#pragma once

// gfx::AuroraFilmRenderer (RTTI names). Only the slot 2 override is decompiled so far; the members are not
// mapped yet.

#include "gfx/render_obj.h"
#include "gfx/util_mixin.h"

namespace gfx {

class AuroraFilmRenderer : public RenderObj, private UtilMixin {
public:
    // Nothing to wait for: the caller may delete the object at once (0x71009d6458).
    bool destroy() override;
};

}  // namespace gfx
