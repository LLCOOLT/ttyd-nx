#pragma once

// gfx::EffectDistributor (RTTI names). Only the slot 2 override is decompiled so far; the members are not
// mapped yet.

#include "gfx/render_obj.h"

namespace gfx {

class EffectDistributor : public RenderObj {
public:
    // Nothing to wait for: the caller may delete the object at once (0x710096596c).
    bool destroy() override;
};

}  // namespace gfx
