#pragma once

// The battle stage (no RTTI): its dimensions (BattleWork::m_StageData) and the stage work
// with the objects on it, the nozzles and the fog (BattleWork::m_StageWork). Members are named
// after the btl::stage natives that read and write them.

#include <string>

#include "as/handle.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/handle.h"
#include "math/vector.h"
#include "types.h"

namespace wld {
namespace res {
class ResScript;
}
namespace btl {

namespace unit {
// Starts the function `func` of the script module `script` as the event "none" of the object
// called `name` with index `id`; the context running it (0x7100724470).
as::ContextHandle RunEvent(res::ResScript* script, const char* name, u32 id, const char* func, s32 arg);
}  // namespace unit

const s32 STAGE_OBJECT_MAX = 32;
const s32 STAGE_EVENT_MAX = 11;
const s32 STAGE_NOZZLE_MAX = 3;


// StageObject::m_Flags.
const u32 STAGE_OBJECT_FLAG_HIDE = 1;

// StageWork::m_Flags.
const u32 STAGE_FLAG_WALL_CLOSED = 0x2000;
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
    u8 pad_2c[0x30 - 0x2c];
    // The id of the render parameters in use and of the ones before them.
    char m_SubRenderParams[0x40];
    char m_PrevSubRenderParams[0x40];

    // Changes the render parameters to `id` over `msec` (0x71006e807c).
    void changeSubRenderParams(const char* id, f32 msec);
};

// The fixed data of a stage object.
struct StageObjectFixData {
    const char* m_Name;
    u8 pad_8[0x40 - 0x8];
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
    u8 pad_c8[0xd8 - 0xc8];
    // The map object of the stage object.
    mobj::MobjHandle m_Mobj;
    u8 pad_f8[0x100 - 0xf8];
};

// Starts turning nozzle `nozzle` (0x71006f0800).
void StageNozzleTurn(s32 nozzle);

// The attack data of the stage's set (StageWork::m_AttackData): the names of the weapons of
// its nozzle and fog attacks, indexed by nozzle type (two per type) or fog type.
struct StageAttackData {
    u8 pad_0[0x10 - 0x0];
    const char* m_WeaponNames[1];
};

// The falling objects of the stage's set (StageWork::m_FallData): the weapon names of the
// falling frame and of each falling object kind (BTLFALLOBJECT_KIND_*).
struct StageFallData {
    const char* m_FrameWeapon;
    u8 pad_8[0x98 - 0x8];
    const char* m_ObjectWeapons[1];
};

class StageWork {
public:
    // The index of the object called `name`, or -1 (0x71006e81d0).
    s32 findObject(const char* name);
    // Starts the falling object event if one is due; the context running it (0x71006f126c).
    as::ContextHandle objectFallCheck();
    // Clears the fog around an exploding bomb at `pos` (0x71006f110c).
    void dispellFogFromBomb(const math::Vec3& pos);
    // Removes the map objects of the stage objects and stops the stage's scripts (0x71006ef878).
    void end();
    // Runs the script that closes the stage's wall, once (0x71006f0af0).
    void closeWall();
    // Counts a turn of the fog on each side and runs the script that ends it when a count
    // reaches 0; false when a side's fog ended and none is left counting (0x71006f0f74).
    bool turnFog();
    // Ends the fog of both sides at once; 0 (0x71006f106c).
    s32 endFog();

    StageObject m_Objects[STAGE_OBJECT_MAX];
    u8 pad_2000[0x2010 - 0x2000];
    s32 m_NozzleDoneCount;
    u8 pad_2014[0x2040 - 0x2014];
    // STAGE_FLAG_*
    u32 m_Flags;
    u8 pad_2044[0x2048 - 0x2044];
    // The scripts the stage runs (STAGE_EVENT_MAX of them).
    as::ContextHandle m_Events[STAGE_EVENT_MAX];
    const StageAttackData* m_AttackData;
    // The weapons of the falling objects.
    const StageFallData* m_FallData;
    // The weapons of the nozzles' attacks (the fog's attack uses the first), null when unset;
    // they point into m_WeaponData.
    const data::WEAPON* m_Weapons[2];
    data::WEAPON m_WeaponData[2];
    s32 m_NozzleDir[2];
    // Set to 1 when a nozzle starts turning.
    s32 m_NozzleTurn[2];
    s32 m_NozzleType;
    u8 pad_2694[0x2698 - 0x2694];
    // The scripts turning the nozzles.
    as::ContextHandle m_NozzleTurnEvent[STAGE_NOZZLE_MAX];
    u8 pad_26e0[0x26e8 - 0x26e0];
    s32 m_FogType;
    u8 pad_26ec[0x26f0 - 0x26ec];
    // The script of the fog.
    as::ContextHandle m_FogEvent;
    s32 m_FogTurnCountP;
    s32 m_FogTurnCountE;
    // The script closing the wall.
    as::ContextHandle m_CloseWallEvent;
    // The script of the falling frame.
    as::ContextHandle m_FallFrameEvent;
    // The script of the falling objects.
    as::ContextHandle m_ObjectFallEvent;
    u8 pad_2758[0x2760 - 0x2758];
    // The script of the stage's effect after an attack.
    as::ContextHandle m_AftereffectEvent;
};

}  // namespace btl
}  // namespace wld
