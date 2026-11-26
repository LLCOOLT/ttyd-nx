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

    // Puts the animation at `frame`, as its play policy places it.
    void setFrame(f32 frame) {
        AnimFrameCtrl* ctrl = m_FrameCtrl;
        ctrl->m_Frame = ctrl->m_PlayPolicy(frame, ctrl->m_StartFrame, ctrl->m_EndFrame, ctrl->m_UserData);
        m_IsEnded = false;
        m_IsLooped = false;
    }

    u8 pad_000[0x28];
    char m_Name[0x40];  // 0x28: the animation's name (its length is not known)
    u8 pad_068[0x2f0 - 0x68];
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
    // Plays the animation called `name` on channel `index` (0x710023a224; the flags are not
    // mapped).
    ModelAnim* play(const char* name, s32 index, u64 flags);

    u8 pad_00[0x18];
    std::vector<ModelAnim*> m_Anims;  // 0x18
    std::vector<f32> m_Alphas;        // 0x30: the blend alpha of each animation (chr::SetAnimeAlpha)
};

// One light animation of a model object.
struct LightAnim {
    bool m_IsPlaying;  // 0x00
    u8 pad_01[0x40 - 0x01];
    AnimFrameCtrl* m_FrameCtrl;  // 0x40
    f32 m_Speed;       // 0x48 (chr::SetLightAnimeSpeed)
    u8 pad_4c[0x4e - 0x4c];
    bool m_IsEnd;      // 0x4e: a one-shot animation reached its end (chr::WaitLightAnimeEnd)
    u8 pad_4f;
};

// The light animations of a model object (DefaultObj + 0x7a8).
struct LightAnimSet {
    u8 pad_00[0x10];
    LightAnim m_Anims[1];  // 0x10: one per light, 0x50 bytes each
};

}  // namespace gfx
