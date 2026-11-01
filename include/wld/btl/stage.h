#pragma once

// The battle stage (no RTTI): its dimensions (BattleWork::m_StageData) and the stage work
// with the objects on it, the nozzles and the fog (BattleWork::m_StageWork). Members are named
// after the btl::stage natives that read and write them.

#include <string>

#include "math/vector.h"
#include "types.h"

namespace wld {
namespace btl {

const s32 STAGE_OBJECT_MAX = 32;

// StageObject::m_Flags.
const u32 STAGE_OBJECT_FLAG_HIDE = 1;

// StageWork::m_Flags.
const u32 STAGE_FLAG_IRON_FRAME_OFF = 0x4000;

struct StageData {
    u8 pad_0[0x10 - 0x0];
    f32 m_Width;
    f32 m_Height;
    f32 m_Depth;
    u8 pad_1c[0x20 - 0x1c];
    f32 m_AudienceAreaWidth;
    f32 m_AudienceAreaHeight;
    f32 m_AudienceAreaDepth;
    u8 pad_2c[0x70 - 0x2c];
    std::string m_PrevSubRenderParams;
};

// The fixed data of a stage object.
struct StageObjectFixData {
    u8 pad_0[0x40 - 0x0];
    u32 m_OpenDelay;
    u32 m_DestroyDelay;
    u32 m_StayDelay;
    bool m_SlideUp;
    bool m_A1OpenCurtain;
    bool m_FlipSide;
    bool m_NoSlide;
};

struct StageObject {
    // Positive while the object exists.
    s32 m_Id;
    u8 pad_4[0x10 - 0x4];
    math::Vec3 m_Position;
    math::Vec3 m_OffsetPosition;
    u8 pad_30[0x40 - 0x30];
    math::Vec3 m_Scale;
    u8 pad_50[0xb0 - 0x50];
    const StageObjectFixData* m_FixData;
    s32 m_Belong;
    // STAGE_OBJECT_FLAG_*
    u32 m_Flags;
    f32 m_TurnDelay;
    f32 m_TurnCount;
    u8 pad_c8[0x100 - 0xc8];
};

class StageWork {
public:
    StageObject m_Objects[STAGE_OBJECT_MAX];
    u8 pad_2000[0x2010 - 0x2000];
    s32 m_NozzleDoneCount;
    u8 pad_2014[0x2040 - 0x2014];
    // STAGE_FLAG_*
    u32 m_Flags;
    u8 pad_2044[0x2680 - 0x2044];
    s32 m_NozzleDir[4];
    s32 m_NozzleType;
    u8 pad_2694[0x26e8 - 0x2694];
    s32 m_FogType;
    u8 pad_26ec[0x2708 - 0x26ec];
    s32 m_FogTurnCountP;
    s32 m_FogTurnCountE;
};

}  // namespace btl
}  // namespace wld
