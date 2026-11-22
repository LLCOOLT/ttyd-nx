#pragma once

// The animations a gfx::models::DefaultObj plays (the object at DefaultObj + 0x7a0; deleted with
// the model by 0x7100239ebc, in the gfx::anim unit). No RTTI names the set; the names are
// invented after use by eft::ModelEmitter (NAME_PROVENANCE.md). Only what callers read is mapped.

#include <vector>

#include "types.h"

namespace gfx {

// The frame controller of one model animation; m_PlayPolicy is a g3d play policy function.
struct AnimFrameCtrl {
    f32 m_Frame;       // 0x0
    f32 m_StartFrame;  // 0x4
    f32 m_EndFrame;    // 0x8
    u8 pad_0c[0x10 - 0xc];
    f32 (*m_PlayPolicy)(f32 frame, f32 start, f32 end, void* userData);  // 0x10
    void* m_UserData;  // 0x18
};

// One animation bound to a model.
struct ModelAnim {
    // Whether the animation has nothing left to play: no frame control, or it ended. The
    // HUD's layers test it (the end of ui::Layer's part test, 0x71002ebec4).
    bool isEnd() const { return m_FrameCtrl == nullptr || m_IsEnded; }

    u8 pad_000[0x2f0];
    AnimFrameCtrl* m_FrameCtrl;  // 0x2f0
    f32 m_Speed;  // 0x2f8
    u8 pad_2fc[0x300 - 0x2fc];
    bool m_IsPaused;  // 0x300
    // Cleared when the frame is set by hand.
    bool m_IsEnded;     // 0x301
    bool m_IsLooped;    // 0x302
};

// The animations of a model object.
struct ModelAnimSet {
    // Whether the model has an animation called `name` (0x710023a4fc).
    bool hasAnime(const char* name);

    u8 pad_00[0x18];
    std::vector<ModelAnim*> m_Anims;  // 0x18
};

}  // namespace gfx
