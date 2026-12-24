// The script namespace `btl::stage`: natives that read and change the battle stage and the
// objects on it (wld::btl::StageData, wld::btl::StageWork).

#include <cstring>
#include <random>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "eft/effect.h"
#include "eft/emitter.h"
#include "eft/handle.h"
#include "eft/manager.h"
#include "gfx/anim/anim_set.h"
#include "gfx/models/default_obj.h"
#include "gfx/srt.h"
#include "math/random.h"
#include "gfx/event_distortion_filter.h"
#include "pouch/pouch.h"
#include "wld/btl/audience/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/event.h"
#include "wld/btl/audience.h"
#include "wld/btl/battle_set_data.h"
#include "wld/btl/command.h"
#include "wld/btl/constants.h"
#include "wld/btl/seq/constants.h"
#include "wld/btl/seq_command.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/status_effect.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/btl/target.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/stage/constants.h"
#include "wld/base/model.h"
#include "wld/btl/mobj/mobj.h"
#include "wld/btl/work.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

using namespace wld::btl;

/** The width of the stage. */
static f32 GetWidth() {
    StageData* stage = g_BattleWork->m_StageData;
    as::Context::current()->done();
    return stage->m_Width;
}

/** The height of the stage. */
static f32 GetHeight() {
    StageData* stage = g_BattleWork->m_StageData;
    as::Context::current()->done();
    return stage->m_Height;
}

/** The depth of the stage. */
static f32 GetDepth() {
    StageData* stage = g_BattleWork->m_StageData;
    as::Context::current()->done();
    return stage->m_Depth;
}

/** The width of the audience's area. */
static f32 GetAudienceAreaWidth() {
    StageData* stage = g_BattleWork->m_StageData;
    as::Context::current()->done();
    return stage->m_AudienceAreaWidth;
}

/** The height of the audience's area. */
static f32 GetAudienceAreaHeight() {
    StageData* stage = g_BattleWork->m_StageData;
    as::Context::current()->done();
    return stage->m_AudienceAreaHeight;
}

/** The depth of the audience's area. */
static f32 GetAudienceAreaDepth() {
    StageData* stage = g_BattleWork->m_StageData;
    as::Context::current()->done();
    return stage->m_AudienceAreaDepth;
}

/** The direction that stage nozzle `no` points in (NOZZLE_DIR_*). */
static s32 GetNozzleDir(s32 no) {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_NozzleDir[no];
}

/** Sets the direction that stage nozzle `no` points in (NOZZLE_DIR_*). */
static void SetNozzleDir(s32 no, s32 dir) {
    g_BattleWork->m_StageWork->m_NozzleDir[no] = dir;
    as::Context::current()->done();
}

/** Forgets the script that turns stage nozzle `no`. */
static void ClearNozzleTurnEvent(s32 no) {
    as::ContextHandle& handle = g_BattleWork->m_StageWork->m_NozzleTurnEvent[no];
    handle.m_Index = as::HandlePtr::INVALID_INDEX;
    handle.m_Serial = 0;
    handle.m_Ptr = nullptr;
    as::Context::current()->done();
}

/** What the stage's nozzles blow out. */
static s32 GetNozzleType() {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_NozzleType;
}

/** Counts a nozzle whose script has finished. */
static void NozzleDoneCountUp() {
    g_BattleWork->m_StageWork->m_NozzleDoneCount++;
    as::Context::current()->done();
}

/** Hides the falling frame of the stage and forgets its script. */
static void _fall_frame_clear() {
    StageWork* stage = g_BattleWork->m_StageWork;
    StageObject* object = stage->m_Objects;
    while (object->m_Id == 0 || strcmp(object->m_FixData->m_Name, "if_body") != 0) {
        object++;
    }
    object->m_Flags |= STAGE_OBJECT_FLAG_HIDE;
    stage->m_FallFrameEvent.reset();
    as::Context::current()->done();
}

/** The kind of fog on the stage. */
static s32 GetFogType() {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_FogType;
}

/** For how many more turns the fog lies over the player's side. */
static s32 GetFogTurnCountP() {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_FogTurnCountP;
}

/** For how many more turns the fog lies over the enemy side. */
static s32 GetFogTurnCountE() {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_FogTurnCountE;
}

/** Sets for how many turns the fog lies over the player's side. */
static void SetFogTurnCountP(s32 turn) {
    g_BattleWork->m_StageWork->m_FogTurnCountP = turn;
    as::Context::current()->done();
}

/** Sets for how many turns the fog lies over the enemy side. */
static void SetFogTurnCountE(s32 turn) {
    g_BattleWork->m_StageWork->m_FogTurnCountE = turn;
    as::Context::current()->done();
}

/** Does nothing in this version. */
static void _object_fall_count(s32 targetType) {
    as::Context::current()->done();
}

/** Whether this battle changes how the washtub falls onto the stage. Guess: from the flag's name. */
static bool _object_fall_tub_undefault() {
    u32 flags = g_BattleWork->m_FieldBattleInfo->m_SetData->m_Flags;
    as::Context::current()->done();
    return (flags & BATTLESET_FLAG_OBJECT_FALL_TUB_UNDEFAULT) != 0;
}

/** Whether there is a stage object with the number `index`. */
static bool CheckObject(s32 index) {
    s32 id = g_BattleWork->m_StageWork->m_Objects[index].m_Id;
    as::Context::current()->done();
    return id > 0;
}

/** The id of a stage object; it is above 0 while the object is there. */
static s32 GetObjectID(s32 index) {
    s32 id = g_BattleWork->m_StageWork->m_Objects[index].m_Id;
    as::Context::current()->done();
    return id;
}

/** The part of the stage set that a stage object belongs to (BTLBGSETBELONG_*). */
static s32 GetObjectBelong(s32 index) {
    s32 belong = g_BattleWork->m_StageWork->m_Objects[index].m_Belong;
    as::Context::current()->done();
    return belong;
}

/** How far a stage object is shown from its position. */
static math::Vec3 GetObjectOffsetPosition(s32 index) {
    math::Vec3 v = g_BattleWork->m_StageWork->m_Objects[index].m_OffsetPosition;
    as::Context::current()->done();
    return v;
}

/** How far a stage object is shown from its position. */
static void GetObjectOffsetPosition(s32 index, f32& x, f32& y, f32& z) {
    math::Vec3 v = g_BattleWork->m_StageWork->m_Objects[index].m_OffsetPosition;
    x = v.get_x();
    y = v.get_y();
    z = v.get_z();
    as::Context::current()->done();
}

/** Sets how far a stage object is shown from its position. */
static void SetObjectOffsetPosition(s32 index, const math::Vec3& pos) {
    g_BattleWork->m_StageWork->m_Objects[index].m_OffsetPosition = pos;
    as::Context::current()->done();
}

/** Sets how far a stage object is shown from its position. */
static void SetObjectOffsetPosition(s32 index, f32 x, f32 y, f32 z) {
    g_BattleWork->m_StageWork->m_Objects[index].m_OffsetPosition = math::Vec3(x, y, z);
    as::Context::current()->done();
}

/** The position of a stage object. */
static math::Vec3 GetObjectPosition(s32 index) {
    math::Vec3 v = g_BattleWork->m_StageWork->m_Objects[index].m_Position;
    as::Context::current()->done();
    return v;
}

/** The position of a stage object. */
static void GetObjectPosition(s32 index, f32& x, f32& y, f32& z) {
    StageObject& object = g_BattleWork->m_StageWork->m_Objects[index];
    x = object.m_Position.get_x();
    y = object.m_Position.get_y();
    z = object.m_Position.get_z();
    as::Context::current()->done();
}

/** Sets the position of a stage object. */
static void SetObjectPosition(s32 index, const math::Vec3& pos) {
    g_BattleWork->m_StageWork->m_Objects[index].m_Position = pos;
    as::Context::current()->done();
}

/** Sets the position of a stage object. */
static void SetObjectPosition(s32 index, f32 x, f32 y, f32 z) {
    g_BattleWork->m_StageWork->m_Objects[index].m_Position = math::Vec3(x, y, z);
    as::Context::current()->done();
}

/** The size of a stage object. */
static math::Vec3 GetObjectScale(s32 index) {
    math::Vec3 v = g_BattleWork->m_StageWork->m_Objects[index].m_Scale;
    as::Context::current()->done();
    return v;
}

/** The size of a stage object. */
static void GetObjectScale(s32 index, f32& x, f32& y, f32& z) {
    StageObject& object = g_BattleWork->m_StageWork->m_Objects[index];
    x = object.m_Scale.get_x();
    y = object.m_Scale.get_y();
    z = object.m_Scale.get_z();
    as::Context::current()->done();
}

/** Sets the size of a stage object. */
static void SetObjectScale(s32 index, const math::Vec3& scale) {
    g_BattleWork->m_StageWork->m_Objects[index].m_Scale = scale;
    as::Context::current()->done();
}

/** Sets the size of a stage object. */
static void SetObjectScale(s32 index, f32 x, f32 y, f32 z) {
    g_BattleWork->m_StageWork->m_Objects[index].m_Scale = math::Vec3(x, y, z);
    as::Context::current()->done();
}

/** Sets how long a stage object waits before it turns. */
static void SetObjectTurnDelay(s32 index, f32 dly) {
    g_BattleWork->m_StageWork->m_Objects[index].m_TurnDelay = dly;
    as::Context::current()->done();
}

/** How long a stage object waits before it turns. */
static f32 GetObjectTurnDelay(s32 index) {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_Objects[index].m_TurnDelay;
}

/** Sets the timer of a stage object's turn. */
static void SetObjectTurnCount(s32 index, f32 count) {
    g_BattleWork->m_StageWork->m_Objects[index].m_TurnCount = count;
    as::Context::current()->done();
}

/** The timer of a stage object's turn. */
static f32 GetObjectTurnCount(s32 index) {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_Objects[index].m_TurnCount;
}

/** How long a stage object waits before it comes in, from the stage's data. */
static f32 GetObjectFixDataOpenDelay(s32 index) {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_Objects[index].m_FixData->m_OpenDelay;
}

/** How long a stage object waits before it is taken down, from the stage's data. */
static f32 GetObjectFixDataDestroyDelay(s32 index) {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_Objects[index].m_FixData->m_DestroyDelay;
}

/** How long a stage object stays, from the stage's data. */
static f32 GetObjectFixDataStayDelay(s32 index) {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_Objects[index].m_FixData->m_StayDelay;
}

/** Whether a stage object slides upwards, from the stage's data. */
static bool GetObjectFixDataSlideUp(s32 index) {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_Objects[index].m_FixData->m_SlideUp;
}

/**
 * Whether an object of the first backdrop opens with the curtain, from the stage's data. Guess: from the
 * field's name.
 */
static bool GetObjectFixDataA1OpenCurtain(s32 index) {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_Objects[index].m_FixData->m_A1OpenCurtain;
}

/** Whether a stage object is mirrored for the other side, from the stage's data. */
static bool GetObjectFixDataFlipSide(s32 index) {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_Objects[index].m_FixData->m_FlipSide;
}

/** Whether a stage object does without sliding, from the stage's data. */
static bool GetObjectFixDataNoSlide(s32 index) {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_Objects[index].m_FixData->m_NoSlide;
}

/** Does nothing in this version. */
static void SetObjectAlpha(s32 index, f32 alpha) {
    as::Context::current()->done();
}

/** Shows a stage object. */
static void ShowObject(s32 index) {
    g_BattleWork->m_StageWork->m_Objects[index].m_Flags &= ~STAGE_OBJECT_FLAG_HIDE;
    as::Context::current()->done();
}

/** Hides a stage object. */
static void HideObject(s32 index) {
    g_BattleWork->m_StageWork->m_Objects[index].m_Flags |= STAGE_OBJECT_FLAG_HIDE;
    as::Context::current()->done();
}

/** Whether a stage object is shown. */
static bool IsShowObject(s32 index) {
    u32 flags = g_BattleWork->m_StageWork->m_Objects[index].m_Flags;
    as::Context::current()->done();
    return !(flags & STAGE_OBJECT_FLAG_HIDE);
}

/** Whether the iron frame above the stage is in use. */
static bool CheckIronFrame() {
    as::Context::current()->done();
    return !(g_BattleWork->m_StageWork->m_Flags & STAGE_FLAG_IRON_FRAME_OFF);
}

/** Takes the iron frame above the stage out of use (`flag` true) or puts it back. */
static void SetFlagIronFrame(bool flag) {
    StageWork* stage = g_BattleWork->m_StageWork;
    stage->m_Flags = (stage->m_Flags & ~STAGE_FLAG_IRON_FRAME_OFF) | (flag ? STAGE_FLAG_IRON_FRAME_OFF : 0);
    as::Context::current()->done();
}

/**
 * Turns the stage's nozzles if the stage has them, and returns the turning script to wait for. `nozzle` is 0
 * or 1 for one of them and 2 for both.
 */
static as::ContextHandle NozzleDirTurnCheck(s32 nozzle) {
    // The nozzles turn only on stages that have them, and not in the audience area or the
    // action-command master mode.
    if (pouch::g_PouchData->batStageSet >= 1 &&
        !(g_BattleWork->m_BattleFlags & (BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA | BATTLE_FLAG_AC_MASTER))) {
        switch (nozzle) {
        case 0:
            StageNozzleTurn(0);
            break;
        case 1:
            StageNozzleTurn(1);
            break;
        case 2:
            StageNozzleTurn(0);
            StageNozzleTurn(1);
            break;
        }
    }
    as::Context::current()->done();
    return as::ContextHandle(g_BattleWork->m_StageWork->m_NozzleTurnEvent[2].get());
}

/** Whether the stage's nozzle points up. `nozzle` is 0 or 1 for one of them and 2 for both. */
static bool IsNozzleDirTopCheck(s32 nozzle) {
    BattleWork* wp = g_BattleWork;
    bool top;
    switch (nozzle) {
    case 0:
        top = wp->m_StageWork->m_NozzleDir[0] == wld::btl::stage::NOZZLE_DIR_TOP;
        break;
    case 1:
        top = wp->m_StageWork->m_NozzleDir[1] == wld::btl::stage::NOZZLE_DIR_TOP;
        break;
    case 2: {
        // Both nozzles.
        s32 left = wp->m_StageWork->m_NozzleDir[0];
        s32 right = wp->m_StageWork->m_NozzleDir[1];
        top = left == wld::btl::stage::NOZZLE_DIR_TOP && right == wld::btl::stage::NOZZLE_DIR_TOP;
        break;
    }
    default:
        top = false;
        break;
    }
    as::Context::current()->done();
    return top;
}

/** Drops something onto the stage if it is time for that, and returns the script to wait for. */
static as::ContextHandle ObjectFallCheck() {
    as::ContextHandle handle = g_BattleWork->m_StageWork->objectFallCheck();
    as::Context::current()->done();
    return as::ContextHandle(handle.get());
}

/**
 * Sets `y` to the height of the floor at that depth: the stage, or the lower floor of the audience in front
 * of it.
 */
static void GetFloorPosition(f32& x, f32& y, f32& z) {
    StageData* stage = g_BattleWork->m_StageData;
    y = stage->m_Depth >= z ? 0.0f : stage->m_AudienceAreaHeight;
    as::Context::current()->done();
}

/** The height of the floor at a point: the stage, or the lower floor of the audience in front of it. */
static f32 GetFloorHeight(f32 x, f32 y, f32 z) {
    StageData* stage = g_BattleWork->m_StageData;
    f32 height = stage->m_Depth >= z ? 0.0f : stage->m_AudienceAreaHeight;
    as::Context::current()->done();
    return height;
}

/** The weapon of the attack from stage nozzle `index`, empty when there is none. */
static as::string _nozzle_work_get_weapon_address(s32 index) {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    const data::WEAPON* weapon = stage->m_Weapons[index];
    return as::string(weapon != nullptr ? weapon->m_Name : "");
}

/** The number of the nozzle that the running script belongs to. */
static s32 GetNozzleNo() {
    s32 no = as::Context::current()->m_BattleUnitId;
    as::Context::current()->done();
    return no;
}

/** The weapon with which the falling frame hits. */
static as::string _fall_frame_get_weapon() {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return as::string(stage->m_FallData->m_FrameWeapon);
}

/** The weapon with which the stage's fog works, empty when there is none. */
static as::string _fog_work_get_weapon_address() {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    const data::WEAPON* weapon = stage->m_Weapons[0];
    return as::string(weapon != nullptr ? weapon->m_Name : "");
}

/** Blows the stage's fog away from an explosion at `pos`. */
static void DispellFogFromBomb(const math::Vec3& pos) {
    g_BattleWork->m_StageWork->dispellFogFromBomb(pos);
    as::Context::current()->done();
}

/** Blows the stage's fog away from an explosion at a point. */
static void DispellFogFromBomb(f32 x, f32 y, f32 z) {
    math::Vec3 pos(x, y, z);
    g_BattleWork->m_StageWork->dispellFogFromBomb(pos);
    as::Context::current()->done();
}

/** The index of the stage object named `name`, or -1. */
static inline s32 FindObject(const as::string& name) {
    StageObject* objects = g_BattleWork->m_StageWork->m_Objects;
    const char* str = name.c_str();
    s32 index = -1;
    for (s32 i = 0; i < STAGE_OBJECT_MAX; i++) {
        if (objects[i].m_Id != 0 && strcmp(objects[i].m_FixData->m_Name, str) == 0) {
            index = i;
            break;
        }
    }
    return index;
}

/** Whether there is a stage object called `name`. */
static bool CheckObject(const as::string& name) {
    s32 index = FindObject(name);
    as::Context::current()->done();
    return index >= 0;
}

/**
 * Whether an object of belonging `objectBelong` belongs to `belong`: a belonging that covers both sides also
 * takes each side.
 */
static inline bool IsSameBelong(s32 objectBelong, s32 belong) {
    using namespace wld::btl::stage;
    if (objectBelong == belong) {
        return true;
    }
    switch (belong) {
    case BTLBGSETBELONG_A1PE:
        switch (objectBelong) {
        case BTLBGSETBELONG_A1P:
        case BTLBGSETBELONG_A1E:
            break;
        default:
            return false;
        }
        break;
    case BTLBGSETBELONG_A2PE:
        switch (objectBelong) {
        case BTLBGSETBELONG_A2P:
        case BTLBGSETBELONG_A2E:
            break;
        default:
            return false;
        }
        break;
    case BTLBGSETBELONG_A2RPE:
        switch (objectBelong) {
        case BTLBGSETBELONG_A2RP:
        case BTLBGSETBELONG_A2RE:
            break;
        default:
            return false;
        }
        break;
    case BTLBGSETBELONG_BPE:
        switch (objectBelong) {
        case BTLBGSETBELONG_BP:
        case BTLBGSETBELONG_BE:
            break;
        default:
            return false;
        }
        break;
    default:
        return false;
    }
    return true;
}

/** Whether a stage object belongs to the part `belong` of the stage set. */
static bool CheckSameBelong(s32 index, s32 belong) {
    bool same = IsSameBelong(g_BattleWork->m_StageWork->m_Objects[index].m_Belong, belong);
    as::Context::current()->done();
    return same;
}

/** The number of the stage object called `name`, or -1. */
static s32 GetObjectIndex(const as::string& name) {
    s32 index = FindObject(name);
    as::Context::current()->done();
    return index;
}

/** The iron frame (the stage object "if_body", which the iron frame stages always have). */
static inline StageObject* FindIronFrame() {
    StageObject* object = g_BattleWork->m_StageWork->m_Objects;
    while (object->m_Id == 0 || strcmp(object->m_FixData->m_Name, "if_body") != 0) {
        object++;
    }
    return object;
}

/** The position of the iron frame above the stage. */
static void GetPositionIronFrame(f32& x, f32& y, f32& z) {
    StageObject* object = FindIronFrame();
    x = object->m_Position.get_x();
    y = object->m_Position.get_y();
    z = object->m_Position.get_z();
    as::Context::current()->done();
}

/** Sets the position of the iron frame above the stage. */
static void SetPositionIronFrame(f32 x, f32 y, f32 z) {
    StageObject* object = FindIronFrame();
    object->m_Position = math::Vec3(x, y, z);
    as::Context::current()->done();
}

/** The wire moves with the frame: the same position. */
static void GetPositionIronFrameWire(f32& x, f32& y, f32& z) {
    StageObject* object = FindIronFrame();
    x = object->m_Position.get_x();
    y = object->m_Position.get_y();
    z = object->m_Position.get_z();
    as::Context::current()->done();
}

/** Sets the position of the iron frame above the stage; the same as SetPositionIronFrame. */
static void SetPositionIronFrameWire(f32 x, f32 y, f32 z) {
    StageObject* object = FindIronFrame();
    object->m_Position = math::Vec3(x, y, z);
    as::Context::current()->done();
}

/** The map object that a stage object is shown with. */
static mobj::MobjHandle GetObjectMobj(s32 index) {
    StageObject* objects = g_BattleWork->m_StageWork->m_Objects;
    as::Context* context = as::Context::current();
    s64 i = index;
    // FAKE: no code; the index is made ready before the call of done().
    FAKE_VALUE(i);
    context->done();
    return objects[i].m_Mobj;
}

/** Changes the light and picture settings of the stage to the set `id` over `msec` milliseconds. */
static void ChangeSubRenderParams(const as::string& id, f32 msec) {
    g_BattleWork->m_StageData->changeSubRenderParams(id.c_str(), msec);
    as::Context::current()->done();
}

/** The set of light and picture settings the stage had before the present one. */
static as::string GetPrevSubRenderParams() {
    as::Context::current()->done();
    return as::string(g_BattleWork->m_StageData->m_PrevSubRenderParams);
}

/** Turns on the filter that distorts the picture. */
static void EnableDistortionFilter() {
    g_Wld->m_GfxObj->applyDistortionFilter(
        [](gfx::EventDistortionFilter& filter) { filter.m_HideFlags &= ~gfx::RenderObj::HIDE_BY_PARAMS; });
    as::Context::current()->done();
}

/** Turns off the filter that distorts the picture. */
static void DisableDistortionFilter() {
    g_Wld->m_GfxObj->applyDistortionFilter(
        [](gfx::EventDistortionFilter& filter) { filter.m_HideFlags |= gfx::RenderObj::HIDE_BY_PARAMS; });
    as::Context::current()->done();
}

/** Copies the weapon called `name` into `weapon` (the weapon is taken to exist). */
static inline void CopyWeapon(data::WEAPON* weapon, const char* name) {
    u32 hash = snd::fnd::CalcCrc32(name, 0);
    snd::fnd::StringFind<data::WEAPON>& table = data::g_WeaponTable;
    memcpy(weapon, (*snd::fnd::StringFind<data::WEAPON>::Search(table.m_Sorted, table.m_Count, hash, name, 0))->m_Data,
           sizeof(*weapon));
}

/** Sets up the weapons of the stage's two nozzles for what they blow out. */
static void _nozzle_work_attack_set() {
    StageWork* stage = g_BattleWork->m_StageWork;
    const data::WEAPON** weapons = stage->m_Weapons;
    data::WEAPON* left = &stage->m_WeaponData[0];
    data::WEAPON* right = &stage->m_WeaponData[1];
    // Both weapon pointers and both weapons.
    memset(weapons, 0, sizeof(stage->m_Weapons) + sizeof(stage->m_WeaponData));
    CopyWeapon(left, stage->m_AttackData->m_WeaponNames[stage->m_NozzleType]);
    CopyWeapon(right, stage->m_AttackData->m_WeaponNames[stage->m_NozzleType + 1]);
    // A nozzle turned away from the top attacks.
    if (g_BattleWork->m_StageWork->m_NozzleDir[0] != wld::btl::stage::NOZZLE_DIR_TOP && weapons[0] == nullptr) {
        /** The first weapon stands after the two pointers. */
        weapons[0] = reinterpret_cast<const data::WEAPON*>(weapons + 2);
    }
    if (g_BattleWork->m_StageWork->m_NozzleDir[1] != wld::btl::stage::NOZZLE_DIR_TOP && weapons[1] == nullptr) {
        weapons[1] = right;
    }
    as::Context::current()->done();
}

/** Sets up the weapon of the stage's fog for its kind. */
static void _fog_work_attack_set() {
    StageWork* stage = g_BattleWork->m_StageWork;
    data::WEAPON* weapon = &stage->m_WeaponData[0];
    stage->m_Weapons[0] = weapon;
    memset(weapon, 0, sizeof(*weapon));
    CopyWeapon(weapon, stage->m_AttackData->m_WeaponNames[stage->m_FogType]);
    as::Context::current()->done();
}

/** The weapon with which a part of the stage set hits when it falls over. */
static as::string _get_bgset_attack_data(s32 belong) {
    using namespace wld::btl::stage;
    const char* name = nullptr;
    switch (belong) {
    case BTLBGSETBELONG_A1:
    case BTLBGSETBELONG_A1PE:
        name = g_BattleWork->m_FieldBattleInfo->m_SetData->m_BgSetAttack->m_WeaponA1;
        break;
    case BTLBGSETBELONG_A1P:
        name = g_BattleWork->m_FieldBattleInfo->m_SetData->m_BgSetAttack->m_WeaponA1P;
        break;
    case BTLBGSETBELONG_A1E:
        name = g_BattleWork->m_FieldBattleInfo->m_SetData->m_BgSetAttack->m_WeaponA1E;
        break;
    case BTLBGSETBELONG_B:
    case BTLBGSETBELONG_BPE:
        name = g_BattleWork->m_FieldBattleInfo->m_SetData->m_BgSetAttack->m_WeaponB;
        break;
    case BTLBGSETBELONG_BP:
        name = g_BattleWork->m_FieldBattleInfo->m_SetData->m_BgSetAttack->m_WeaponBP;
        break;
    case BTLBGSETBELONG_BE:
        name = g_BattleWork->m_FieldBattleInfo->m_SetData->m_BgSetAttack->m_WeaponBE;
        break;
    }
    const data::WEAPON* weapon = data::g_WeaponTable.Find(name);
    as::string result("");
    // Only a weapon that does damage.
    if (weapon != nullptr && data::GetDamageFunction(weapon->m_DamageFunction) != nullptr) {
        result = weapon->m_Name;
    }
    as::Context::current()->done();
    return result;
}

/** The weapon with which a falling object of kind `kind` hits. */
static as::string _object_fall_get_weapon(s32 kind) {
    as::string weapon(g_BattleWork->m_StageWork->m_FallData->m_ObjectWeapons[kind]);
    as::Context::current()->done();
    return weapon;
}

/** The map object of stage object `index`, or null when it is gone. */
static inline mobj::Mobj* GetMobj(s32 index) {
    return g_BattleWork->m_StageWork->m_Objects[index].m_Mobj.get();
}

/** The animation on channel `index` of the map object's model, or null. */
static inline gfx::ModelAnim* GetMobjAnime(mobj::Mobj* object, s32 index) {
    return object->m_ModelLoads.m_Model->getObj()->m_AnimSet->m_Anims[index].get();
}

/** Plays `name` on the map object of stage object `index` if its model has it. */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) static inline void ChangeMobjAnime(s32 index, const as::string& name, f32 blend, s32 ch, bool force) {
    StageObject& object = g_BattleWork->m_StageWork->m_Objects[index];
    mobj::Mobj* mobj = object.m_Mobj.get();
    if (mobj != nullptr) {
        const char* str = name.c_str();
        if (mobj->m_ModelLoads.hasAnime(str, mobj->m_ModelLoads.m_ModelStyle, true)) {
            object.m_Mobj.get()->changeAnime(name.c_str(), ch, blend, force, false);
        }
    }
    as::Context::current()->done();
}

/** Whether a stage object's model has the animation `name`. */
static bool CheckObjectHasAnime(s32 index, const as::string& name) {
    mobj::Mobj* object = GetMobj(index);
    bool has = false;
    if (object != nullptr) {
        const char* str = name.c_str();
        has = object->m_ModelLoads.hasAnime(str, object->m_ModelLoads.m_ModelStyle, true);
    }
    as::Context::current()->done();
    return has;
}

/** The model animation the motion's animation `name` plays, or "". */
static as::string CheckObjectFindMayaAnime(s32 index, const as::string& name) {
    StageObject& obj = g_BattleWork->m_StageWork->m_Objects[index];
    as::string anime("");
    mobj::Mobj* object = obj.m_Mobj.get();
    if (object != nullptr) {
        const char* str = name.c_str();
        s32 style = object->m_ModelLoads.m_ModelStyle;
        const wld::chr::ModelCtrl::AnimeEntry* entry =
            object->m_ModelLoads.findAnime(object->m_ModelLoads.m_MotionName, style, str, true);
        anime = entry->name.empty() ? nullptr : entry->name.c_str();
    }
    as::Context::current()->done();
    return anime;
}

/** Plays an animation of a stage object, unless it is playing already. */
static void ChangeObjectAnime(s32 index, const as::string& name) {
    ChangeMobjAnime(index, name, 0.0f, 0, false);
}

/** Plays an animation of a stage object, blending into it over `blend`. */
static void ChangeObjectAnimeBlend(s32 index, const as::string& name, f32 blend) {
    ChangeMobjAnime(index, name, blend, 0, false);
}

/** Plays an animation of a stage object on channel `ch`, unless it is playing already. */
static void ChangeObjectAnime(s32 index, const as::string& name, s32 ch) {
    ChangeMobjAnime(index, name, 0.0f, ch, false);
}

/** Plays an animation of a stage object from the start, even if it is playing already. */
static void ChangeObjectAnimeForce(s32 index, const as::string& name) {
    ChangeMobjAnime(index, name, 0.0f, 0, true);
}

/** Plays an animation of a stage object from the start, blending into it over `blend`. */
static void ChangeObjectAnimeForce(s32 index, const as::string& name, f32 blend) {
    ChangeMobjAnime(index, name, blend, 0, true);
}

/** Plays an animation of a stage object on channel `ch` from the start. */
static void ChangeObjectAnimeForce(s32 index, const as::string& name, s32 ch) {
    ChangeMobjAnime(index, name, 0.0f, ch, true);
}

/**
 * Waits while the animation on channel 0 of stage object `index` plays (one that does not loop and has
 * frames).
 */
static void WaitObjectAnime(s32 index) {
    mobj::Mobj* object = GetMobj(index);
    if (object != nullptr) {
        gfx::ModelAnim* anim = GetMobjAnime(object, 0);
        if (anim != nullptr && anim->m_FrameCtrl != nullptr && anim->m_FrameCtrl->m_EndFrame > 0.0f &&
            !anim->m_IsLooped) {
            as::Context::running()->wait();
            return;
        }
    }
    as::Context::current()->done();
}

/**
 * Waits while the animation on channel `ch` of stage object `index` plays (one that does not loop and has
 * frames).
 */
static void WaitObjectAnime(s32 index, s32 ch) {
    mobj::Mobj* object = GetMobj(index);
    if (object != nullptr) {
        gfx::ModelAnim* anim = GetMobjAnime(object, ch);
        if (anim != nullptr && anim->m_FrameCtrl != nullptr && anim->m_FrameCtrl->m_EndFrame > 0.0f &&
            !anim->m_IsLooped) {
            as::Context::running()->wait();
            return;
        }
    }
    as::Context::current()->done();
}

/** Ends the animation of a stage object. */
static void DestroyObjectAnime(s32 index) {
    mobj::Mobj* object = GetMobj(index);
    if (object != nullptr) {
        std::string& name = object->m_ModelLoads.m_AnimeNames[0];
        if (!name.empty()) {
            name = "";
            object->m_ModelLoads.m_Model->destroyAnime(0);
        }
    }
    as::Context::current()->done();
}

/** Ends the animation of a stage object on channel `ch`. */
static void DestroyObjectAnime(s32 index, s32 ch) {
    mobj::Mobj* object = GetMobj(index);
    if (object != nullptr) {
        std::string& name = object->m_ModelLoads.m_AnimeNames[ch];
        if (!name.empty()) {
            name = "";
            object->m_ModelLoads.m_Model->destroyAnime(ch);
        }
    }
    as::Context::current()->done();
}

/** The frame a stage object's animation is at. */
static f32 GetObjectAnimeFrame(s32 index) {
    f32 frame = 0.0f;
    mobj::Mobj* object = GetMobj(index);
    if (object != nullptr) {
        gfx::ModelAnim* anim = GetMobjAnime(object, 0);
        if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
            frame = anim->m_FrameCtrl->m_Frame;
        }
    }
    as::Context::current()->done();
    return frame;
}

/** The last frame of a stage object's animation. */
static f32 GetObjectAnimeEndFrame(s32 index) {
    f32 frame = 0.0f;
    mobj::Mobj* object = GetMobj(index);
    if (object != nullptr) {
        gfx::ModelAnim* anim = GetMobjAnime(object, 0);
        if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
            frame = anim->m_FrameCtrl->m_EndFrame;
        }
    }
    as::Context::current()->done();
    return frame;
}

/** The speed of a stage object's animation: 1 when none plays, 0 when the object has no model. */
static f32 GetObjectAnimeSpeed(s32 index) {
    f32 speed = 0.0f;
    mobj::Mobj* object = GetMobj(index);
    if (object != nullptr) {
        gfx::ModelAnim* anim = GetMobjAnime(object, 0);
        speed = anim != nullptr ? anim->m_Speed : 1.0f;
    }
    as::Context::current()->done();
    return speed;
}

/** Sets the speed of a stage object's animation. */
static void SetObjectAnimeSpeed(s32 index, f32 speed) {
    mobj::Mobj* object = GetMobj(index);
    if (object != nullptr) {
        gfx::ModelAnim* anim = GetMobjAnime(object, 0);
        if (anim != nullptr) {
            anim->m_Speed = speed;
        }
    }
    as::Context::current()->done();
}

/** Sets the frame of a stage object's animation. */
static void SetObjectAnimeFrame(s32 index, f32 frame) {
    mobj::Mobj* object = GetMobj(index);
    if (object != nullptr) {
        object->m_ModelLoads.m_Model->setAnimeFrame(frame, 0);
    }
    as::Context::current()->done();
}

/** The name of the animation of a stage object on channel `ch`. */
static as::string GetObjectAnimeName(s32 index, s32 ch) {
    StageObject* objects = g_BattleWork->m_StageWork->m_Objects;
    s64 i = index;
    // FAKE: no code; the list and the index are made ready before the string is.
    FAKE_VALUE2(objects, i);
    as::string name("");
    mobj::Mobj* object = objects[i].m_Mobj.get();
    if (object != nullptr) {
        name = object->m_ModelLoads.m_AnimeNames[ch].c_str();
    }
    as::Context::current()->done();
    return name;
}

/** Plays an animation of the light on a stage object. */
static void ChangeObjectLightAnime(s32 index, const as::string& name) {
    mobj::Mobj* object = GetMobj(index);
    if (object != nullptr) {
        const char* str = name.c_str();
        object->m_ModelLoads.m_LightAnimeNames[0] = str;
        object->m_ModelLoads.m_Model->changeLightAnime(str, 0);
    }
    as::Context::current()->done();
}

/** A light animation that plays and has not looped yet. */
static inline bool IsLightAnimRunning(const gfx::LightAnim& anim) {
    return anim.m_IsPlaying && !anim.m_IsLooped;
}

/** Waits until the light animation of stage object `index` has looped once. */
static void WaitObjectLoopedLightAnime(s32 index) {
    mobj::Mobj* object = GetMobj(index);
    if (object != nullptr) {
        gfx::LightAnimSet* light = object->m_ModelLoads.m_Model->getObj()->m_LightAnim;
        if (light != nullptr && IsLightAnimRunning(light->m_Anims[0])) {
            as::Context::running()->wait();
            return;
        }
    }
    as::Context::current()->done();
}

/** Waits until the map object of stage object `index` is set up. */
static void WaitReadyObject(s32 index) {
    mobj::Mobj* object = GetMobj(index);
    if (object != nullptr && !object->m_StateReady) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Fades the baked lighting of a material of a stage object to its second picture, by `rate` from 0 to 1. */
static void SetBakeFade(s32 index, const as::string& name, f32 rate) {
    mobj::Mobj* object = GetMobj(index);
    if (object != nullptr) {
        const char* str = name.c_str();
        gfx::models::DefaultObj* obj = object->m_ModelLoads.m_Model->getCurrentObj();
        if (obj != nullptr) {
            obj->setBakeFade(str, rate);
        }
    }
    as::Context::current()->done();
}

/** Prepares a point of a stage object's model for use, by its name. */
static void CreateLocatorObject(s32 index, const as::string& name) {
    mobj::Mobj* object = GetMobj(index);
    if (object != nullptr) {
        const char* str = name.c_str();
        gfx::models::DefaultObj* obj = object->m_ModelLoads.m_Model->getCurrentObj();
        if (obj != nullptr) {
            obj->m_Locators->find(str);
        }
    }
    as::Context::current()->done();
}

/**
 * Draws the layer materials of stage object `index` (every material, when the whole model is a layer of pass
 * 2) translucent with depth writes.
 */
static void SetObjectDrawTranslucent(s32 index) {
    mobj::Mobj* object = GetMobj(index);
    gfx::models::DefaultObj* obj = object != nullptr ? object->m_ModelLoads.m_Model->getCurrentObj() : nullptr;
    if (obj != nullptr) {
        s32 count = obj->m_G3dModel.GetMaterialCount();
        for (s32 i = 0; i < count; i++) {
            gfx::models::ModelMaterial* material = obj->m_Materials[i];
            if (material->m_RenderPath == gfx::models::ModelMaterial::RENDER_PATH_FORWARD ||
                (obj->m_DisplayType == gfx::models::DefaultObj::DISPLAY_TYPE_LAYER && obj->m_RenderPass == gfx::models::DefaultObj::RENDER_PASS_LAYER)) {
                material->m_DrawType = gfx::models::ModelMaterial::DRAW_TYPE_DEPTH_WRITE_TRANSLUCENT;
            }
        }
    }
    as::Context::current()->done();
}

/**
 * Makes a stage object fade from the opacity its materials have, instead of from fully solid, and takes away
 * its shadow.
 */
static void SetObjectModelFadeModeToOriginalOpacity(s32 index) {
    StageObject& stageObject = g_BattleWork->m_StageWork->m_Objects[index];
    mobj::Mobj* object = stageObject.m_Mobj.get();
    if (object != nullptr) {
        object->setModelFadeModeToOriginalOpacity();
        wld::base::Model* model = static_cast<wld::base::Model*>(stageObject.m_Mobj.operator->()->m_ModelLoads.m_Model.get());
        if (model != nullptr) {
            model->getObj()->m_CastShadow = false;
        }
    }
    as::Context::current()->done();
}

namespace {

/**
 * An order of a map object's transform that keeps the emitters of the effect `m_Id` at `m_Offset` (moved by
 * (4, 4, -8.5)) and kills the effect once the battle ends (SunlightSetup).
 */
class SortOrderCameraBind : public gfx::SrtOrder {
public:
    explicit SortOrderCameraBind(gfx::Srt* owner) : gfx::SrtOrder(owner, "<?>"), m_Dist(0.0f), m_LimitZ(0.0f) {}
    ~SortOrderCameraBind() override {
        if (m_Effect.isValid()) {
            eft::g_Manager->killEffect(m_Effect.m_Effect);
        }
    }

    /**
     * Keeps the parts of the effect at their place each frame, and ends the effect once the battle is over.
     */
    void apply() override {
        if (!m_Effect.isValid()) {
            return;
        }
        eft::Effect* effect = m_Effect.m_Effect;
        math::Vec3 pos = m_Offset + math::Vec3(4.0f, 4.0f, -8.5f);
        for (u32 i = 0; i < static_cast<u32>(effect->m_EmitterCount); i++) {
            s32 index = i;
            if (effect->m_EmitterCount > index && effect->m_Emitters[index] != nullptr) {
                effect->m_Emitters[index]->m_Translate->set(pos);
            }
        }
        *m_OwnerDirty = true;
        if (g_BattleWork->m_SeqEnd < BTLSEQ_END_LEVEL_UP_CURTAIN) {
            return;
        }
        if (m_Effect.isValid()) {
            eft::g_Manager->killEffect(m_Effect.m_Effect);
        }
    }

    as::string m_Id;     // 0x40: the effect's name
    f32 m_Dist;          // 0x58
    f32 m_LimitZ;        // 0x5c
    math::Vec3 m_Offset;  // 0x60
    eft::Handle m_Effect;  // 0x70
};

}  // namespace

/** Binds the sunlight effect `id` to the transform of `handle`'s model, at `offset`. */
static void SunlightSetup(mobj::MobjHandle handle, const as::string& id, f32 dist, f32 limitZ,
                          const math::Vec3& offset) {
    wld::base::Model* model = handle.get()->m_ModelLoads.m_Model.get();
    gfx::Srt& srt = model->getSrt();
    SortOrderCameraBind* order = new SortOrderCameraBind(&srt);
    srt.m_Orders.push_back(*order);
    order->m_Id = id;
    order->m_Dist = dist;
    math::Vec3 pos = offset;
    order->m_LimitZ = limitZ;
    order->m_Offset = pos;
    // The effect called `id` among every category's effects.
    eft::Manager* mgr = eft::g_Manager;
    const char* name = order->m_Id.c_str();
    eft::Handle found;
    for (u64 i = 0; i < mgr->m_Categories.size(); i++) {
        eft::Category* category = mgr->m_Categories[i].get();
        for (eft::Effect& effect : category->m_Effects) {
            // FAKE: no code; keeps the address of `name` at hand across the loop.
            FAKE_VALUE(name);
            if (effect.m_Name[0] != '\0' && strcmp(effect.m_Name, name) == 0) {
                found = eft::Handle(&effect, effect.m_Id);
                goto done;
            }
        }
    }
done:
    order->m_Effect = found;
    as::Context::current()->done();
}

/**
 * Whether the script `handle` names still runs; the handle of a running context that is no longer registered
 * is emptied.
 */
static inline bool CheckEventRunning(as::ContextHandle& handle) {
    as::Context* context = handle.get();
    if (context == nullptr || context->m_State != as::Context::STATE_RUNNING) {
        return false;
    }
    if (context->m_HandleIndex != as::HandlePtr::INVALID_INDEX && as::g_HandleTable[context->m_HandleIndex].ptr == context) {
        return true;
    }
    handle = as::ContextHandle();
    return false;
}

/** Whether the script `handle` names runs and is still registered (the handle is left as it is). */
static inline bool IsEventRunning(const as::ContextHandle& handle) {
    as::Context* context = handle.get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING &&
           context->m_HandleIndex != as::HandlePtr::INVALID_INDEX &&
           as::g_HandleTable[context->m_HandleIndex].ptr == context;
}

/**
 * Whether every enemy has acted: outside the enemies' phase, or when no enemy that is not dead has moves
 * left (the wait natives hold until then).
 */
static inline bool AllEnemiesActed() {
    BattleWork* wp = g_BattleWork;
    if (wp->m_Phase != seq::BTLSEQ_PHASE_MONSTER) {
        return true;
    }
    s32 i;
    for (i = 0; i != UNIT_MAX; i++) {
        unit::BTLUNIT* unit = wp->getUnit(wp->m_UnitOrder[i]);
        if (unit == nullptr || unit->m_KindId != UNITKIND_ENEMY) {
            continue;
        }
        s32 turn;
        s32 power;
        unit->getStatus(STATUS_DEAD, &turn, &power);
        bool dead = turn != 0;
        // The battle work is read again after the status call.
        wp = g_BattleWork;
        if (!dead && unit->m_MultiItemState != UNIT_MOVE_STATE_DONE && unit->m_MoveCount > 0) {
            break;
        }
    }
    return i >= UNIT_MAX;
}

/**
 * AllEnemiesActed with the death test through IsUnitDead (for the waits on the fog and the falling objects).
 */
static inline bool EnemiesDoneActing() {
    BattleWork* wp = g_BattleWork;
    if (wp->m_Phase != seq::BTLSEQ_PHASE_MONSTER) {
        return true;
    }
    s32 i;
    for (i = 0; i != UNIT_MAX; i++) {
        unit::BTLUNIT* unit = wp->getUnit(wp->m_UnitOrder[i]);
        if (unit == nullptr || unit->m_KindId != UNITKIND_ENEMY) {
            continue;
        }
        bool dead = IsUnitDead(unit);
        // The battle work is read again after the status call.
        wp = g_BattleWork;
        if (!dead && unit->m_MultiItemState != UNIT_MOVE_STATE_DONE && unit->m_MoveCount > 0) {
            break;
        }
    }
    return i >= UNIT_MAX;
}

/** Whether the units' events and the status messages are done. */
static inline bool AreUnitEventsDone() {
    return g_BattleWork->m_Command->waitAllActiveEvtEndEx(false, true) && !BattleStatusChangeMsgCheck();
}

/**
 * Waits until the enemies have acted and the stage's scripts (the fog, the third nozzle, the falling frame)
 * end.
 */
static void _set_mobj_shake_wait() {
    StageWork* stage = g_BattleWork->m_StageWork;
    if (!AllEnemiesActed()) {
        stage->m_MobjShakeWaitsEnemy = true;
        as::Context::running()->wait();
        return;
    }
    stage->m_MobjShakeWaitsEnemy = false;
    if (!AreUnitEventsDone() || IsEventRunning(stage->m_FogEvent) ||
        IsEventRunning(stage->m_NozzleTurnEvent[2]) || IsEventRunning(stage->m_FallFrameEvent)) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** The audience grows by a twentieth of its base count. */
static void _bgset_audience_bgset_access() {
    AudienceWork* audience = g_BattleWork->m_Audience;
    // AudienceWork::addTargetNum(m_BaseNum * 0.05f, 0.0f), written out.
    f32 num = audience->m_BaseNum * (5.0f * 0.01f);
    f32 extra = audience->m_TargetExtraNum + 0.0f;
    audience->m_TargetExtraNum = extra;
    f32 step = num;
    if (extra > 0.0f && num < 0.0f) {
        step = 0.0f;
        audience->m_TargetExtraNum = num + extra;
        if (num + extra < 0.0f) {
            audience->m_TargetExtraNum = 0.0f;
            step = num + extra;
        }
    } else if (extra < 0.0f && num > 0.0f) {
        step = 0.0f;
        audience->m_TargetExtraNum = num + extra;
        if (num + extra > 0.0f) {
            audience->m_TargetExtraNum = 0.0f;
            step = num + extra;
        }
    }
    audience->stepTargetNum(step);
    if (audience->m_TargetNum < 0.0f) {
        audience->m_TargetNum = 0.0f;
    }
    if (audience->m_TargetNum > static_cast<f32>(audience->m_Max)) {
        audience->m_TargetNum = static_cast<f32>(audience->m_Max);
    }
    if (audience->m_TargetExtraNum < -1000.0f) {
        audience->m_TargetExtraNum = -1000.0f;
    } else if (audience->m_TargetExtraNum > 1000.0f) {
        audience->m_TargetExtraNum = 1000.0f;
    }
    as::Context::current()->done();
}

/** Marks the map objects of belonging `belong` (BTLBGSETBELONG_*) destroyed. */
static void _mobj_destroy(s32 belong) {
    using namespace wld::btl::stage;
    // Kept (possibly original): every case but A2P is [[likely]]; equal weights would put that case in another place.
    switch (belong) {
    [[likely]] case BTLBGSETBELONG_A1:
    [[likely]] case BTLBGSETBELONG_A1PE:
        g_BattleWork->m_StageWork->m_Flags |= STAGE_FLAG_DESTROYED_A1P;
        g_BattleWork->m_StageWork->m_Flags |= STAGE_FLAG_DESTROYED_A1E;
        g_BattleWork->m_StageWork->m_Flags |= STAGE_FLAG_DESTROYED_A1;
        break;
    // Kept (possibly original): branch hint.
    [[likely]] case BTLBGSETBELONG_A1P:
        g_BattleWork->m_StageWork->m_Flags |= STAGE_FLAG_DESTROYED_A1P;
        break;
    [[likely]] case BTLBGSETBELONG_A1E:
        g_BattleWork->m_StageWork->m_Flags |= STAGE_FLAG_DESTROYED_A1E;
        break;
    // Kept (possibly original): branch hint.
    [[likely]] case BTLBGSETBELONG_A2:
    [[likely]] case BTLBGSETBELONG_A2PE:
        g_BattleWork->m_StageWork->m_Flags |= STAGE_FLAG_DESTROYED_A2P;
        g_BattleWork->m_StageWork->m_Flags |= STAGE_FLAG_DESTROYED_A2E;
        g_BattleWork->m_StageWork->m_Flags |= STAGE_FLAG_DESTROYED_A2;
        break;
    [[likely]] case BTLBGSETBELONG_A2E:
        g_BattleWork->m_StageWork->m_Flags |= STAGE_FLAG_DESTROYED_A2E;
        break;
    // Kept (possibly original): branch hint.
    [[likely]] case BTLBGSETBELONG_A2R:
    [[likely]] case BTLBGSETBELONG_A2RPE:
        g_BattleWork->m_StageWork->m_Flags |= STAGE_FLAG_DESTROYED_A2RP;
        g_BattleWork->m_StageWork->m_Flags |= STAGE_FLAG_DESTROYED_A2RE;
        g_BattleWork->m_StageWork->m_Flags |= STAGE_FLAG_DESTROYED_A2R;
        break;
    [[likely]] case BTLBGSETBELONG_A2RP:
        g_BattleWork->m_StageWork->m_Flags |= STAGE_FLAG_DESTROYED_A2RP;
        break;
    // Kept (possibly original): branch hint.
    [[likely]] case BTLBGSETBELONG_A2RE:
        g_BattleWork->m_StageWork->m_Flags |= STAGE_FLAG_DESTROYED_A2RE;
        break;
    [[likely]] case BTLBGSETBELONG_B:
    [[likely]] case BTLBGSETBELONG_BPE:
        g_BattleWork->m_StageWork->m_Flags |= STAGE_FLAG_DESTROYED_BP;
        g_BattleWork->m_StageWork->m_Flags |= STAGE_FLAG_DESTROYED_BE;
        g_BattleWork->m_StageWork->m_Flags |= STAGE_FLAG_DESTROYED_B;
        break;
    // Kept (possibly original): branch hint.
    [[likely]] case BTLBGSETBELONG_BP:
        g_BattleWork->m_StageWork->m_Flags |= STAGE_FLAG_DESTROYED_BP;
        break;
    [[likely]] case BTLBGSETBELONG_BE:
        g_BattleWork->m_StageWork->m_Flags |= STAGE_FLAG_DESTROYED_BE;
        break;
    case BTLBGSETBELONG_A2P:
        g_BattleWork->m_StageWork->m_Flags |= STAGE_FLAG_DESTROYED_A2P;
        break;
    }
    as::Context::current()->done();
}

/**
 * Waits until the units' events, the fog, the enemies' moves and the first two nozzles' scripts are done
 * (`arg` is not read).
 */
static void _nozzle_work_wait(bool arg) {
    StageWork* stage = g_BattleWork->m_StageWork;
    (void)arg;
    if (!AreUnitEventsDone() || CheckEventRunning(stage->m_FogEvent)) {
        as::Context::running()->wait();
        return;
    }
    if (!AllEnemiesActed()) {
        stage->m_NozzleWaitsEnemy = true;
        as::Context::running()->wait();
        return;
    }
    stage->m_NozzleWaitsEnemy = false;
    if (CheckEventRunning(stage->m_NozzleTurnEvent[0]) || CheckEventRunning(stage->m_NozzleTurnEvent[1])) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/**
 * Waits until the units' events, the fog and the enemies' moves are done; at once when the battle is decided
 * or the turn was reset.
 */
static void _nozzle_turn_wait() {
    StageWork* stage = g_BattleWork->m_StageWork;
    if (!g_BattleWork->m_Command->waitAllActiveEvtEndEx(false, true)) {
        as::Context::running()->wait();
        return;
    }
    if (g_BattleWork->m_Command->checkConcluded(false) || (g_BattleWork->m_BattleFlags & BATTLEFLAG_TURN_RESET)) {
        as::Context::current()->done();
        return;
    }
    if (CheckEventRunning(stage->m_FogEvent)) {
        as::Context::running()->wait();
        return;
    }
    if (!AllEnemiesActed()) {
        stage->m_NozzleWaitsEnemy = true;
        as::Context::running()->wait();
        return;
    }
    stage->m_NozzleWaitsEnemy = false;
    as::Context::current()->done();
}

/**
 * Waits until the units' events, the fog and the third nozzle's script are done, then suspends the script.
 */
static void _fall_frame_wait() {
    StageWork* stage = g_BattleWork->m_StageWork;
    if (!AreUnitEventsDone() || CheckEventRunning(stage->m_FogEvent) ||
        CheckEventRunning(stage->m_NozzleTurnEvent[2])) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->end(as::NATIVE_SUSPEND);
}

/**
 * On the first call, starts the ceiling fall event of every unit that has one and is not dead; then waits
 * until those events end.
 */
static void _fall_frame_wait_unit_ready() {
    if (as::Context::running()->isFirstCall()) {
        for (s32 i = 0; i < UNIT_MAX; i++) {
            unit::BTLUNIT* unit = g_BattleWork->m_Units[i];
            if (unit == nullptr || (unit->m_UnitFlags & unit::UNITFLAG_Broken) != 0) {
                continue;
            }
            if (wld::btl::IsUnitDead(unit)) {
                continue;
            }
            const unit::UnitWork& func = unit->m_CeilFallEvent.m_Func;
            if (func.getInt() == 0) {
                continue;
            }
            // getEventFunc written out, with one case for each type.
            s64 event;
            switch (func.m_Type) {
            case unit::UNITWORK_STRING:
                event = reinterpret_cast<s64>(func.m_Value.str);
                break;
            case unit::UNITWORK_POINTER:
                event = reinterpret_cast<s64>(func.m_Value.pointer);
                break;
            case unit::UNITWORK_INT:
                event = func.m_Value.i;
                break;
            default:
                event = 0;
                break;
            }
            as::ContextHandle context =
                unit::RunUnitEvent(unit->m_ScriptRes, unit->m_UnitData->m_ScriptName, unit->m_Id, "ceilFall",
                                   reinterpret_cast<const char*>(event), 0);
            context->m_BattleUnitId = unit->m_Id;
            unit->m_CeilFallEventContext = context;
        }
    }
    for (s32 i = 0; i < UNIT_MAX; i++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit == nullptr || (unit->m_UnitFlags & unit::UNITFLAG_Broken) != 0) {
            continue;
        }
        // A running context that lost its registration empties the handle; then the busy test.
        as::ContextHandle& handle = unit->m_CeilFallEventContext;
        as::Context* context = handle.get();
        if (context != nullptr && context->m_State == as::Context::STATE_RUNNING &&
            (context->m_HandleIndex == as::HandlePtr::INVALID_INDEX ||
             as::g_HandleTable[context->m_HandleIndex].ptr != context)) {
            handle.reset();
        }
        if (unit::IsEventBusy(handle)) {
            as::Context::running()->wait();
            return;
        }
    }
    as::Context::current()->done();
}

/**
 * Waits until the units' events, the status messages and the fog, the enemies' moves and the first nozzle
 * are done.
 */
static void _fog_work_wait() {
    StageWork* stage = g_BattleWork->m_StageWork;
    if (!AreUnitEventsDone()) {
        as::Context::running()->wait();
        return;
    }
    if (!EnemiesDoneActing()) {
        stage->m_FogWaitsEnemy = true;
        as::Context::running()->wait();
        return;
    }
    stage->m_FogWaitsEnemy = false;
    as::Context::current()->done();
}

/**
 * Waits until the enemies have acted, the units' events are done and the fog, the third nozzle, the falling
 * frame and the first stage script end.
 */
static void _object_fall_wait() {
    StageWork* stage = g_BattleWork->m_StageWork;
    if (!EnemiesDoneActing()) {
        stage->m_ObjectFallWaitsEnemy = true;
        as::Context::running()->wait();
        return;
    }
    stage->m_ObjectFallWaitsEnemy = false;
    if (!AreUnitEventsDone()) {
        as::Context::running()->wait();
        return;
    }
    if (CheckEventRunning(stage->m_FogEvent) || CheckEventRunning(stage->m_NozzleTurnEvent[2]) ||
        CheckEventRunning(stage->m_FallFrameEvent) || CheckEventRunning(stage->m_Events[0])) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** A random number from 0 to |max| - 1 (0 for 0), as GameCube TTYD's irand. */
static inline s32 StageRand(s32 max) {
    if (max == 0) {
        return 0;
    }
    s32 range = max < 0 ? -max : max;
    std::uniform_int_distribution<s32> dist(0, range - 1);
    return dist(math::g_RandomEngine);
}

/**
 * Picks the kind of the falling object (BTLFALLOBJECT_KIND_*) by the stage's weights: the statue only off
 * the audience's area, and neither it nor the meteorite when the battle's set rules them out (1000 tries,
 * then the water).
 */
static s32 _object_fall_lots_type() {
    const StageFallData* fall = g_BattleWork->m_StageWork->m_FallData;
    const BattleSetData* set = g_BattleWork->m_FieldBattleInfo->m_SetData;
    s32 kind = wld::btl::stage::BTLFALLOBJECT_KIND_WATER;
    s32 tries = 1000;
    while (true) {
        s32 sum = 0;
        for (s32 i = 0; i < 9; i++) {
            sum += fall->m_KindRates[i];
        }
        u32 r = StageRand(sum);
        s32 i = 0;
        for (; i < 8; i++) {
            r -= fall->m_KindRates[i];
            if ((s32)r < 0) {
                break;
            }
        }
        if (i == wld::btl::stage::BTLFALLOBJECT_KIND_WATER) {
            break;
        }
        if (i == wld::btl::stage::BTLFALLOBJECT_KIND_STATUE) {
            if (g_BattleWork->m_BattleFlags & BATTLEFLAG_BATTLE_ON_AUDIENCE_AREA) {
                if (--tries == 0) {
                    break;
                }
                continue;
            }
        }
        if (i == wld::btl::stage::BTLFALLOBJECT_KIND_STATUE || i == wld::btl::stage::BTLFALLOBJECT_KIND_METEORITE) {
            if (set->m_Flags & BATTLESET_FLAG_OBJECT_FALL_NO_BIG) {
                if (--tries == 0) {
                    break;
                }
                continue;
            }
        }
        kind = i;
        break;
    }
    as::Context::current()->done();
    return kind;
}

/**
 * Picks what the falling object of kind `kind` falls on (`type`, BTLFALLOBJ_TARGETTYPE_*) by the stage's
 * weights; for the audience (once a crystal star is held, the audience can be hit and the kind is not the
 * statue or the meteorite), also the seat `member` it falls on (`unit` -1). True for the audience.
 */
static bool _object_fall_choice_targe(s32 kind, s32& type, s32& unit, s32& member) {
    using namespace wld::btl::stage;
    const StageFallData* fall = g_BattleWork->m_StageWork->m_FallData;
    type = BTLFALLOBJ_TARGETTYPE_PLAYER;
    bool audience;
    while (true) {
        if (kind == BTLFALLOBJECT_KIND_COIN) {
            kind = BTLFALLOBJECT_KIND_TARAI;  // the coins take the washtub's weights
        }
        const s32* rates = fall->m_TargetRates[0];
        s32 idx = kind * 3;
        s32 player = rates[idx];
        s32 enemy = player + rates[idx + 1];
        s32 sum = enemy + rates[idx + 2];
        s32 r = StageRand(sum);
        if (r < player) {
            type = BTLFALLOBJ_TARGETTYPE_PLAYER;
            audience = false;
            break;
        }
        if (r < enemy) {
            type = BTLFALLOBJ_TARGETTYPE_ENEMY;
            audience = false;
            break;
        }
        if (r < sum) {
            type = BTLFALLOBJ_TARGETTYPE_AUDIENCE;
        } else if (type != BTLFALLOBJ_TARGETTYPE_AUDIENCE) {
            continue;
        }
        if (pouch::g_PouchData->starStones == 0 ||
            (g_BattleWork->m_Audience->m_BaseFlags & wld::btl::audience::BATTLE_AUDIENCEBASE_FLAG_NO_BAD_EVENT) ||
            (kind & ~1) == BTLFALLOBJECT_KIND_STATUE) {
            continue;
        }
        type = BTLFALLOBJ_TARGETTYPE_AUDIENCE;
        unit = -1;
        u32 row = math::Randi(2);
        s32 column = row < 3 ? row + math::Randi(11 - row * 2) + 4 : 10;
        member = column + row * 20;
        audience = true;
        break;
    }
    as::Context::current()->done();
    return audience;
}

/** The system NPC unit (the falling objects' attacker), or null. */
static inline unit::BTLUNIT* FindSystemUnit() {
    for (s32 i = 0; i < UNIT_MAX; i++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[i];
        if (unit != nullptr && unit->m_Kind == "UNITKIND_NPC_SYSTEM") {
            return unit;
        }
    }
    return nullptr;
}

/**
 * Whether the falling object's weapon `weapon` would hit part `partsId` of unit `unitId`
 * (BattlePreCheckDamage from the system unit; 0 against the audience). `ignoreGuard` and `pierce` add the
 * check flags 0x100 and 0x100000.
 */
static s32 _object_fall_precheck(const as::string& weapon, s32 targetType, bool ignoreGuard, bool pierce,
                                 s32 unitId, s32 partsId) {
    data::WEAPON* data = data::g_WeaponTable.Find(weapon.c_str());
    s32 result;
    if (targetType == wld::btl::stage::BTLFALLOBJ_TARGETTYPE_AUDIENCE) {
        result = 0;
    } else {
        u32 flags = ignoreGuard ? BTL_CODE_FLAG_LASTATTACK : 0;
        if (pierce) {
            flags |= BTL_CODE_FLAG_ALWAYS_HIT;
        }
        unit::BTLUNIT* attacker = FindSystemUnit();
        unit::BTLUNIT* target = g_BattleWork->getUnit(unitId);
        unit::UNITPARTS* parts = nullptr;
        if (target != nullptr) {
            parts = target->getParts(partsId);
        }
        result = BattlePreCheckDamage(attacker, target, parts, data, flags);
    }
    as::Context::current()->done();
    return result;
}

/** Ends the fog of both sides at once. */
static void DispellFog() {
    g_BattleWork->m_StageWork->endFog();
    as::Context::current()->done();
}

namespace wld {
namespace btl {
/** Fills `work` with the targets of its weapon. */
void SamplingEnemy(WeaponTargetWork* work);
/** Picks one of the targets of `work` by `flags` (WEAPON::m_ChoiceFlags). */
void ChoiceSamplingEnemy(WeaponTargetWork* work, u32 flags, s32* unit, s32* parts);
/** Checks the guard of `unit`'s action command against `weapon`. */
s32 BattleActionCommandCheckDefence(ACWork* ac, unit::BTLUNIT* unit, data::WEAPON* weapon);
}  // namespace btl
}  // namespace wld

/** A roll from 0 to 99. */
static inline s32 StageRandom() {
    std::uniform_int_distribution<s32> dist(0, 99);
    return dist(math::g_RandomEngine);
}

/** Whether `chance` (in hundredths) comes up. */
static inline bool StageChance(s32 chance) {
    std::uniform_int_distribution<s32> dist(0, 99);
    return dist(math::g_RandomEngine) < chance;
}

/** Whether `unit` has turns left of `status`. */
static inline bool HasStatusTurns(unit::BTLUNIT* unit, s32 status) {
    s32 turn;
    s32 power;
    unit->getStatus(status, &turn, &power);
    return turn != 0;
}

/**
 * Makes the falling object of kind `kind` easier on Mario: a fork while he sleeps, water while another
 * status troubles him, and coins while his HP is low, each by the chances of the battle's parameters. Any
 * other unit `unitId` keeps `kind`.
 */
static s32 _object_fall_check_easy(s32 kind, s32 targetType, s32& unitId) {
    using namespace wld::btl::stage;
    (void)targetType;
    s32 result = kind;
    if (g_BattleWork->m_Units[static_cast<u32>(unitId)]->m_KindId == UNITKIND_MARIO) {
        unit::BTLUNIT* mario = g_BattleWork->getMario();
        if (HasStatusTurns(mario, STATUS_SLEEP)) {
            s32 chance = static_cast<s32>(data::GetParamData("ADJUST_SLEEP_STATUS_FALL_FORK", 0)->m_Value);
            result = StageChance(chance) ? BTLFALLOBJECT_KIND_FORK : kind;
        } else {
            static const s32 s_BadStatuses[] = {STATUS_STAN, STATUS_GURUGURU, STATUS_POISON, STATUS_CONFUSION};
            bool bad = false;
            for (s32 status : s_BadStatuses) {
                if (HasStatusTurns(mario, status)) {
                    bad = true;
                    break;
                }
            }
            if (!bad && mario->checkStatus(STATUS_BIRIBIRI)) {
                bad = true;
            }
            static const s32 s_MoreBadStatuses[] = {STATUS_FIRE, STATUS_FREEZE, STATUS_SMALL,
                                                    STATUS_YOWAYOWA, STATUS_SOFT, STATUS_OVERTURN,
                                                    STATUS_SLOW, STATUS_TERROR};
            if (!bad) {
                for (s32 status : s_MoreBadStatuses) {
                    if (HasStatusTurns(mario, status)) {
                        bad = true;
                        break;
                    }
                }
            }
            if (bad) {
                s32 chance = static_cast<s32>(data::GetParamData("ADJUST_BAD_STATUS_FALL_WATER", 0)->m_Value);
                result = StageChance(chance) ? BTLFALLOBJECT_KIND_WATER : kind;
            } else {
                unit::BTLUNIT* player = g_BattleWork->getMario();
                s32 hp1 = static_cast<s32>(data::GetParamData("ADJUST_PLAYER_HP1", 0)->m_Value);
                s32 hp2 = static_cast<s32>(data::GetParamData("ADJUST_PLAYER_HP2", 0)->m_Value);
                s32 coin1 = static_cast<s32>(data::GetParamData("ADJUST_HP1_FALL_COIN", 0)->m_Value);
                f32 coin2 = data::GetParamData("ADJUST_HP2_FALL_COIN", 0)->m_Value;
                s32 r = StageRandom();
                s32 rate = player->m_Hp * 100 / player->m_MaxHp;
                if (hp2 < rate) {
                    if (rate <= hp1) {
                        if (r < coin1) {
                            result = BTLFALLOBJECT_KIND_COIN;
                        }
                    }
                } else if (r < static_cast<s32>(coin2)) {
                    result = BTLFALLOBJECT_KIND_COIN;
                }
            }
        }
    }
    as::Context::current()->done();
    return result;
}

/**
 * Picks the target of the falling object's weapon `name` among `side`'s targets (0: Mario's side, as Mario;
 * 1: as the system unit), into `unitId` and `partsId`; false when there is none. Every kind but the
 * meteorite also aims at the other side (WEAPON_TARGET_FLAG_SIDE_OTHER).
 */
static bool _object_fall_setup_weapon(const as::string& name, s32 kind, s32 side, s32& unitId, s32& partsId) {
    data::WEAPON* weapon = data::g_WeaponTable.Find(name.c_str());
    u32 flags = weapon->m_TargetFlags & ~data::WEAPON_TARGET_FLAG_SIDE_MASK;
    if (kind != wld::btl::stage::BTLFALLOBJECT_KIND_METEORITE) {
        flags |= data::WEAPON_TARGET_FLAG_SIDE_OTHER;
    }
    weapon->m_TargetFlags = flags;
    {
        WeaponTargetWork work;
        memset(&work, 0, sizeof(work));
        if (side == 1) {
            unit::BTLUNIT* attacker = FindSystemUnit();
            s32 attackUnitId = attacker->m_Id;
            u32 targetFlags = weapon->m_TargetFlags;
            u32 attackFlags = weapon->m_AttackFlags;
            s32 dir = static_cast<s8>(-g_BattleWork->m_Alliances[1].m_FaceDirection);
            work.m_Weapon = weapon;
            work.m_AttackUnitId = attackUnitId;
            work.m_TargetBelong = 1;
            work.m_TargetFlags = targetFlags;
            work.m_AttackFlags = attackFlags;
            work.m_Dir = dir;
            if (g_BattleWork->m_Units[static_cast<u32>(work.m_AttackUnitId)]->m_Token & unit::UNITTOKEN_CONFUSE_ACT) {
                u32 sides = work.m_TargetFlags & data::WEAPON_TARGET_FLAG_SIDE_MASK;
                if (sides == data::WEAPON_TARGET_FLAG_SIDE_OWN) {
                    work.m_TargetFlags = (work.m_TargetFlags & ~data::WEAPON_TARGET_FLAG_SIDE_MASK) |
                                         data::WEAPON_TARGET_FLAG_SIDE_OTHER;
                } else if (sides == data::WEAPON_TARGET_FLAG_SIDE_OTHER) {
                    work.m_TargetFlags = (work.m_TargetFlags & ~data::WEAPON_TARGET_FLAG_SIDE_MASK) |
                                         data::WEAPON_TARGET_FLAG_SIDE_OWN;
                }
            }
            SamplingEnemy(&work);
            if (work.m_TargetCount <= 0) {
                goto fail;
            }
            s32 unit;
            s32 parts;
            ChoiceSamplingEnemy(&work, weapon->m_ChoiceFlags, &unit, &parts);
            unitId = unit;
            partsId = parts;
        } else if (side == 0) {
            {
                unit::BTLUNIT* attacker = g_BattleWork->getMario();
                s32 attackUnitId = attacker->m_Id;
                u32 targetFlags = weapon->m_TargetFlags;
                u32 attackFlags = weapon->m_AttackFlags;
                s32 dir = static_cast<s8>(-g_BattleWork->m_Alliances[0].m_FaceDirection);
                work.m_Weapon = weapon;
                work.m_AttackUnitId = attackUnitId;
                work.m_TargetBelong = 0;
                work.m_TargetFlags = targetFlags;
                work.m_AttackFlags = attackFlags;
                work.m_Dir = dir;
                if (g_BattleWork->m_Units[static_cast<u32>(work.m_AttackUnitId)]->m_Token & unit::UNITTOKEN_CONFUSE_ACT) {
                    u32 sides = work.m_TargetFlags & data::WEAPON_TARGET_FLAG_SIDE_MASK;
                    if (sides == data::WEAPON_TARGET_FLAG_SIDE_OWN) {
                        work.m_TargetFlags = (work.m_TargetFlags & ~data::WEAPON_TARGET_FLAG_SIDE_MASK) |
                                             data::WEAPON_TARGET_FLAG_SIDE_OTHER;
                    } else if (sides == data::WEAPON_TARGET_FLAG_SIDE_OTHER) {
                        work.m_TargetFlags = (work.m_TargetFlags & ~data::WEAPON_TARGET_FLAG_SIDE_MASK) |
                                             data::WEAPON_TARGET_FLAG_SIDE_OWN;
                    }
                }
            }
            SamplingEnemy(&work);
            if (work.m_TargetCount <= 0) {
            fail:
                as::Context::current()->done();
                return false;
            }
            s32 unit;
            s32 parts;
            ChoiceSamplingEnemy(&work, weapon->m_ChoiceFlags, &unit, &parts);
            unitId = unit;
            partsId = parts;
        }
    }
    as::Context::current()->done();
    return true;
}

/** The part `partsId` of the unit `unitId`, or null when either is gone. */
static inline unit::UNITPARTS* FindParts(s32 unitId, s32 partsId) {
    unit::BTLUNIT* unit = g_BattleWork->getUnit(unitId);
    if (unit == nullptr) {
        return nullptr;
    }
    return unit->getParts(partsId);
}

/** The script a handle points at, or null once it is gone. */
// FAKE: ContextHandle::get() with the handle's serial number read before the slot's.
static inline as::Context* FindContext(const as::ContextHandle& handle) {
    if (handle.m_Index == as::HandlePtr::INVALID_INDEX) {
        return nullptr;
    }
    as::HandleEntry& entry = as::g_HandleTable[handle.m_Index];
    if (entry.ptr == nullptr) {
        return nullptr;
    }
    u64 serial = handle.m_Serial;
    return entry.serial == serial ? static_cast<as::Context*>(entry.ptr) : nullptr;
}

/**
 * The falling object of kind `kind` strikes with the weapon `name`, as an attack of the system unit: at part
 * `partsId` of unit `unitId`, or at everybody the weapon reaches when it is not a weapon for one target. For
 * one target `preCheckCode` is what the check before the fall said (BTL_CODE_PROPHECY_*): a hit does the
 * damage, a lucky dodge only shows its sign.
 */
static void _object_fall_attack(const as::string& name, s32 kind, s32 unitId, s32 partsId, bool ignoreGuard,
                                s32 preCheckCode) {
    data::WEAPON* weapon = data::g_WeaponTable.Find(name.c_str());
    unit::BTLUNIT* target = g_BattleWork->getUnit(unitId);
    unit::UNITPARTS* parts = nullptr;
    if (target != nullptr) {
        parts = target->getParts(partsId);
    }

    // The enemies' reaction to a hit Mario or partner.
    // FAKE: always_inline: the game has these two lambdas inlined wherever they are used.
    auto triggerReactions = [](unit::BTLUNIT* hitTarget) __attribute__((always_inline)) {
        if (static_cast<u32>(hitTarget->m_KindId - UNITKIND_MARIO) >= 3) {
            return;
        }
        s32 power;
        for (s32 i = 0; i < UNIT_MAX; i++) {
            unit::BTLUNIT* enemy = g_BattleWork->m_Units[i];
            if (enemy == nullptr || enemy->m_KindId != UNITKIND_ENEMY) {
                continue;
            }
            // A reaction that is already running is left alone.
            {
                s32 turn;
                enemy->getStatus(wld::btl::STATUS_DEAD, &turn, &power);
                if (turn != 0) {
                    continue;
                }
            }
            as::Context* attack = as::ContextHandle(FindContext(enemy->m_AttackEventContext)).get();
            if (attack != nullptr && attack->m_State == as::Context::STATE_RUNNING) {
                continue;
            }
            as::Context* damage = as::ContextHandle(FindContext(enemy->m_DamageEventContext)).get();
            if (damage != nullptr && damage->m_State == as::Context::STATE_RUNNING) {
                continue;
            }
            unit::UnitWork data = unit::FindUnitData(enemy, BATTLEDATAINDEX_EVT_REACTION);
            if (data.getInt() == 0) {
                continue;
            }
            wld::res::ResHandle& script = enemy->m_ScriptRes;
            s64 reaction = data.getEventFunc();
            as::ContextHandle handle = unit::RunUnitEvent(script, enemy->m_UnitData->m_ScriptName, enemy->m_Id,
                                                          "enemy_reaction_event",
                                                          reinterpret_cast<const char*>(reaction), 0);
            if (handle.get() != nullptr) {
                handle.get()->m_BattleUnitId = enemy->m_Id;
                enemy->m_AttackEventContext = handle;
            }
            g_BattleWork->m_BattleFlags |= BATTLEFLAG_REACTION_POSE_START;
        }
    };

    // A lucky dodge: its sign over the target (higher when the other of the pair stands in front) and the
    // target's event for it.
    // FAKE: always_inline, so that it is inlined at every use, as in the game.
    auto handleLuckyDodge = [](unit::BTLUNIT* guardTarget) __attribute__((always_inline)) {
        math::Vec3 pos;
        pos = guardTarget->m_Position;
        pos.set_y(pos.get_y() + 40.0f);
        if ((guardTarget->m_KindId & ~2) == UNITKIND_MARIO) {
            unit::BTLUNIT* other =
                guardTarget->m_KindId == UNITKIND_PARTY ? g_BattleWork->getMario() : g_BattleWork->getParty();
            if (other != nullptr && pos.get_x() <= other->m_Position.get_x()) {
                pos.set_y(pos.get_y() + 20.0f);
            }
        }
        g_BattleWork->m_UIManager->getUI<wld::btl::ui::UIAC>()->showSuccess(BTL_PRIZELV_LUCKY, pos.get_x(),
                                                                            pos.get_y(), pos.get_z());
        guardTarget->m_DamagePattern = 0;
        if (guardTarget->m_DamageEvent.m_Func.getInt() != 0) {
            unit::UnitWork func(guardTarget->m_DamageEvent.m_Func);
            guardTarget->runDamageEvent(BTL_CODE_FLAG_LASTATTACK | BTL_CODE_AVOID_LUCKY, func);
        }
    };

    auto canGuard = [](unit::BTLUNIT* u) {
        return u->m_Belong == unit::BTL_BELONG_PLAYER && u->m_Kind != "UNITKIND_MARIO_KOURA" &&
               u->m_Status.m_SleepTurn == 0 && u->m_Status.m_StopTurn == 0 && u->m_Status.m_FreezeTurn == 0 &&
               u->m_Status.m_KoTurn == 0 && !(u->m_StatusFlags & wld::btl::unit::STATUSFLAG_TURN) && u->m_Hp > 0 &&
               !(u->m_Attribute & wld::btl::unit::UNITATTR_KouraGuardEnable);
    };

    if (!(weapon->m_TargetFlags & data::WEAPON_TARGET_FLAG_SINGLE)) {
        WeaponTargetWork work;
        memset(&work, 0, sizeof(work));
        unit::BTLUNIT* sysUnit = FindSystemUnit();
        s32 attackUnitId = sysUnit->m_Id;
        u32 targetFlags = weapon->m_TargetFlags;
        u32 attackFlags = weapon->m_AttackFlags;
        s32 dir = static_cast<s8>(-g_BattleWork->m_Alliances[1].m_FaceDirection);
        work.m_Weapon = weapon;
        work.m_AttackUnitId = attackUnitId;
        work.m_TargetBelong = 1;
        work.m_TargetFlags = targetFlags;
        work.m_AttackFlags = attackFlags;
        work.m_Dir = dir;
        if (g_BattleWork->m_Units[static_cast<u32>(work.m_AttackUnitId)]->m_Token & unit::UNITTOKEN_CONFUSE_ACT) {
            u32 sides = work.m_TargetFlags & data::WEAPON_TARGET_FLAG_SIDE_MASK;
            if (sides == data::WEAPON_TARGET_FLAG_SIDE_OWN) {
                work.m_TargetFlags = (work.m_TargetFlags & ~data::WEAPON_TARGET_FLAG_SIDE_MASK) |
                                     data::WEAPON_TARGET_FLAG_SIDE_OTHER;
            } else if (sides == data::WEAPON_TARGET_FLAG_SIDE_OTHER) {
                work.m_TargetFlags = (work.m_TargetFlags & ~data::WEAPON_TARGET_FLAG_SIDE_MASK) |
                                     data::WEAPON_TARGET_FLAG_SIDE_OWN;
            }
        }
        SamplingEnemy(&work);
        if (work.m_TargetCount > 0) {
            s32 guarded = 0;
            for (; work.m_Current < work.m_TargetCount; work.m_Current++) {
                WeaponTarget& entry = work.m_Targets[work.m_Order[work.m_Current]];
                unit::BTLUNIT* curTarget = g_BattleWork->getUnit(entry.m_UnitId);
                unit::BTLUNIT* attacker = FindSystemUnit();
                s32 pre = BattlePreCheckDamage(attacker, curTarget, FindParts(entry.m_UnitId, entry.m_PartsId),
                                               weapon, BTL_CODE_FLAG_LASTATTACK);
                if (pre == BTL_CODE_PROPHECY_LUCKY) {
                    handleLuckyDodge(curTarget);
                } else if (pre == BTL_CODE_PROPHECY_HIT) {
                    if (canGuard(curTarget) && guarded <= 0) {
                        BattleActionCommandCheckDefence(g_BattleWork->m_AC, curTarget, weapon);
                        guarded = 1;
                    }
                    s32 dmg = BattleCheckDamage(FindSystemUnit(), curTarget,
                                                FindParts(entry.m_UnitId, entry.m_PartsId), weapon,
                                                BTL_CODE_FLAG_LASTATTACK);
                    if (dmg == BTL_CODE_HIT) {
                        triggerReactions(curTarget);
                    }
                } else if (pre == BTL_CODE_PROPHECY_DODGE) {
                    curTarget->m_DamagePattern = 0;
                    if (curTarget->m_DamageEvent.m_Func.getInt() != 0) {
                        unit::UnitWork func(curTarget->m_DamageEvent.m_Func);
                        curTarget->runDamageEvent(BTL_CODE_FLAG_LASTATTACK | BTL_CODE_AVOID_DODGE, func);
                    }
                }
            }
        }
    } else {
        u32 flags = ignoreGuard ? BTL_CODE_FLAG_LASTATTACK : 0;
        switch (preCheckCode) {
        case BTL_CODE_PROPHECY_LUCKY:
            handleLuckyDodge(target);
            break;
        case BTL_CODE_PROPHECY_HIT:
            if (kind != wld::btl::stage::BTLFALLOBJECT_KIND_COIN) {
                if (canGuard(target)) {
                    BattleActionCommandCheckDefence(g_BattleWork->m_AC, target, weapon);
                }
                s32 result = BattleCheckDamage(FindSystemUnit(), target, parts, weapon, flags);
                if (result == BTL_CODE_HIT && static_cast<u32>(target->m_KindId - UNITKIND_MARIO) < 3) {
                    if (kind == wld::btl::stage::BTLFALLOBJECT_KIND_WATER) {
                        // Water sets off no reaction; this loop does nothing with what it reads.
                        for (s32 i = 0; i < UNIT_MAX; i++) {
                            unit::BTLUNIT* enemy = g_BattleWork->getUnit(i);
                            if (enemy != nullptr && enemy->m_KindId == UNITKIND_ENEMY) {
                                s32 turn;
                                s32 power;
                                enemy->getStatus(wld::btl::STATUS_DEAD, &turn, &power);
                            }
                        }
                    } else {
                        triggerReactions(target);
                    }
                }
            }
            break;
        }
    }

    as::Context::current()->done();
}

/** The script a handle points at, or null once it is gone. */
// FAKE: FindContext, but the handle table's address is hidden from the optimiser, so that it is read before
// the loop.
static inline as::Context* FindRunningContext(const as::ContextHandle& handle) {
    auto* table = reinterpret_cast<as::HandleEntry*>(
        __builtin_annotation(reinterpret_cast<uintptr_t>(as::g_HandleTable), "fake"));
    if (handle.m_Index == as::HandlePtr::INVALID_INDEX) {
        return nullptr;
    }
    as::HandlePtr* ptr = table[handle.m_Index].ptr;
    if (ptr == nullptr) {
        return nullptr;
    }
    u64 serial = handle.m_Serial;
    return as::g_HandleTable[handle.m_Index].serial == serial ? static_cast<as::Context*>(ptr) : nullptr;
}

/** The function kept in a unit's work value, or 0 when it holds something else. */
// FAKE: UnitWork::getEventFunc with the string's tag hidden from the optimiser, so that it is set up before
// the pointer's.
static inline s64 GetReactionFunc(const unit::UnitWork& data) {
    s32 stringType = __builtin_annotation(unit::UNITWORK_STRING, "fake");
    if (data.m_Type == unit::UNITWORK_POINTER || data.m_Type == unit::UNITWORK_INT || data.m_Type == stringType) {
        return data.m_Value.i;
    }
    return 0;
}

/** A unit's work value as an integer, whatever it holds. */
// FAKE: UnitWork::getInt that writes the integer and float tags back from two hidden values, so that they are
// set up before the loop. The value does not change.
static inline s32 GetReactionInt(unit::UnitWork& data, s32 intType, s32 floatType) {
    switch (data.m_Type) {
    case unit::UNITWORK_STRING:
        return reinterpret_cast<s64>(data.m_Value.str);
    case unit::UNITWORK_POINTER:
        return reinterpret_cast<s64>(data.m_Value.pointer);
    case unit::UNITWORK_FLOAT:
        data.m_Type = floatType;
        return data.m_Value.f;
    case unit::UNITWORK_INT:
        data.m_Type = intType;
        return data.m_Value.i;
    default:
        return 0;
    }
}

/**
 * The falling statue's attack with weapon `name` (sampled over every target unless `single`), from the
 * system unit; misses play SE_BTL_CMN_Miss.
 */
static void _object_fall_attack_statue(const as::string& name, s32 unitId, bool single, bool ignoreGuard,
                                       s32 targetType) {
    (void)unitId;
    (void)ignoreGuard;
    (void)targetType;
    as::Context* context = as::Context::current();
    data::WEAPON* weapon = data::g_WeaponTable.Find(name.c_str());
    f32* posX;
    f32* stepX;
    if (!(weapon->m_TargetFlags & data::WEAPON_TARGET_FLAG_SINGLE)) {
        // FAKE: the work is cleared by a constructor.
        struct ZeroedWork : WeaponTargetWork {
            ZeroedWork() { std::memset(this, 0, sizeof(*this)); }
        };
        static ZeroedWork s_Work;
        posX = &context->m_NativeWork.refFloat();
        stepX = &context->m_NativeWork2.refFloat();
        if (as::Context::current()->isFirstCall()) {
            s32 attackUnitId = FindSystemUnit()->m_Id;
            if (single) {
                u32 targetFlags = weapon->m_TargetFlags;
                u32 attackFlags = weapon->m_AttackFlags;
                s32 dir = static_cast<s8>(-g_BattleWork->m_Alliances[unit::BTL_BELONG_MONSTER].m_FaceDirection);
                s_Work.m_Weapon = weapon;
                s_Work.m_AttackUnitId = attackUnitId;
                s_Work.m_TargetBelong = unit::BTL_BELONG_MONSTER;
                s_Work.m_TargetFlags = targetFlags;
                s_Work.m_AttackFlags = attackFlags;
                s_Work.m_Dir = dir;
                if (g_BattleWork->m_Units[static_cast<u32>(s_Work.m_AttackUnitId)]->m_Token & unit::UNITTOKEN_CONFUSE_ACT) {
                    u32 sides = s_Work.m_TargetFlags & data::WEAPON_TARGET_FLAG_SIDE_MASK;
                    if (sides == data::WEAPON_TARGET_FLAG_SIDE_OWN) {
                        s_Work.m_TargetFlags = (s_Work.m_TargetFlags & ~data::WEAPON_TARGET_FLAG_SIDE_MASK) |
                                               data::WEAPON_TARGET_FLAG_SIDE_OTHER;
                    } else if (sides == data::WEAPON_TARGET_FLAG_SIDE_OTHER) {
                        s_Work.m_TargetFlags = (s_Work.m_TargetFlags & ~data::WEAPON_TARGET_FLAG_SIDE_MASK) |
                                               data::WEAPON_TARGET_FLAG_SIDE_OWN;
                    }
                }
                SamplingEnemy(&s_Work);
                *posX = 200.0f;
                *stepX = -3.0f;
            } else {
                u32 targetFlags = weapon->m_TargetFlags;
                u32 attackFlags = weapon->m_AttackFlags;
                s32 dir = static_cast<s8>(-g_BattleWork->m_Alliances[unit::BTL_BELONG_PLAYER].m_FaceDirection);
                s_Work.m_Weapon = weapon;
                s_Work.m_AttackUnitId = attackUnitId;
                s_Work.m_TargetBelong = unit::BTL_BELONG_PLAYER;
                s_Work.m_TargetFlags = targetFlags;
                s_Work.m_AttackFlags = attackFlags;
                s_Work.m_Dir = dir;
                if (g_BattleWork->m_Units[static_cast<u32>(s_Work.m_AttackUnitId)]->m_Token & unit::UNITTOKEN_CONFUSE_ACT) {
                    u32 sides = s_Work.m_TargetFlags & data::WEAPON_TARGET_FLAG_SIDE_MASK;
                    if (sides == data::WEAPON_TARGET_FLAG_SIDE_OWN) {
                        s_Work.m_TargetFlags = (s_Work.m_TargetFlags & ~data::WEAPON_TARGET_FLAG_SIDE_MASK) |
                                               data::WEAPON_TARGET_FLAG_SIDE_OTHER;
                    } else if (sides == data::WEAPON_TARGET_FLAG_SIDE_OTHER) {
                        s_Work.m_TargetFlags = (s_Work.m_TargetFlags & ~data::WEAPON_TARGET_FLAG_SIDE_MASK) |
                                               data::WEAPON_TARGET_FLAG_SIDE_OWN;
                    }
                }
                SamplingEnemy(&s_Work);
                *posX = -400.0f;
                *stepX = 5.0f;
                WeaponTarget& target = s_Work.m_Targets[s_Work.m_Order[s_Work.m_Current]];
                unit::BTLUNIT* first = g_BattleWork->m_Units[static_cast<u32>(target.m_UnitId)];
                *posX = static_cast<f32>(first->m_Height) + *posX;
            }
        }
        if (s_Work.m_TargetCount <= 0) {
        end:
            as::Context::current()->done();
            return;
        }
        {
            f32 vx = *stepX * pouch::g_PouchData->fieldTimeStep;
            *posX += vx;
            if ((single && *posX < 0.0f) || (!single && *posX > 0.0f)) {
                goto end;
            }
            {
                bool done = false;
                s32 guarded = 0;
                for (s_Work.m_Current = 0; s_Work.m_Current < s_Work.m_TargetCount; s_Work.m_Current++) {
                    WeaponTarget& info = s_Work.m_Targets[s_Work.m_Order[s_Work.m_Current]];
                    if (info.m_UnitId < 0) {
                        continue;
                    }
                    unit::BTLUNIT* target = g_BattleWork->getUnit(info.m_UnitId);
                    if (target == nullptr) {
                        continue;
                    }
                    f32 targetX = target->m_Position.get_x();
                    bool inRange;
                    if (single) {
                        inRange = targetX <= *posX && targetX > *posX + vx;
                    } else {
                        targetX += 15.0f;
                        inRange = targetX >= *posX && targetX < *posX + vx;
                    }
                    if (!(done || inRange)) {
                        continue;
                    }
                    // The attacker first, then the part again from the entry's ids.
                    s32 pre = BattlePreCheckDamage(FindSystemUnit(), target, FindParts(info.m_UnitId, info.m_PartsId),
                                                   weapon, BTL_CODE_FLAG_LASTATTACK);
                    switch (pre) {
                    case BTL_CODE_PROPHECY_HIT: {
                        if (target->m_Belong == unit::BTL_BELONG_PLAYER &&
                            target->m_Kind != "UNITKIND_MARIO_KOURA" && target->canAct() && target->m_Hp > 0 &&
                            !(target->m_Attribute & unit::UNITATTR_KouraGuardEnable) && guarded <= 0) {
                            BattleActionCommandCheckDefence(g_BattleWork->m_AC, target, weapon);
                            guarded = 1;
                        }
                        s32 dmgResult = BattleCheckDamage(FindSystemUnit(), target,
                                                          FindParts(info.m_UnitId, info.m_PartsId), weapon,
                                                          BTL_CODE_FLAG_LASTATTACK);
                        if (dmgResult == BTL_CODE_HIT && static_cast<u32>(target->m_KindId - UNITKIND_MARIO) < 3) {
                            for (s32 i = 0; i < UNIT_MAX; i++) {
                                unit::BTLUNIT* enemy = g_BattleWork->m_Units[i];
                                if (enemy == nullptr || enemy->m_KindId != UNITKIND_ENEMY) {
                                    continue;
                                }
                                s32 power;
                                // A reaction that is already running is left alone.
                                {
                                    s32 turn;
                                    enemy->getStatus(wld::btl::STATUS_DEAD, &turn, &power);
                                    if (turn != 0) {
                                        continue;
                                    }
                                }
                                as::Context* attack = as::ContextHandle(FindContext(enemy->m_AttackEventContext)).get();
                                if (attack != nullptr && attack->m_State == as::Context::STATE_RUNNING) {
                                    continue;
                                }
                                as::Context* damage = as::ContextHandle(FindContext(enemy->m_DamageEventContext)).get();
                                if (damage != nullptr && damage->m_State == as::Context::STATE_RUNNING) {
                                    continue;
                                }
                                // FAKE: the annotations hide the tags, so that they are set up before the
                                // pointer's (see GetReactionInt).
                                s32 intType = __builtin_annotation(unit::UNITWORK_INT, "fake");
                                s32 floatType = __builtin_annotation(unit::UNITWORK_FLOAT, "fake");
                                unit::UnitWork data = unit::FindUnitData(enemy, BATTLEDATAINDEX_EVT_REACTION);
                                if (GetReactionInt(data, intType, floatType) == 0) {
                                    continue;
                                }
                                wld::res::ResHandle& script = enemy->m_ScriptRes;
                                s64 reaction = GetReactionFunc(data);
                                as::ContextHandle handle = unit::RunUnitEvent(script, enemy->m_UnitData->m_ScriptName, enemy->m_Id,
                                                                              "enemy_reaction_event",
                                                                              reinterpret_cast<const char*>(reaction), 0);
                                if (handle.get() != nullptr) {
                                    handle.get()->m_BattleUnitId = enemy->m_Id;
                                    enemy->m_AttackEventContext = handle;
                                }
                                g_BattleWork->m_BattleFlags |= BATTLEFLAG_REACTION_POSE_START;
                            }
                        }
                        break;
                    }
                    case BTL_CODE_PROPHECY_MISS: {
                        target->getBodyParts()->playSe("SE_BTL_CMN_Miss", 0.0f, 1.0f, 0.0f);
                        break;
                    }
                    case BTL_CODE_PROPHECY_TRANS: {
                        target->getBodyParts()->playSe("SE_BTL_CMN_Miss", 0.0f, 1.0f, 0.0f);
                        break;
                    }
                    case BTL_CODE_PROPHECY_LUCKY: {
                        math::Vec3 pos;
                        pos = target->m_Position;
                        pos.set_y(pos.get_y() + 40.0f);
                        if ((target->m_KindId & ~2) == UNITKIND_MARIO) {
                            // Higher when the other of the pair stands in front.
                            unit::BTLUNIT* other =
                                target->m_KindId == UNITKIND_PARTY ? g_BattleWork->getMario() : GetParty(g_BattleWork);
                            if (other != nullptr && pos.get_x() <= other->m_Position.get_x()) {
                                pos.set_y(pos.get_y() + 20.0f);
                            }
                        }
                        g_BattleWork->m_UIManager->getUI<wld::btl::ui::UIAC>()->showSuccess(
                            BTL_PRIZELV_LUCKY, pos.get_x(), pos.get_y(), pos.get_z());
                        target->m_DamagePattern = 0;
                        // Kept (possibly original): branch hint: the event is unlikely.
                        if (__builtin_expect(target->m_DamageEvent.m_Func.getInt() != 0, 0)) {
                            target->runDamageEvent(BTL_CODE_FLAG_LASTATTACK | BTL_CODE_AVOID_LUCKY,
                                                   unit::UnitWork(target->m_DamageEvent.m_Func));
                        }
                        break;
                    }
                    case BTL_CODE_PROPHECY_DODGE:
                        target->m_DamagePattern = 0;
                        // Kept (possibly original): branch hint: the event is unlikely.
                        if (__builtin_expect(target->m_DamageEvent.m_Func.getInt() != 0, 0)) {
                            target->runDamageEvent(BTL_CODE_FLAG_LASTATTACK | BTL_CODE_AVOID_DODGE,
                                                   unit::UnitWork(target->m_DamageEvent.m_Func));
                        }
                        break;
                    }
                    info.m_UnitId = -1;
                    if (target->m_KindId == UNITKIND_MARIO || target->m_KindId == UNITKIND_PARTY) {
                        done = true;
                        s_Work.m_Current = -1;
                    }
                }
                as::Context::running()->wait();
                return;
            }
        }
    } else {
        goto end;
    }
}

/**
 * The falling meteorite's attack with weapon `name` on every target of its side, from the system unit;
 * misses play SE_BTL_CMN_Miss.
 */
static void _object_fall_attack_meteo(const as::string& name, s32 unitId, bool ignoreGuard, s32 targetType) {
    (void)unitId;
    (void)ignoreGuard;
    (void)targetType;
    as::Context* context = as::Context::current();
    data::WEAPON* weapon = data::g_WeaponTable.Find(name.c_str());
    f32* posX;
    f32* stepX;
    if (!(weapon->m_TargetFlags & data::WEAPON_TARGET_FLAG_SINGLE)) {
        // FAKE: the work is cleared by a constructor.
        struct ZeroedWork : WeaponTargetWork {
            ZeroedWork() { std::memset(this, 0, sizeof(*this)); }
        };
        static ZeroedWork s_Work;
        posX = &context->m_NativeWork.refFloat();
        stepX = &context->m_NativeWork2.refFloat();
        if (as::Context::current()->isFirstCall()) {
            unit::BTLUNIT* mario = g_BattleWork->getMario();
            s32 attackUnitId = mario->m_Id;
            u32 targetFlags = weapon->m_TargetFlags;
            u32 attackFlags = weapon->m_AttackFlags;
            s32 dir = static_cast<s8>(-g_BattleWork->m_Alliances[unit::BTL_BELONG_PLAYER].m_FaceDirection);
            s_Work.m_Weapon = weapon;
            s_Work.m_AttackUnitId = attackUnitId;
            s_Work.m_TargetBelong = unit::BTL_BELONG_PLAYER;
            s_Work.m_TargetFlags = targetFlags;
            s_Work.m_AttackFlags = attackFlags;
            s_Work.m_Dir = dir;
            if (g_BattleWork->m_Units[static_cast<u32>(s_Work.m_AttackUnitId)]->m_Token & unit::UNITTOKEN_CONFUSE_ACT) {
                u32 sides = s_Work.m_TargetFlags & data::WEAPON_TARGET_FLAG_SIDE_MASK;
                if (sides == data::WEAPON_TARGET_FLAG_SIDE_OWN) {
                    s_Work.m_TargetFlags = (s_Work.m_TargetFlags & ~data::WEAPON_TARGET_FLAG_SIDE_MASK) |
                                           data::WEAPON_TARGET_FLAG_SIDE_OTHER;
                } else if (sides == data::WEAPON_TARGET_FLAG_SIDE_OTHER) {
                    s_Work.m_TargetFlags = (s_Work.m_TargetFlags & ~data::WEAPON_TARGET_FLAG_SIDE_MASK) |
                                           data::WEAPON_TARGET_FLAG_SIDE_OWN;
                }
            }
            SamplingEnemy(&s_Work);
            *posX = 200.0f;
            *stepX = -13.5f;
        }
        if (s_Work.m_TargetCount <= 0) {
        end:
            as::Context::current()->done();
            return;
        }
        {
            *posX += *stepX;
            if (*posX < -200.0f) {
                goto end;
            }
            {
                bool done = false;
                s32 guarded = 0;
                for (s_Work.m_Current = 0; s_Work.m_Current < s_Work.m_TargetCount; s_Work.m_Current++) {
                    WeaponTarget& info = s_Work.m_Targets[s_Work.m_Order[s_Work.m_Current]];
                    if (info.m_UnitId < 0) {
                        continue;
                    }
                    unit::BTLUNIT* target = g_BattleWork->getUnit(info.m_UnitId);
                    if (target == nullptr) {
                        continue;
                    }
                    unit::UNITPARTS* body = target->findBodyParts();
                    s32 dir = g_BattleWork->m_Alliances[target->m_Belong].m_FaceDirection;
                    f32 targetX = (body->m_Attribute & unit::PARTSATTR_Independence)
                                      ? body->m_Position.get_x()
                                      : body->m_Unit->m_Position.get_x() +
                                            body->m_OffsetPos.get_x() * static_cast<f32>(body->m_Unit->m_FaceDirection);
                    targetX += body->m_HitBaseOffset.get_x() * target->m_StatusMg * static_cast<f32>(dir);
                    targetX += target->m_StatusMg * body->m_HitOffset.get_x() * static_cast<f32>(dir);
                    targetX -= 15.0f;
                    bool inRange = false;
                    if (targetX <= *posX && targetX > *posX + *stepX) {
                        inRange = true;
                    }
                    // Once Mario or his partner is hit, the other one is too.
                    if (!(done && (target->m_KindId == UNITKIND_MARIO || target->m_KindId == UNITKIND_PARTY)) &&
                        !inRange) {
                        continue;
                    }
                    // The attacker first, then the part again from the entry's ids.
                    s32 pre = BattlePreCheckDamage(FindSystemUnit(), target, FindParts(info.m_UnitId, info.m_PartsId),
                                                   weapon, BTL_CODE_FLAG_LASTATTACK);
                    switch (pre) {
                    case BTL_CODE_PROPHECY_HIT: {
                        if (target->m_Belong == unit::BTL_BELONG_PLAYER &&
                            target->m_Kind != "UNITKIND_MARIO_KOURA" && target->canAct() && target->m_Hp > 0 &&
                            !(target->m_Attribute & unit::UNITATTR_KouraGuardEnable) && guarded <= 0) {
                            BattleActionCommandCheckDefence(g_BattleWork->m_AC, target, weapon);
                            guarded = 1;
                        }
                        s32 dmgResult = BattleCheckDamage(FindSystemUnit(), target,
                                                          FindParts(info.m_UnitId, info.m_PartsId), weapon,
                                                          BTL_CODE_FLAG_LASTATTACK);
                        if (dmgResult == BTL_CODE_HIT && static_cast<u32>(target->m_KindId - UNITKIND_MARIO) < 3) {
                            for (s32 i = 0; i < UNIT_MAX; i++) {
                                unit::BTLUNIT* enemy = g_BattleWork->m_Units[i];
                                if (enemy == nullptr || enemy->m_KindId != UNITKIND_ENEMY) {
                                    continue;
                                }
                                s32 power;
                                // A reaction that is already running is left alone.
                                {
                                    s32 turn;
                                    enemy->getStatus(wld::btl::STATUS_DEAD, &turn, &power);
                                    if (turn != 0) {
                                        continue;
                                    }
                                }
                                as::Context* attack = as::ContextHandle(FindRunningContext(enemy->m_AttackEventContext)).get();
                                if (attack != nullptr && attack->m_State == as::Context::STATE_RUNNING) {
                                    continue;
                                }
                                as::Context* damage = as::ContextHandle(FindRunningContext(enemy->m_DamageEventContext)).get();
                                if (damage != nullptr && damage->m_State == as::Context::STATE_RUNNING) {
                                    continue;
                                }
                                unit::UnitWork data = unit::FindUnitData(enemy, BATTLEDATAINDEX_EVT_REACTION);
                                if (data.getInt() == 0) {
                                    continue;
                                }
                                wld::res::ResHandle& script = enemy->m_ScriptRes;
                                s64 reaction = GetReactionFunc(data);
                                as::ContextHandle handle = unit::RunUnitEvent(script, enemy->m_UnitData->m_ScriptName, enemy->m_Id,
                                                                              "enemy_reaction_event",
                                                                              reinterpret_cast<const char*>(reaction), 0);
                                if (handle.get() != nullptr) {
                                    handle.get()->m_BattleUnitId = enemy->m_Id;
                                    enemy->m_AttackEventContext = handle;
                                }
                                g_BattleWork->m_BattleFlags |= BATTLEFLAG_REACTION_POSE_START;
                            }
                        }
                        break;
                    }
                    case BTL_CODE_PROPHECY_MISS: {
                        target->getBodyParts()->playSe("SE_BTL_CMN_Miss", 0.0f, 1.0f, 0.0f);
                        break;
                    }
                    case BTL_CODE_PROPHECY_TRANS: {
                        target->getBodyParts()->playSe("SE_BTL_CMN_Miss", 0.0f, 1.0f, 0.0f);
                        break;
                    }
                    case BTL_CODE_PROPHECY_LUCKY: {
                        math::Vec3 pos;
                        pos = target->m_Position;
                        pos.set_y(pos.get_y() + 40.0f);
                        if ((target->m_KindId & ~2) == UNITKIND_MARIO) {
                            // Higher when the other of the pair stands in front.
                            unit::BTLUNIT* other =
                                target->m_KindId == UNITKIND_PARTY ? g_BattleWork->getMario() : g_BattleWork->getParty();
                            if (other != nullptr && pos.get_x() <= other->m_Position.get_x()) {
                                pos.set_y(pos.get_y() + 20.0f);
                            }
                        }
                        g_BattleWork->m_UIManager->getUI<wld::btl::ui::UIAC>()->showSuccess(
                            BTL_PRIZELV_LUCKY, pos.get_x(), pos.get_y(), pos.get_z());
                        target->m_DamagePattern = 0;
                        if (target->m_DamageEvent.m_Func.getInt() != 0) {
                            target->runDamageEvent(BTL_CODE_FLAG_LASTATTACK | BTL_CODE_AVOID_LUCKY,
                                                   unit::UnitWork(target->m_DamageEvent.m_Func));
                        }
                        break;
                    }
                    case BTL_CODE_PROPHECY_DODGE:
                        target->m_DamagePattern = 0;
                        if (target->m_DamageEvent.m_Func.getInt() != 0) {
                            target->runDamageEvent(BTL_CODE_FLAG_LASTATTACK | BTL_CODE_AVOID_DODGE,
                                                   unit::UnitWork(target->m_DamageEvent.m_Func));
                        }
                        break;
                    }
                    info.m_UnitId = -1;
                    if (target->m_KindId == UNITKIND_MARIO || target->m_KindId == UNITKIND_PARTY) {
                        done = true;
                        s_Work.m_Current = -1;
                    }
                }
                as::Context::running()->wait();
                return;
            }
        }
    } else {
        goto end;
    }
}

static as::RegisterNamespace s_Namespace("btl::stage");
static as::RegisterGlobalProperty s_BATSTAGE_SYSLIGHT_TYPE_DEFAULT("btl::stage", "as_s32 BATSTAGE_SYSLIGHT_TYPE_DEFAULT", &wld::btl::stage::BATSTAGE_SYSLIGHT_TYPE_DEFAULT);
static as::RegisterGlobalProperty s_BATSTAGE_SYSLIGHT_TYPE_SINGLE_SPOT("btl::stage", "as_s32 BATSTAGE_SYSLIGHT_TYPE_SINGLE_SPOT", &wld::btl::stage::BATSTAGE_SYSLIGHT_TYPE_SINGLE_SPOT);
static as::RegisterGlobalProperty s_BTLOBJ_TYPE_GRASS("btl::stage", "const as_s32 BTLOBJ_TYPE_GRASS", &wld::btl::stage::BTLOBJ_TYPE_GRASS);
static as::RegisterGlobalProperty s_BTLOBJ_TYPE_NOZZLE("btl::stage", "const as_s32 BTLOBJ_TYPE_NOZZLE", &wld::btl::stage::BTLOBJ_TYPE_NOZZLE);
static as::RegisterGlobalProperty s_BTLOBJ_TYPE_WALL("btl::stage", "const as_s32 BTLOBJ_TYPE_WALL", &wld::btl::stage::BTLOBJ_TYPE_WALL);
static as::RegisterGlobalProperty s_BTLOBJ_TYPE_IRON_FRAME("btl::stage", "const as_s32 BTLOBJ_TYPE_IRON_FRAME", &wld::btl::stage::BTLOBJ_TYPE_IRON_FRAME);
static as::RegisterGlobalProperty s_BTLOBJ_TYPE_SPOT_LIGHT("btl::stage", "const as_s32 BTLOBJ_TYPE_SPOT_LIGHT", &wld::btl::stage::BTLOBJ_TYPE_SPOT_LIGHT);
static as::RegisterGlobalProperty s_BTLOBJ_TYPE_SEAT("btl::stage", "const as_s32 BTLOBJ_TYPE_SEAT", &wld::btl::stage::BTLOBJ_TYPE_SEAT);
static as::RegisterGlobalProperty s_BTLOBJ_TYPE_CURTAIN("btl::stage", "const as_s32 BTLOBJ_TYPE_CURTAIN", &wld::btl::stage::BTLOBJ_TYPE_CURTAIN);
static as::RegisterGlobalProperty s_BTLOBJ_TYPE_SPEAKER("btl::stage", "const as_s32 BTLOBJ_TYPE_SPEAKER", &wld::btl::stage::BTLOBJ_TYPE_SPEAKER);
static as::RegisterGlobalProperty s_BTLOBJ_TYPE_FLOOR("btl::stage", "const as_s32 BTLOBJ_TYPE_FLOOR", &wld::btl::stage::BTLOBJ_TYPE_FLOOR);
static as::RegisterGlobalProperty s_BTLOBJ_TYPE_LIGHTING("btl::stage", "const as_s32 BTLOBJ_TYPE_LIGHTING", &wld::btl::stage::BTLOBJ_TYPE_LIGHTING);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_A1("btl::stage", "as_s32 BTLBGSETBELONG_A1", &wld::btl::stage::BTLBGSETBELONG_A1);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_A1P("btl::stage", "as_s32 BTLBGSETBELONG_A1P", &wld::btl::stage::BTLBGSETBELONG_A1P);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_A1E("btl::stage", "as_s32 BTLBGSETBELONG_A1E", &wld::btl::stage::BTLBGSETBELONG_A1E);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_A1PE("btl::stage", "as_s32 BTLBGSETBELONG_A1PE", &wld::btl::stage::BTLBGSETBELONG_A1PE);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_A2("btl::stage", "as_s32 BTLBGSETBELONG_A2", &wld::btl::stage::BTLBGSETBELONG_A2);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_A2P("btl::stage", "as_s32 BTLBGSETBELONG_A2P", &wld::btl::stage::BTLBGSETBELONG_A2P);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_A2E("btl::stage", "as_s32 BTLBGSETBELONG_A2E", &wld::btl::stage::BTLBGSETBELONG_A2E);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_A2PE("btl::stage", "as_s32 BTLBGSETBELONG_A2PE", &wld::btl::stage::BTLBGSETBELONG_A2PE);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_A2R("btl::stage", "as_s32 BTLBGSETBELONG_A2R", &wld::btl::stage::BTLBGSETBELONG_A2R);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_A2RP("btl::stage", "as_s32 BTLBGSETBELONG_A2RP", &wld::btl::stage::BTLBGSETBELONG_A2RP);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_A2RE("btl::stage", "as_s32 BTLBGSETBELONG_A2RE", &wld::btl::stage::BTLBGSETBELONG_A2RE);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_A2RPE("btl::stage", "as_s32 BTLBGSETBELONG_A2RPE", &wld::btl::stage::BTLBGSETBELONG_A2RPE);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_B("btl::stage", "as_s32 BTLBGSETBELONG_B", &wld::btl::stage::BTLBGSETBELONG_B);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_BP("btl::stage", "as_s32 BTLBGSETBELONG_BP", &wld::btl::stage::BTLBGSETBELONG_BP);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_BE("btl::stage", "as_s32 BTLBGSETBELONG_BE", &wld::btl::stage::BTLBGSETBELONG_BE);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_BPE("btl::stage", "as_s32 BTLBGSETBELONG_BPE", &wld::btl::stage::BTLBGSETBELONG_BPE);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_C("btl::stage", "as_s32 BTLBGSETBELONG_C", &wld::btl::stage::BTLBGSETBELONG_C);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_NOZZLE("btl::stage", "as_s32 BTLBGSETBELONG_NOZZLE", &wld::btl::stage::BTLBGSETBELONG_NOZZLE);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_IRON_FRAME("btl::stage", "as_s32 BTLBGSETBELONG_IRON_FRAME", &wld::btl::stage::BTLBGSETBELONG_IRON_FRAME);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_SPOT_LIGHT("btl::stage", "as_s32 BTLBGSETBELONG_SPOT_LIGHT", &wld::btl::stage::BTLBGSETBELONG_SPOT_LIGHT);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_CURTAIN("btl::stage", "as_s32 BTLBGSETBELONG_CURTAIN", &wld::btl::stage::BTLBGSETBELONG_CURTAIN);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_SEAT("btl::stage", "as_s32 BTLBGSETBELONG_SEAT", &wld::btl::stage::BTLBGSETBELONG_SEAT);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_SPEAKER("btl::stage", "as_s32 BTLBGSETBELONG_SPEAKER", &wld::btl::stage::BTLBGSETBELONG_SPEAKER);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_FLOOR("btl::stage", "as_s32 BTLBGSETBELONG_FLOOR", &wld::btl::stage::BTLBGSETBELONG_FLOOR);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_LIGHTING("btl::stage", "as_s32 BTLBGSETBELONG_LIGHTING", &wld::btl::stage::BTLBGSETBELONG_LIGHTING);
static as::RegisterGlobalProperty s_BTLBGSETBELONG_NONE("btl::stage", "as_s32 BTLBGSETBELONG_NONE", &wld::btl::stage::BTLBGSETBELONG_NONE);
static as::RegisterGlobalProperty s_NOZZLE_TARGET_P("btl::stage", "const as_s32 NOZZLE_TARGET_P", &wld::btl::stage::NOZZLE_TARGET_P);
static as::RegisterGlobalProperty s_NOZZLE_TARGET_E("btl::stage", "const as_s32 NOZZLE_TARGET_E", &wld::btl::stage::NOZZLE_TARGET_E);
static as::RegisterGlobalProperty s_NOZZLE_TARGET_PE("btl::stage", "const as_s32 NOZZLE_TARGET_PE", &wld::btl::stage::NOZZLE_TARGET_PE);
static as::RegisterGlobalProperty s_NOZZLE_DIR_TOP("btl::stage", "const as_s32 NOZZLE_DIR_TOP", &wld::btl::stage::NOZZLE_DIR_TOP);
static as::RegisterGlobalProperty s_NOZZLE_DIR_SIDE("btl::stage", "const as_s32 NOZZLE_DIR_SIDE", &wld::btl::stage::NOZZLE_DIR_SIDE);
static as::RegisterGlobalProperty s_NOZZLE_NO_LEFT("btl::stage", "const as_s32 NOZZLE_NO_LEFT", &wld::btl::stage::NOZZLE_NO_LEFT);
static as::RegisterGlobalProperty s_NOZZLE_NO_RIGHT("btl::stage", "const as_s32 NOZZLE_NO_RIGHT", &wld::btl::stage::NOZZLE_NO_RIGHT);
static as::RegisterGlobalProperty s_NOZZLE_NO_MAX("btl::stage", "const as_s32 NOZZLE_NO_MAX", &wld::btl::stage::NOZZLE_NO_MAX);
static as::RegisterGlobalProperty s_NOZZLE_TYPE_NORMAL("btl::stage", "const as_s32 NOZZLE_TYPE_NORMAL", &wld::btl::stage::NOZZLE_TYPE_NORMAL);
static as::RegisterGlobalProperty s_NOZZLE_TYPE_EXPLOSION("btl::stage", "const as_s32 NOZZLE_TYPE_EXPLOSION", &wld::btl::stage::NOZZLE_TYPE_EXPLOSION);
static as::RegisterGlobalProperty s_NOZZLE_TYPE_FIRE("btl::stage", "const as_s32 NOZZLE_TYPE_FIRE", &wld::btl::stage::NOZZLE_TYPE_FIRE);
static as::RegisterGlobalProperty s_NOZZLE_TYPE_MIST_P("btl::stage", "const as_s32 NOZZLE_TYPE_MIST_P", &wld::btl::stage::NOZZLE_TYPE_MIST_P);
static as::RegisterGlobalProperty s_NOZZLE_TYPE_MIST_E("btl::stage", "const as_s32 NOZZLE_TYPE_MIST_E", &wld::btl::stage::NOZZLE_TYPE_MIST_E);
static as::RegisterGlobalProperty s_NOZZLE_TYPE_MIST_PE("btl::stage", "const as_s32 NOZZLE_TYPE_MIST_PE", &wld::btl::stage::NOZZLE_TYPE_MIST_PE);
static as::RegisterGlobalProperty s_BTLFALLOBJECT_KIND_TARAI("btl::stage", "const as_s32 BTLFALLOBJECT_KIND_TARAI", &wld::btl::stage::BTLFALLOBJECT_KIND_TARAI);
static as::RegisterGlobalProperty s_BTLFALLOBJECT_KIND_BUCKET("btl::stage", "const as_s32 BTLFALLOBJECT_KIND_BUCKET", &wld::btl::stage::BTLFALLOBJECT_KIND_BUCKET);
static as::RegisterGlobalProperty s_BTLFALLOBJECT_KIND_SMALL_CATERPILLAR("btl::stage", "const as_s32 BTLFALLOBJECT_KIND_SMALL_CATERPILLAR", &wld::btl::stage::BTLFALLOBJECT_KIND_SMALL_CATERPILLAR);
static as::RegisterGlobalProperty s_BTLFALLOBJECT_KIND_BIG_CATERPILLAR("btl::stage", "const as_s32 BTLFALLOBJECT_KIND_BIG_CATERPILLAR", &wld::btl::stage::BTLFALLOBJECT_KIND_BIG_CATERPILLAR);
static as::RegisterGlobalProperty s_BTLFALLOBJECT_KIND_FORK("btl::stage", "const as_s32 BTLFALLOBJECT_KIND_FORK", &wld::btl::stage::BTLFALLOBJECT_KIND_FORK);
static as::RegisterGlobalProperty s_BTLFALLOBJECT_KIND_WATER("btl::stage", "const as_s32 BTLFALLOBJECT_KIND_WATER", &wld::btl::stage::BTLFALLOBJECT_KIND_WATER);
static as::RegisterGlobalProperty s_BTLFALLOBJECT_KIND_STATUE("btl::stage", "const as_s32 BTLFALLOBJECT_KIND_STATUE", &wld::btl::stage::BTLFALLOBJECT_KIND_STATUE);
static as::RegisterGlobalProperty s_BTLFALLOBJECT_KIND_METEORITE("btl::stage", "const as_s32 BTLFALLOBJECT_KIND_METEORITE", &wld::btl::stage::BTLFALLOBJECT_KIND_METEORITE);
static as::RegisterGlobalProperty s_BTLFALLOBJECT_KIND_SPOTLIGHT("btl::stage", "const as_s32 BTLFALLOBJECT_KIND_SPOTLIGHT", &wld::btl::stage::BTLFALLOBJECT_KIND_SPOTLIGHT);
static as::RegisterGlobalProperty s_BTLFALLOBJECT_KIND_COIN("btl::stage", "const as_s32 BTLFALLOBJECT_KIND_COIN", &wld::btl::stage::BTLFALLOBJECT_KIND_COIN);
static as::RegisterGlobalProperty s_BTLFALLOBJ_TARGETTYPE_PLAYER("btl::stage", "const as_s32 BTLFALLOBJ_TARGETTYPE_PLAYER", &wld::btl::stage::BTLFALLOBJ_TARGETTYPE_PLAYER);
static as::RegisterGlobalProperty s_BTLFALLOBJ_TARGETTYPE_ENEMY("btl::stage", "const as_s32 BTLFALLOBJ_TARGETTYPE_ENEMY", &wld::btl::stage::BTLFALLOBJ_TARGETTYPE_ENEMY);
static as::RegisterGlobalProperty s_BTLFALLOBJ_TARGETTYPE_AUDIENCE("btl::stage", "const as_s32 BTLFALLOBJ_TARGETTYPE_AUDIENCE", &wld::btl::stage::BTLFALLOBJ_TARGETTYPE_AUDIENCE);
static as::RegisterGlobalProperty s_BTLOBJECT_MAX("btl::stage", "as_s32 BTLOBJECT_MAX", &wld::btl::stage::BTLOBJECT_MAX);
static as::RegisterGlobalFunction s_GetFloorPosition("btl::stage", asFUNCTION(GetFloorPosition), "void GetFloorPosition(as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_GetFloorHeight("btl::stage", asFUNCTION(GetFloorHeight), "as_f32 GetFloorHeight(as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetWidth("btl::stage", asFUNCTION(GetWidth), "as_f32 GetWidth()");
static as::RegisterGlobalFunction s_GetHeight("btl::stage", asFUNCTION(GetHeight), "as_f32 GetHeight()");
static as::RegisterGlobalFunction s_GetDepth("btl::stage", asFUNCTION(GetDepth), "as_f32 GetDepth()");
static as::RegisterGlobalFunction s_GetAudienceAreaWidth("btl::stage", asFUNCTION(GetAudienceAreaWidth), "as_f32 GetAudienceAreaWidth()");
static as::RegisterGlobalFunction s_GetAudienceAreaHeight("btl::stage", asFUNCTION(GetAudienceAreaHeight), "as_f32 GetAudienceAreaHeight()");
static as::RegisterGlobalFunction s_GetAudienceAreaDepth("btl::stage", asFUNCTION(GetAudienceAreaDepth), "as_f32 GetAudienceAreaDepth()");
static as::RegisterGlobalFunction s__set_mobj_shake_wait("btl::stage", asFUNCTION(_set_mobj_shake_wait), "void _set_mobj_shake_wait()");
static as::RegisterGlobalFunction s__bgset_audience_bgset_access("btl::stage", asFUNCTION(_bgset_audience_bgset_access), "void _bgset_audience_bgset_access()");
static as::RegisterGlobalFunction s__get_bgset_attack_data("btl::stage", asFUNCTION(_get_bgset_attack_data), "string _get_bgset_attack_data(as_s32 belong)");
static as::RegisterGlobalFunction s__mobj_destroy("btl::stage", asFUNCTION(_mobj_destroy), "void _mobj_destroy(as_s32 belong)");
static as::RegisterGlobalFunction s__nozzle_work_get_weapon_address("btl::stage", asFUNCTION(_nozzle_work_get_weapon_address), "string _nozzle_work_get_weapon_address(as_s32 index)");
static as::RegisterGlobalFunction s__nozzle_work_attack_set("btl::stage", asFUNCTION(_nozzle_work_attack_set), "void _nozzle_work_attack_set()");
static as::RegisterGlobalFunction s__nozzle_work_wait("btl::stage", asFUNCTION(_nozzle_work_wait), "void _nozzle_work_wait(bool b_work)");
static as::RegisterGlobalFunction s_GetNozzleNo("btl::stage", asFUNCTION(GetNozzleNo), "as_s32 GetNozzleNo()");
static as::RegisterGlobalFunction s_GetNozzleDir("btl::stage", asFUNCTION(GetNozzleDir), "as_s32 GetNozzleDir(as_s32 no)");
static as::RegisterGlobalFunction s_SetNozzleDir("btl::stage", asFUNCTION(SetNozzleDir), "void SetNozzleDir(as_s32 no, as_s32 dir)");
static as::RegisterGlobalFunction s_ClearNozzleTurnEvent("btl::stage", asFUNCTION(ClearNozzleTurnEvent), "void ClearNozzleTurnEvent(as_s32 no)");
static as::RegisterGlobalFunction s_GetNozzleType("btl::stage", asFUNCTION(GetNozzleType), "as_s32 GetNozzleType()");
static as::RegisterGlobalFunction s_NozzleDoneCountUp("btl::stage", asFUNCTION(NozzleDoneCountUp), "void NozzleDoneCountUp()");
static as::RegisterGlobalFunction s__nozzle_turn_wait("btl::stage", asFUNCTION(_nozzle_turn_wait), "void _nozzle_turn_wait()");
static as::RegisterGlobalFunction s__fall_frame_wait("btl::stage", asFUNCTION(_fall_frame_wait), "void _fall_frame_wait()");
static as::RegisterGlobalFunction s__fall_frame_wait_unit_ready("btl::stage", asFUNCTION(_fall_frame_wait_unit_ready), "void _fall_frame_wait_unit_ready()");
static as::RegisterGlobalFunction s__fall_frame_get_weapon("btl::stage", asFUNCTION(_fall_frame_get_weapon), "string _fall_frame_get_weapon()");
static as::RegisterGlobalFunction s__fall_frame_clear("btl::stage", asFUNCTION(_fall_frame_clear), "void _fall_frame_clear()");
static as::RegisterGlobalFunction s_GetFogType("btl::stage", asFUNCTION(GetFogType), "as_s32 GetFogType()");
static as::RegisterGlobalFunction s_GetFogTurnCountP("btl::stage", asFUNCTION(GetFogTurnCountP), "as_s32 GetFogTurnCountP()");
static as::RegisterGlobalFunction s_GetFogTurnCountE("btl::stage", asFUNCTION(GetFogTurnCountE), "as_s32 GetFogTurnCountE()");
static as::RegisterGlobalFunction s_SetFogTurnCountP("btl::stage", asFUNCTION(SetFogTurnCountP), "void SetFogTurnCountP(as_s32 turn)");
static as::RegisterGlobalFunction s_SetFogTurnCountE("btl::stage", asFUNCTION(SetFogTurnCountE), "void SetFogTurnCountE(as_s32 turn)");
static as::RegisterGlobalFunction s__fog_work_get_weapon_address("btl::stage", asFUNCTION(_fog_work_get_weapon_address), "string _fog_work_get_weapon_address()");
static as::RegisterGlobalFunction s__fog_work_attack_set("btl::stage", asFUNCTION(_fog_work_attack_set), "void _fog_work_attack_set()");
static as::RegisterGlobalFunction s__fog_work_wait("btl::stage", asFUNCTION(_fog_work_wait), "void _fog_work_wait()");
static as::RegisterGlobalFunction s__object_fall_wait("btl::stage", asFUNCTION(_object_fall_wait), "void _object_fall_wait()");
static as::RegisterGlobalFunction s__object_fall_lots_type("btl::stage", asFUNCTION(_object_fall_lots_type), "as_s32 _object_fall_lots_type()");
static as::RegisterGlobalFunction s__object_fall_choice_targe("btl::stage", asFUNCTION(_object_fall_choice_targe), "bool _object_fall_choice_targe(as_s32 type, as_s32& targetType, as_s32& targetPartsId, as_s32& targetId)");
static as::RegisterGlobalFunction s__object_fall_check_easy("btl::stage", asFUNCTION(_object_fall_check_easy), "as_s32 _object_fall_check_easy(as_s32 type, as_s32 targetType, as_s32& targetId)");
static as::RegisterGlobalFunction s__object_fall_count("btl::stage", asFUNCTION(_object_fall_count), "void _object_fall_count(int targetType)");
static as::RegisterGlobalFunction s__object_fall_get_weapon("btl::stage", asFUNCTION(_object_fall_get_weapon), "string _object_fall_get_weapon(as_s32 index)");
static as::RegisterGlobalFunction s__object_fall_setup_weapon("btl::stage", asFUNCTION(_object_fall_setup_weapon), "bool _object_fall_setup_weapon(const string& weapon, as_s32 type, as_s32 targetType, as_s32& targetId, as_s32& targetPartsId)");
static as::RegisterGlobalFunction s__object_fall_precheck("btl::stage", asFUNCTION(_object_fall_precheck), "as_s32 _object_fall_precheck(const string& weapon, as_s32 targetType, bool lastAttack, bool forceHit, as_s32 targetId, as_s32 targetPartsId)");
static as::RegisterGlobalFunction s__object_fall_attack("btl::stage", asFUNCTION(_object_fall_attack), "void _object_fall_attack(const string& weapon, as_s32 type, as_s32 targetId, as_s32 targetPartsId, bool lastAttack, as_s32 preCheckCode)");
static as::RegisterGlobalFunction s__object_fall_attack_statue("btl::stage", asFUNCTION(_object_fall_attack_statue), "void _object_fall_attack_statue(const string& weapon, as_s32 type, bool is_enemy, bool lastAttack, as_s32 preCheckCode)");
static as::RegisterGlobalFunction s__object_fall_attack_meteo("btl::stage", asFUNCTION(_object_fall_attack_meteo), "void _object_fall_attack_meteo(const string& weapon, as_s32 type, bool lastAttack, as_s32 preCheckCode)");
static as::RegisterGlobalFunction s__object_fall_tub_undefault("btl::stage", asFUNCTION(_object_fall_tub_undefault), "bool _object_fall_tub_undefault()");
static as::RegisterGlobalFunction s_DispellFog("btl::stage", asFUNCTION(DispellFog), "void DispellFog()");
static as::RegisterGlobalFunction s_DispellFogFromBomb("btl::stage", asFUNCTIONPR(DispellFogFromBomb, (const math::Vec3&), void), "void DispellFogFromBomb(const math::Vec3& pos)");
static as::RegisterGlobalFunction s_DispellFogFromBomb2("btl::stage", asFUNCTIONPR(DispellFogFromBomb, (f32, f32, f32), void), "void DispellFogFromBomb(as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_CheckObject("btl::stage", asFUNCTIONPR(CheckObject, (s32), bool), "bool CheckObject(as_s32 index)");
static as::RegisterGlobalFunction s_CheckObject2("btl::stage", asFUNCTIONPR(CheckObject, (const as::string&), bool), "bool CheckObject(const string& name)");
static as::RegisterGlobalFunction s_CheckSameBelong("btl::stage", asFUNCTION(CheckSameBelong), "bool CheckSameBelong(as_s32 index, as_s32 belong)");
static as::RegisterGlobalFunction s_GetObjectID("btl::stage", asFUNCTION(GetObjectID), "int GetObjectID(as_s32 index)");
static as::RegisterGlobalFunction s_GetObjectIndex("btl::stage", asFUNCTION(GetObjectIndex), "int GetObjectIndex(const string& name)");
static as::RegisterGlobalFunction s_GetObjectBelong("btl::stage", asFUNCTION(GetObjectBelong), "int GetObjectBelong(as_s32 index)");
static as::RegisterGlobalFunction s_GetObjectOffsetPosition("btl::stage", asFUNCTIONPR(GetObjectOffsetPosition, (s32), math::Vec3), "math::Vec3 GetObjectOffsetPosition(as_s32 index)");
static as::RegisterGlobalFunction s_GetObjectOffsetPosition2("btl::stage", asFUNCTIONPR(GetObjectOffsetPosition, (s32, f32&, f32&, f32&), void), "void GetObjectOffsetPosition(as_s32 index, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetObjectOffsetPosition("btl::stage", asFUNCTIONPR(SetObjectOffsetPosition, (s32, const math::Vec3&), void), "void SetObjectOffsetPosition(as_s32 index, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_SetObjectOffsetPosition2("btl::stage", asFUNCTIONPR(SetObjectOffsetPosition, (s32, f32, f32, f32), void), "void SetObjectOffsetPosition(as_s32 index, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetObjectPosition("btl::stage", asFUNCTIONPR(GetObjectPosition, (s32), math::Vec3), "math::Vec3 GetObjectPosition(as_s32 index)");
static as::RegisterGlobalFunction s_GetObjectPosition2("btl::stage", asFUNCTIONPR(GetObjectPosition, (s32, f32&, f32&, f32&), void), "void GetObjectPosition(as_s32 index, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetObjectPosition("btl::stage", asFUNCTIONPR(SetObjectPosition, (s32, const math::Vec3&), void), "void SetObjectPosition(as_s32 index, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_SetObjectPosition2("btl::stage", asFUNCTIONPR(SetObjectPosition, (s32, f32, f32, f32), void), "void SetObjectPosition(as_s32 index, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetObjectScale("btl::stage", asFUNCTIONPR(GetObjectScale, (s32), math::Vec3), "math::Vec3 GetObjectScale(as_s32 index)");
static as::RegisterGlobalFunction s_GetObjectScale2("btl::stage", asFUNCTIONPR(GetObjectScale, (s32, f32&, f32&, f32&), void), "void GetObjectScale(as_s32 index, as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetObjectScale("btl::stage", asFUNCTIONPR(SetObjectScale, (s32, const math::Vec3&), void), "void SetObjectScale(as_s32 index, const math::Vec3& scale)");
static as::RegisterGlobalFunction s_SetObjectScale2("btl::stage", asFUNCTIONPR(SetObjectScale, (s32, f32, f32, f32), void), "void SetObjectScale(as_s32 index, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetObjectTurnDelay("btl::stage", asFUNCTION(SetObjectTurnDelay), "void SetObjectTurnDelay(as_s32 index, as_f32 dly)");
static as::RegisterGlobalFunction s_GetObjectTurnDelay("btl::stage", asFUNCTION(GetObjectTurnDelay), "as_f32 GetObjectTurnDelay(as_s32 index)");
static as::RegisterGlobalFunction s_SetObjectTurnCount("btl::stage", asFUNCTION(SetObjectTurnCount), "void SetObjectTurnCount(as_s32 index, as_f32 count)");
static as::RegisterGlobalFunction s_GetObjectTurnCount("btl::stage", asFUNCTION(GetObjectTurnCount), "as_f32 GetObjectTurnCount(as_s32 index)");
static as::RegisterGlobalFunction s_GetObjectFixDataOpenDelay("btl::stage", asFUNCTION(GetObjectFixDataOpenDelay), "as_f32 GetObjectFixDataOpenDelay(as_s32 index)");
static as::RegisterGlobalFunction s_GetObjectFixDataDestroyDelay("btl::stage", asFUNCTION(GetObjectFixDataDestroyDelay), "as_f32 GetObjectFixDataDestroyDelay(as_s32 index)");
static as::RegisterGlobalFunction s_GetObjectFixDataStayDelay("btl::stage", asFUNCTION(GetObjectFixDataStayDelay), "as_f32 GetObjectFixDataStayDelay(as_s32 index)");
static as::RegisterGlobalFunction s_GetObjectFixDataSlideUp("btl::stage", asFUNCTION(GetObjectFixDataSlideUp), "bool GetObjectFixDataSlideUp(as_s32 index)");
static as::RegisterGlobalFunction s_GetObjectFixDataA1OpenCurtain("btl::stage", asFUNCTION(GetObjectFixDataA1OpenCurtain), "bool GetObjectFixDataA1OpenCurtain(as_s32 index)");
static as::RegisterGlobalFunction s_GetObjectFixDataFlipSide("btl::stage", asFUNCTION(GetObjectFixDataFlipSide), "bool GetObjectFixDataFlipSide(as_s32 index)");
static as::RegisterGlobalFunction s_GetObjectFixDataNoSlide("btl::stage", asFUNCTION(GetObjectFixDataNoSlide), "bool GetObjectFixDataNoSlide(as_s32 index)");
static as::RegisterGlobalFunction s_CheckObjectHasAnime("btl::stage", asFUNCTION(CheckObjectHasAnime), "bool CheckObjectHasAnime(as_s32 index, const string& anime)");
static as::RegisterGlobalFunction s_CheckObjectFindMayaAnime("btl::stage", asFUNCTION(CheckObjectFindMayaAnime), "string CheckObjectFindMayaAnime(as_s32 index, const string& anime)");
static as::RegisterGlobalFunction s_ChangeObjectAnime("btl::stage", asFUNCTIONPR(ChangeObjectAnime, (s32, const as::string&), void), "void ChangeObjectAnime(as_s32 index, const string& anime)");
static as::RegisterGlobalFunction s_ChangeObjectAnimeBlend("btl::stage", asFUNCTION(ChangeObjectAnimeBlend), "void ChangeObjectAnimeBlend(as_s32 index, const string& anime, as_f32 blend)");
static as::RegisterGlobalFunction s_ChangeObjectAnime2("btl::stage", asFUNCTIONPR(ChangeObjectAnime, (s32, const as::string&, s32), void), "void ChangeObjectAnime(as_s32 index, const string& anime, as_s32 ch)");
static as::RegisterGlobalFunction s_ChangeObjectAnimeForce("btl::stage", asFUNCTIONPR(ChangeObjectAnimeForce, (s32, const as::string&), void), "void ChangeObjectAnimeForce(as_s32 index, const string& anime)");
static as::RegisterGlobalFunction s_ChangeObjectAnimeForce2("btl::stage", asFUNCTIONPR(ChangeObjectAnimeForce, (s32, const as::string&, f32), void), "void ChangeObjectAnimeForce(as_s32 index, const string& anime, as_f32 blend)");
static as::RegisterGlobalFunction s_ChangeObjectAnimeForce3("btl::stage", asFUNCTIONPR(ChangeObjectAnimeForce, (s32, const as::string&, s32), void), "void ChangeObjectAnimeForce(as_s32 index, const string& anime, as_s32 ch)");
static as::RegisterGlobalFunction s_WaitObjectAnime("btl::stage", asFUNCTIONPR(WaitObjectAnime, (s32), void), "void WaitObjectAnime(as_s32 index)");
static as::RegisterGlobalFunction s_WaitObjectAnime2("btl::stage", asFUNCTIONPR(WaitObjectAnime, (s32, s32), void), "void WaitObjectAnime(as_s32 index, as_s32 ch)");
static as::RegisterGlobalFunction s_DestroyObjectAnime("btl::stage", asFUNCTIONPR(DestroyObjectAnime, (s32), void), "void DestroyObjectAnime(as_s32 index)");
static as::RegisterGlobalFunction s_DestroyObjectAnime2("btl::stage", asFUNCTIONPR(DestroyObjectAnime, (s32, s32), void), "void DestroyObjectAnime(as_s32 index, as_s32 ch)");
static as::RegisterGlobalFunction s_GetObjectAnimeFrame("btl::stage", asFUNCTION(GetObjectAnimeFrame), "as_f32 GetObjectAnimeFrame(as_s32 index)");
static as::RegisterGlobalFunction s_GetObjectAnimeEndFrame("btl::stage", asFUNCTION(GetObjectAnimeEndFrame), "as_f32 GetObjectAnimeEndFrame(as_s32 index)");
static as::RegisterGlobalFunction s_GetObjectAnimeSpeed("btl::stage", asFUNCTION(GetObjectAnimeSpeed), "as_f32 GetObjectAnimeSpeed(as_s32 index)");
static as::RegisterGlobalFunction s_SetObjectAnimeSpeed("btl::stage", asFUNCTION(SetObjectAnimeSpeed), "void SetObjectAnimeSpeed(as_s32 index, as_f32 speed)");
static as::RegisterGlobalFunction s_SetObjectAnimeFrame("btl::stage", asFUNCTION(SetObjectAnimeFrame), "void SetObjectAnimeFrame(as_s32 index, as_f32 frame)");
static as::RegisterGlobalFunction s_GetObjectAnimeName("btl::stage", asFUNCTION(GetObjectAnimeName), "string GetObjectAnimeName(as_s32 index, as_s32 ch)");
static as::RegisterGlobalFunction s_ChangeObjectLightAnime("btl::stage", asFUNCTION(ChangeObjectLightAnime), "void ChangeObjectLightAnime(as_s32 index, const string& anime)");
static as::RegisterGlobalFunction s_WaitObjectLoopedLightAnime("btl::stage", asFUNCTION(WaitObjectLoopedLightAnime), "void WaitObjectLoopedLightAnime(as_s32 index)");
static as::RegisterGlobalFunction s_WaitReadyObject("btl::stage", asFUNCTION(WaitReadyObject), "void WaitReadyObject(as_s32 index)");
static as::RegisterGlobalFunction s_SetObjectAlpha("btl::stage", asFUNCTION(SetObjectAlpha), "void SetObjectAlpha(as_s32 index, as_f32 alpha)");
static as::RegisterGlobalFunction s_SetBakeFade("btl::stage", asFUNCTION(SetBakeFade), "void SetBakeFade(as_s32 index, const string& name, as_f32 rate)");
static as::RegisterGlobalFunction s_ShowObject("btl::stage", asFUNCTION(ShowObject), "void ShowObject(as_s32 index)");
static as::RegisterGlobalFunction s_HideObject("btl::stage", asFUNCTION(HideObject), "void HideObject(as_s32 index)");
static as::RegisterGlobalFunction s_IsShowObject("btl::stage", asFUNCTION(IsShowObject), "bool IsShowObject(as_s32 index)");
static as::RegisterGlobalFunction s_CreateLocatorObject("btl::stage", asFUNCTION(CreateLocatorObject), "void CreateLocatorObject(as_s32 index, const string& name)");
static as::RegisterGlobalFunction s_EnableDistortionFilter("btl::stage", asFUNCTION(EnableDistortionFilter), "void EnableDistortionFilter()");
static as::RegisterGlobalFunction s_DisableDistortionFilter("btl::stage", asFUNCTION(DisableDistortionFilter), "void DisableDistortionFilter()");
static as::RegisterGlobalFunction s_CheckIronFrame("btl::stage", asFUNCTION(CheckIronFrame), "bool CheckIronFrame()");
static as::RegisterGlobalFunction s_SetFlagIronFrame("btl::stage", asFUNCTION(SetFlagIronFrame), "void SetFlagIronFrame(bool flag)");
static as::RegisterGlobalFunction s_GetPositionIronFrame("btl::stage", asFUNCTION(GetPositionIronFrame), "void GetPositionIronFrame(as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetPositionIronFrame("btl::stage", asFUNCTION(SetPositionIronFrame), "void SetPositionIronFrame(as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_GetPositionIronFrameWire("btl::stage", asFUNCTION(GetPositionIronFrameWire), "void GetPositionIronFrameWire(as_f32& x, as_f32& y, as_f32& z)");
static as::RegisterGlobalFunction s_SetPositionIronFrameWire("btl::stage", asFUNCTION(SetPositionIronFrameWire), "void SetPositionIronFrameWire(as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_NozzleDirTurnCheck("btl::stage", asFUNCTION(NozzleDirTurnCheck), "as::ContextHandle NozzleDirTurnCheck(as_s32 nozzle)");
static as::RegisterGlobalFunction s_IsNozzleDirTopCheck("btl::stage", asFUNCTION(IsNozzleDirTopCheck), "bool IsNozzleDirTopCheck(as_s32 nozzle)");
static as::RegisterGlobalFunction s_ObjectFallCheck("btl::stage", asFUNCTION(ObjectFallCheck), "as::ContextHandle ObjectFallCheck()");
static as::RegisterGlobalFunction s_SetObjectDrawTranslucent("btl::stage", asFUNCTION(SetObjectDrawTranslucent), "void SetObjectDrawTranslucent(as_s32 index)");
static as::RegisterGlobalFunction s_SetObjectModelFadeModeToOriginalOpacity("btl::stage", asFUNCTION(SetObjectModelFadeModeToOriginalOpacity), "void SetObjectModelFadeModeToOriginalOpacity(as_s32 index)");
static as::RegisterGlobalFunction s_GetObjectMobj("btl::stage", asFUNCTION(GetObjectMobj), "MobjHandle GetObjectMobj(as_s32 index)");
static as::RegisterGlobalFunction s_SunlightSetup("btl::stage", asFUNCTION(SunlightSetup), "void SunlightSetup(MobjHandle handle, const string& id, float dist, float limit_z, const math::Vec3& offset)");
static as::RegisterGlobalFunction s_ChangeSubRenderParams("btl::stage", asFUNCTION(ChangeSubRenderParams), "void ChangeSubRenderParams(const string& id, as_f32 msec)");
static as::RegisterGlobalFunction s_GetPrevSubRenderParams("btl::stage", asFUNCTION(GetPrevSubRenderParams), "string GetPrevSubRenderParams()");
