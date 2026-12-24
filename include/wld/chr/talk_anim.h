#pragma once

// How a character's talk animation is driven (the object at Chr + 0xef0, 0x38 bytes, made by the
// `chr::SetupTalk*` script functions and deleted by `SetupTalkNone`; the class name is not known).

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

    /** Starts the animation `name` on `chr` or its looping form. */
    void start(Chr* chr, const char* name);
    void startLoop(Chr* chr, const char* name);

    /** Stops the talk animation of `chr`. */
    void cancel(Chr* chr);
    /**
     * One frame of `step` frames: the fades of the alpha types and the change back to the loop animation once
     * the talk animation ends (Npc::update).
     */
    void update(f32 step, Chr* chr);
    /** The fade-in part of update. */
    void fadeIn(f32 step, Chr* chr);

    // Values of m_State.
    enum {
        STATE_NONE = 0,    // before startLoop
        STATE_CHANGE = 1,  // the loop animation waits for the talk animation's end or fades in
        STATE_LOOP = 2,    // the loop animation has taken over
    };
    // Values of m_FadeState.
    enum {
        FADE_NONE = 0,
        FADE_IN = 1,    // the talk animation fades in (start)
        FADE_DONE = 2,
    };

    s32 m_Type = TYPE_WAIT;  // 0x0
    s32 m_State;             // 0x4: STATE_*
    s32 m_FadeState;         // 0x8: FADE_*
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
