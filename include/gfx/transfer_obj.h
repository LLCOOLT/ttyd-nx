#pragma once

// gfx::TransferObj (RTTI names). Only the slot 2 override is decompiled so far; the members are not
// mapped yet.

#include "gfx/render_obj.h"

namespace gfx {

class TransferObj : public RenderObj {
public:
    // Nothing to wait for: the caller may delete the object at once (0x7100a8bdcc).
    bool destroy() override;
};

}  // namespace gfx
