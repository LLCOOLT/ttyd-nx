#pragma once

// The animations a gfx::models::DefaultObj plays (the object at DefaultObj + 0x7a0; deleted with
// the model by 0x7100239ebc, in the gfx::anim unit). No RTTI names the set; the names are
// invented after use by eft::ModelEmitter (NAME_PROVENANCE.md). Only what callers read is mapped.

#include <vector>

#include "types.h"

namespace gfx {

// The frame controller of one model animation; m_PlayPolicy is a g3d play policy function.
struct AnimFrameCtrl {
    u8 pad_00[0x10];
    f32 (*m_PlayPolicy)(f32 frame, f32 start, f32 end, void* userData);  // 0x10
};

// One animation bound to a model.
struct ModelAnim {
    u8 pad_000[0x2f0];
    AnimFrameCtrl* m_FrameCtrl;  // 0x2f0
    u8 pad_2f8[0x300 - 0x2f8];
    bool m_IsPaused;  // 0x300
};

// The animations of a model object.
struct ModelAnimSet {
    u8 pad_00[0x18];
    std::vector<ModelAnim*> m_Anims;  // 0x18
};

}  // namespace gfx
