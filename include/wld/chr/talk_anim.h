#pragma once

// How a character's talk animation is driven (the object at Chr + 0xef0, 0x38 bytes, made by the
// `chr::SetupTalk*` natives and deleted by `SetupTalkNone`; the class name is not known).

#include <string>

#include "types.h"

namespace wld {
namespace chr {

class Chr;

class TalkAnim {
public:
    enum Type {
        TYPE_WAIT = 0,
        TYPE_ALPHA = 1,
        TYPE_ALPHA_WAIT = 2,
    };

    // Starts the animation `name` on `chr` (0x7100502158) or its looping form (0x7100502238).
    void start(Chr* chr, const char* name);
    void startLoop(Chr* chr, const char* name);

    // Stops the talk animation of `chr` (0x71005023a4).
    void cancel(Chr* chr);
    // One frame of `step` frames: the fades of the alpha types and the change back to the loop
    // animation once the talk animation ends (0x7100501c40; Npc::updateVisibility).
    void update(f32 step, Chr* chr);
    // The fade-in part of update.
    void fadeIn(f32 step, Chr* chr);

    s32 m_Type = TYPE_WAIT;  // 0x0
    // 0 before startLoop, 1 while the loop animation waits or fades, 2 once it has taken over.
    s32 m_State;             // 0x4
    // 1 while the talk animation fades in (start), 2 once it has.
    s32 m_FadeState;         // 0x8
    u8 pad_c[0x10 - 0xc];
    std::string m_Anime;     // 0x10
    f32 m_Frame;             // 0x28
    f32 m_ChangeFrame;       // 0x2c
    s32 m_Count;             // 0x30
    s32 m_AlphaIndex = 1;    // 0x34
};
static_assert(sizeof(TalkAnim) == 0x38, "TalkAnim layout");
static_assert(offsetof(TalkAnim, m_AlphaIndex) == 0x34, "TalkAnim layout");

}  // namespace chr
}  // namespace wld
