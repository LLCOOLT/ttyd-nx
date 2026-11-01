#pragma once

// One running effect: what an eft::Handle points to. It owns up to EMITTER_MAX emitters (effect
// emitters on the vfx runtime, or model emitters) and, while a sound follows it, the sound signal
// target. The class has no RTTI; its name and member names are invented (NAME_PROVENANCE.md).

#include <string>

#include "nn/util/util_IntrusiveList.h"
#include "types.h"

namespace eft {

class Emitter;
class SoundSignalTarget;

class Effect : public nn::util::IntrusiveListBaseNode<Effect> {
public:
    static const s32 EMITTER_MAX = 4;
    static const s32 NAME_LENGTH = 0x40;

    static const s32 DRAW_PRIORITY_DEFAULT = 16;

    // 0x00: the node in its category's list of effects
    // Changes each time the slot is reused; an eft::Handle holds a copy (0 once killed).
    s32 m_Id;  // 0x10
    u32 m_Category;  // 0x14
    const void* m_Data;  // 0x18: the effect's entry in the data tables
    u8 pad_20[0x22 - 0x20];
    bool m_IsEntered;  // 0x22
    bool m_IsCalculated;  // 0x23
    u8 pad_24[0x28 - 0x24];
    s32 m_EmitterCount;  // 0x28
    s32 m_DrawPriority;  // 0x2c
    Emitter* m_Emitters[EMITTER_MAX];  // 0x30
    union {
        char m_Name[NAME_LENGTH];  // 0x50
        struct {
            u8 pad_50[8];
            Effect* m_NextFree;  // 0x58: the manager's free list, while unused
        };
    };
    SoundSignalTarget* m_SoundSignalTarget;  // 0x90
    std::string m_GroupId;  // 0x98
};

}  // namespace eft
