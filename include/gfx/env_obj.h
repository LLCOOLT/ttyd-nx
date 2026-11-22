#pragma once

// gfx::EnvObj (RTTI names). Only the delayed deletion is decompiled so far; only the members the
// gfx natives set are mapped.

#include "gfx/render_obj.h"

namespace gfx {

class EnvObj : public RenderObj {
public:
    // Hands the object to the manager's delayed deletion (0x710032d170).
    bool destroy() override;

    u8 pad_598[0x978 - 0x598];
    f32 m_LitNeonZDist;   // 0x978: set by the SetLitNeonZDist native
    f32 m_LitNeonZWidth;  // 0x97c
};

}  // namespace gfx
