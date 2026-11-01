#pragma once

// gfx::ShadingCombineAlbedoScene (RTTI names). Only the delayed deletion is decompiled so far; the members are not
// mapped yet.

#include "gfx/render_obj.h"

namespace gfx {

class ShadingCombineAlbedoScene : public RenderObj {
public:
    // Hands the object to the manager's delayed deletion (0x7100a829ec).
    bool destroy() override;
};

}  // namespace gfx
