#pragma once

// gfx::ColorMetalEffectRenderer (RTTI names). Only the slot 2 override is decompiled so far; the members are not
// mapped yet.

#include "gfx/render_obj.h"

namespace gfx {

class ColorMetalEffectRenderer : public RenderObj {
public:
    // Nothing to wait for: the caller may delete the object at once (0x71003ab080).
    bool destroy() override;
};

}  // namespace gfx
