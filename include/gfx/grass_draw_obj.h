#pragma once

// gfx::GrassDrawObj, gfx::GrassDrawObjOnForward (RTTI names). Only the slot 2 override is decompiled so far; the members are not
// mapped yet.

#include "gfx/render_obj.h"

namespace gfx {

class GrassDrawObj : public RenderObj {
public:
    // Nothing to wait for: the caller may delete the object at once (0x710037a4c4).
    bool destroy() override;
    // Draws the grass into a shadow map; true when something was drawn (0x710037a008;
    // provisional name, the flag is not traced).
    bool drawShadowCaster(CommandBuffer& buffer, bool second);
};

class GrassDrawObjOnForward : public RenderObj {
public:
    // Nothing to wait for: the caller may delete the object at once (0x710037a4cc).
    bool destroy() override;
};

}  // namespace gfx
