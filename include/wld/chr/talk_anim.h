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

    s32 m_Type = TYPE_WAIT;  // 0x0
    u8 pad_4[0x10 - 0x4];
    std::string m_Anime;     // 0x10
    f32 m_Frame;             // 0x28
    f32 m_ChangeFrame;       // 0x2c
    s32 m_Count;             // 0x30
    s32 m_AlphaIndex = 1;    // 0x34
};

}  // namespace chr
}  // namespace wld
