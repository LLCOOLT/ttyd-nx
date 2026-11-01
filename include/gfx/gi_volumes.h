#pragma once

// gfx::GIVolumes (RTTI names). Only the delayed deletion is decompiled so far; the members are not
// mapped yet.

#include "gfx/render_obj.h"

namespace gfx {

class GIVolumes : public RenderObj {
public:
    // Hands the object to the manager's delayed deletion (0x71003832c8).
    bool destroy() override;
};

}  // namespace gfx
