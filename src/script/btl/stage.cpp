// The script namespace `btl::stage`: natives that read and change the battle stage and the
// objects on it (wld::btl::StageData, wld::btl::StageWork).

#include <cstring>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "gfx/event_distortion_filter.h"
#include "pouch/pouch.h"
#include "wld/btl/battle.h"
#include "wld/btl/stage/constants.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

using namespace wld::btl;

static f32 GetWidth() {
    StageData* stage = g_BattleWork->m_StageData;
    as::Context::current()->done();
    return stage->m_Width;
}

static f32 GetHeight() {
    StageData* stage = g_BattleWork->m_StageData;
    as::Context::current()->done();
    return stage->m_Height;
}

static f32 GetDepth() {
    StageData* stage = g_BattleWork->m_StageData;
    as::Context::current()->done();
    return stage->m_Depth;
}

static f32 GetAudienceAreaWidth() {
    StageData* stage = g_BattleWork->m_StageData;
    as::Context::current()->done();
    return stage->m_AudienceAreaWidth;
}

static f32 GetAudienceAreaHeight() {
    StageData* stage = g_BattleWork->m_StageData;
    as::Context::current()->done();
    return stage->m_AudienceAreaHeight;
}

static f32 GetAudienceAreaDepth() {
    StageData* stage = g_BattleWork->m_StageData;
    as::Context::current()->done();
    return stage->m_AudienceAreaDepth;
}

static s32 GetNozzleDir(s32 no) {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_NozzleDir[no];
}

static void SetNozzleDir(s32 no, s32 dir) {
    g_BattleWork->m_StageWork->m_NozzleDir[no] = dir;
    as::Context::current()->done();
}

static void ClearNozzleTurnEvent(s32 no) {
    as::ContextHandle& handle = g_BattleWork->m_StageWork->m_NozzleTurnEvent[no];
    handle.m_Index = as::HandlePtr::INVALID_INDEX;
    handle.m_Serial = 0;
    handle.m_Ptr = nullptr;
    as::Context::current()->done();
}

static s32 GetNozzleType() {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_NozzleType;
}

static void NozzleDoneCountUp() {
    g_BattleWork->m_StageWork->m_NozzleDoneCount++;
    as::Context::current()->done();
}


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

static s32 GetFogType() {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_FogType;
}

static s32 GetFogTurnCountP() {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_FogTurnCountP;
}

static s32 GetFogTurnCountE() {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_FogTurnCountE;
}

static void SetFogTurnCountP(s32 turn) {
    g_BattleWork->m_StageWork->m_FogTurnCountP = turn;
    as::Context::current()->done();
}

static void SetFogTurnCountE(s32 turn) {
    g_BattleWork->m_StageWork->m_FogTurnCountE = turn;
    as::Context::current()->done();
}

// Does nothing in this version.
static void _object_fall_count(s32 targetType) {
    as::Context::current()->done();
}


static bool _object_fall_tub_undefault() {
    u32 flags = g_BattleWork->m_FieldBattleInfo->m_SetData->m_Flags;
    as::Context::current()->done();
    return (flags & BATTLESET_FLAG_OBJECT_FALL_TUB_UNDEFAULT) != 0;
}

static bool CheckObject(s32 index) {
    s32 id = g_BattleWork->m_StageWork->m_Objects[index].m_Id;
    as::Context::current()->done();
    return id > 0;
}

static s32 GetObjectID(s32 index) {
    s32 id = g_BattleWork->m_StageWork->m_Objects[index].m_Id;
    as::Context::current()->done();
    return id;
}

static s32 GetObjectBelong(s32 index) {
    s32 belong = g_BattleWork->m_StageWork->m_Objects[index].m_Belong;
    as::Context::current()->done();
    return belong;
}

static math::Vec3 GetObjectOffsetPosition(s32 index) {
    math::Vec3 v = g_BattleWork->m_StageWork->m_Objects[index].m_OffsetPosition;
    as::Context::current()->done();
    return v;
}

static void GetObjectOffsetPosition(s32 index, f32& x, f32& y, f32& z) {
    math::Vec3 v = g_BattleWork->m_StageWork->m_Objects[index].m_OffsetPosition;
    x = v.get_x();
    y = v.get_y();
    z = v.get_z();
    as::Context::current()->done();
}

static void SetObjectOffsetPosition(s32 index, const math::Vec3& pos) {
    g_BattleWork->m_StageWork->m_Objects[index].m_OffsetPosition = pos;
    as::Context::current()->done();
}

static void SetObjectOffsetPosition(s32 index, f32 x, f32 y, f32 z) {
    g_BattleWork->m_StageWork->m_Objects[index].m_OffsetPosition = math::Vec3(x, y, z);
    as::Context::current()->done();
}

static math::Vec3 GetObjectPosition(s32 index) {
    math::Vec3 v = g_BattleWork->m_StageWork->m_Objects[index].m_Position;
    as::Context::current()->done();
    return v;
}

static void GetObjectPosition(s32 index, f32& x, f32& y, f32& z) {
    StageObject& object = g_BattleWork->m_StageWork->m_Objects[index];
    x = object.m_Position.get_x();
    y = object.m_Position.get_y();
    z = object.m_Position.get_z();
    as::Context::current()->done();
}

static void SetObjectPosition(s32 index, const math::Vec3& pos) {
    g_BattleWork->m_StageWork->m_Objects[index].m_Position = pos;
    as::Context::current()->done();
}

static void SetObjectPosition(s32 index, f32 x, f32 y, f32 z) {
    g_BattleWork->m_StageWork->m_Objects[index].m_Position = math::Vec3(x, y, z);
    as::Context::current()->done();
}

static math::Vec3 GetObjectScale(s32 index) {
    math::Vec3 v = g_BattleWork->m_StageWork->m_Objects[index].m_Scale;
    as::Context::current()->done();
    return v;
}

static void GetObjectScale(s32 index, f32& x, f32& y, f32& z) {
    StageObject& object = g_BattleWork->m_StageWork->m_Objects[index];
    x = object.m_Scale.get_x();
    y = object.m_Scale.get_y();
    z = object.m_Scale.get_z();
    as::Context::current()->done();
}

static void SetObjectScale(s32 index, const math::Vec3& scale) {
    g_BattleWork->m_StageWork->m_Objects[index].m_Scale = scale;
    as::Context::current()->done();
}

static void SetObjectScale(s32 index, f32 x, f32 y, f32 z) {
    g_BattleWork->m_StageWork->m_Objects[index].m_Scale = math::Vec3(x, y, z);
    as::Context::current()->done();
}

static void SetObjectTurnDelay(s32 index, f32 dly) {
    g_BattleWork->m_StageWork->m_Objects[index].m_TurnDelay = dly;
    as::Context::current()->done();
}

static f32 GetObjectTurnDelay(s32 index) {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_Objects[index].m_TurnDelay;
}

static void SetObjectTurnCount(s32 index, f32 count) {
    g_BattleWork->m_StageWork->m_Objects[index].m_TurnCount = count;
    as::Context::current()->done();
}

static f32 GetObjectTurnCount(s32 index) {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_Objects[index].m_TurnCount;
}

static f32 GetObjectFixDataOpenDelay(s32 index) {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_Objects[index].m_FixData->m_OpenDelay;
}

static f32 GetObjectFixDataDestroyDelay(s32 index) {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_Objects[index].m_FixData->m_DestroyDelay;
}

static f32 GetObjectFixDataStayDelay(s32 index) {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_Objects[index].m_FixData->m_StayDelay;
}

static bool GetObjectFixDataSlideUp(s32 index) {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_Objects[index].m_FixData->m_SlideUp;
}

static bool GetObjectFixDataA1OpenCurtain(s32 index) {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_Objects[index].m_FixData->m_A1OpenCurtain;
}

static bool GetObjectFixDataFlipSide(s32 index) {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_Objects[index].m_FixData->m_FlipSide;
}

static bool GetObjectFixDataNoSlide(s32 index) {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return stage->m_Objects[index].m_FixData->m_NoSlide;
}


// Does nothing in this version.
static void SetObjectAlpha(s32 index, f32 alpha) {
    as::Context::current()->done();
}

static void ShowObject(s32 index) {
    g_BattleWork->m_StageWork->m_Objects[index].m_Flags &= ~STAGE_OBJECT_FLAG_HIDE;
    as::Context::current()->done();
}

static void HideObject(s32 index) {
    g_BattleWork->m_StageWork->m_Objects[index].m_Flags |= STAGE_OBJECT_FLAG_HIDE;
    as::Context::current()->done();
}

static bool IsShowObject(s32 index) {
    u32 flags = g_BattleWork->m_StageWork->m_Objects[index].m_Flags;
    as::Context::current()->done();
    return !(flags & STAGE_OBJECT_FLAG_HIDE);
}

static bool CheckIronFrame() {
    as::Context::current()->done();
    return !(g_BattleWork->m_StageWork->m_Flags & STAGE_FLAG_IRON_FRAME_OFF);
}

static void SetFlagIronFrame(bool flag) {
    StageWork* stage = g_BattleWork->m_StageWork;
    stage->m_Flags = (stage->m_Flags & ~STAGE_FLAG_IRON_FRAME_OFF) | (flag ? STAGE_FLAG_IRON_FRAME_OFF : 0);
    as::Context::current()->done();
}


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

static as::ContextHandle ObjectFallCheck() {
    as::ContextHandle handle = g_BattleWork->m_StageWork->objectFallCheck();
    as::Context::current()->done();
    return as::ContextHandle(handle.get());
}

static void GetFloorPosition(f32& x, f32& y, f32& z) {
    StageData* stage = g_BattleWork->m_StageData;
    y = stage->m_Depth >= z ? 0.0f : stage->m_AudienceAreaHeight;
    as::Context::current()->done();
}

static f32 GetFloorHeight(f32 x, f32 y, f32 z) {
    StageData* stage = g_BattleWork->m_StageData;
    f32 height = stage->m_Depth >= z ? 0.0f : stage->m_AudienceAreaHeight;
    as::Context::current()->done();
    return height;
}

static as::string _nozzle_work_get_weapon_address(s32 index) {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    const data::WEAPON* weapon = stage->m_Weapons[index];
    return as::string(weapon != nullptr ? weapon->m_Name : "");
}

static s32 GetNozzleNo() {
    s32 no = as::Context::current()->m_BattleUnitId;
    as::Context::current()->done();
    return no;
}

static as::string _fall_frame_get_weapon() {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    return as::string(stage->m_FallData->m_FrameWeapon);
}

static as::string _fog_work_get_weapon_address() {
    StageWork* stage = g_BattleWork->m_StageWork;
    as::Context::current()->done();
    const data::WEAPON* weapon = stage->m_Weapons[0];
    return as::string(weapon != nullptr ? weapon->m_Name : "");
}

static void DispellFogFromBomb(const math::Vec3& pos) {
    g_BattleWork->m_StageWork->dispellFogFromBomb(pos);
    as::Context::current()->done();
}

static void DispellFogFromBomb(f32 x, f32 y, f32 z) {
    math::Vec3 pos(x, y, z);
    g_BattleWork->m_StageWork->dispellFogFromBomb(pos);
    as::Context::current()->done();
}

// The index of the stage object named `name`, or -1.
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

static bool CheckObject(const as::string& name) {
    s32 index = FindObject(name);
    as::Context::current()->done();
    return index >= 0;
}

// Whether an object of belonging `objectBelong` belongs to `belong`: a belonging that covers
// both sides also takes each side.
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
            return true;
        }
        break;
    case BTLBGSETBELONG_A2PE:
        switch (objectBelong) {
        case BTLBGSETBELONG_A2P:
        case BTLBGSETBELONG_A2E:
            return true;
        }
        break;
    case BTLBGSETBELONG_A2RPE:
        switch (objectBelong) {
        case BTLBGSETBELONG_A2RP:
        case BTLBGSETBELONG_A2RE:
            return true;
        }
        break;
    case BTLBGSETBELONG_BPE:
        switch (objectBelong) {
        case BTLBGSETBELONG_BP:
        case BTLBGSETBELONG_BE:
            return true;
        }
        break;
    }
    return false;
}

static bool CheckSameBelong(s32 index, s32 belong) {
    bool same = IsSameBelong(g_BattleWork->m_StageWork->m_Objects[index].m_Belong, belong);
    as::Context::current()->done();
    return same;
}

static s32 GetObjectIndex(const as::string& name) {
    s32 index = FindObject(name);
    as::Context::current()->done();
    return index;
}

// The iron frame (the stage object "if_body", which the iron frame stages always have).
static inline StageObject* FindIronFrame() {
    StageObject* object = g_BattleWork->m_StageWork->m_Objects;
    while (object->m_Id == 0 || strcmp(object->m_FixData->m_Name, "if_body") != 0) {
        object++;
    }
    return object;
}

static void GetPositionIronFrame(f32& x, f32& y, f32& z) {
    StageObject* object = FindIronFrame();
    x = object->m_Position.get_x();
    y = object->m_Position.get_y();
    z = object->m_Position.get_z();
    as::Context::current()->done();
}

static void SetPositionIronFrame(f32 x, f32 y, f32 z) {
    StageObject* object = FindIronFrame();
    object->m_Position = math::Vec3(x, y, z);
    as::Context::current()->done();
}

// The wire moves with the frame: the same position.
static void GetPositionIronFrameWire(f32& x, f32& y, f32& z) {
    StageObject* object = FindIronFrame();
    x = object->m_Position.get_x();
    y = object->m_Position.get_y();
    z = object->m_Position.get_z();
    as::Context::current()->done();
}

static void SetPositionIronFrameWire(f32 x, f32 y, f32 z) {
    StageObject* object = FindIronFrame();
    object->m_Position = math::Vec3(x, y, z);
    as::Context::current()->done();
}

static mobj::MobjHandle GetObjectMobj(s32 index) {
    StageObject& object = g_BattleWork->m_StageWork->m_Objects[index];
    as::Context::current()->done();
    return object.m_Mobj;
}

static void ChangeSubRenderParams(const as::string& id, f32 msec) {
    g_BattleWork->m_StageData->changeSubRenderParams(id.c_str(), msec);
    as::Context::current()->done();
}

static as::string GetPrevSubRenderParams() {
    as::Context::current()->done();
    return as::string(g_BattleWork->m_StageData->m_PrevSubRenderParams);
}

static void EnableDistortionFilter() {
    g_Wld->m_GfxObj->applyDistortionFilter(
        [](gfx::EventDistortionFilter& filter) { filter.m_HideFlags &= ~gfx::RenderObj::HIDE_BY_PARAMS; });
    as::Context::current()->done();
}

static void DisableDistortionFilter() {
    g_Wld->m_GfxObj->applyDistortionFilter(
        [](gfx::EventDistortionFilter& filter) { filter.m_HideFlags |= gfx::RenderObj::HIDE_BY_PARAMS; });
    as::Context::current()->done();
}

// Copies the weapon called `name` into `weapon` (the weapon is taken to exist).
static inline void CopyWeapon(data::WEAPON* weapon, const char* name) {
    u32 hash = snd::fnd::CalcCrc32(name, 0);
    snd::fnd::StringFind<data::WEAPON>& table = data::g_WeaponTable;
    memcpy(weapon, (*snd::fnd::StringFind<data::WEAPON>::Search(table.m_Sorted, table.m_Count, hash, name, 0))->m_Data,
           sizeof(*weapon));
}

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
        weapons[0] = &stage->m_WeaponData[0];
    }
    if (g_BattleWork->m_StageWork->m_NozzleDir[1] != wld::btl::stage::NOZZLE_DIR_TOP && weapons[1] == nullptr) {
        weapons[1] = right;
    }
    as::Context::current()->done();
}

static void _fog_work_attack_set() {
    StageWork* stage = g_BattleWork->m_StageWork;
    data::WEAPON* weapon = &stage->m_WeaponData[0];
    stage->m_Weapons[0] = weapon;
    memset(weapon, 0, sizeof(*weapon));
    CopyWeapon(weapon, stage->m_AttackData->m_WeaponNames[stage->m_FogType]);
    as::Context::current()->done();
}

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

static as::string _object_fall_get_weapon(s32 kind) {
    as::string weapon(g_BattleWork->m_StageWork->m_FallData->m_ObjectWeapons[kind]);
    as::Context::current()->done();
    return weapon;
}

// FAKE: natives not decompiled yet. They are declared with external linkage and hidden
// visibility, with stand-in definitions from data/lto_symbols.txt (`direct`), so that the
// records below take their addresses with adrp/add as in main.
__attribute__((visibility("hidden"))) void _set_mobj_shake_wait();
__attribute__((visibility("hidden"))) void _bgset_audience_bgset_access();
__attribute__((visibility("hidden"))) void _mobj_destroy(s32);
__attribute__((visibility("hidden"))) void _nozzle_work_wait(bool);
__attribute__((visibility("hidden"))) void _nozzle_turn_wait();
__attribute__((visibility("hidden"))) void _fall_frame_wait();
__attribute__((visibility("hidden"))) void _fall_frame_wait_unit_ready();
__attribute__((visibility("hidden"))) void _fog_work_wait();
__attribute__((visibility("hidden"))) void _object_fall_wait();
__attribute__((visibility("hidden"))) s32 _object_fall_lots_type();
__attribute__((visibility("hidden"))) bool _object_fall_choice_targe(s32, s32&, s32&, s32&);
__attribute__((visibility("hidden"))) s32 _object_fall_check_easy(s32, s32, s32&);
__attribute__((visibility("hidden"))) bool _object_fall_setup_weapon(const as::string&, s32, s32, s32&, s32&);
__attribute__((visibility("hidden"))) s32 _object_fall_precheck(const as::string&, s32, bool, bool, s32, s32);
__attribute__((visibility("hidden"))) void _object_fall_attack(const as::string&, s32, s32, s32, bool, s32);
__attribute__((visibility("hidden"))) void _object_fall_attack_statue(const as::string&, s32, bool, bool, s32);
__attribute__((visibility("hidden"))) void _object_fall_attack_meteo(const as::string&, s32, bool, s32);
__attribute__((visibility("hidden"))) void DispellFog();
__attribute__((visibility("hidden"))) bool CheckObjectHasAnime(s32, const as::string&);
__attribute__((visibility("hidden"))) as::string CheckObjectFindMayaAnime(s32, const as::string&);
__attribute__((visibility("hidden"))) void ChangeObjectAnime(s32, const as::string&);
__attribute__((visibility("hidden"))) void ChangeObjectAnimeBlend(s32, const as::string&, f32);
__attribute__((visibility("hidden"))) void ChangeObjectAnime(s32, const as::string&, s32);
__attribute__((visibility("hidden"))) void ChangeObjectAnimeForce(s32, const as::string&);
__attribute__((visibility("hidden"))) void ChangeObjectAnimeForce(s32, const as::string&, f32);
__attribute__((visibility("hidden"))) void ChangeObjectAnimeForce(s32, const as::string&, s32);
__attribute__((visibility("hidden"))) void WaitObjectAnime(s32);
__attribute__((visibility("hidden"))) void WaitObjectAnime(s32, s32);
__attribute__((visibility("hidden"))) void DestroyObjectAnime(s32);
__attribute__((visibility("hidden"))) void DestroyObjectAnime(s32, s32);
__attribute__((visibility("hidden"))) f32 GetObjectAnimeFrame(s32);
__attribute__((visibility("hidden"))) f32 GetObjectAnimeEndFrame(s32);
__attribute__((visibility("hidden"))) f32 GetObjectAnimeSpeed(s32);
__attribute__((visibility("hidden"))) void SetObjectAnimeSpeed(s32, f32);
__attribute__((visibility("hidden"))) void SetObjectAnimeFrame(s32, f32);
__attribute__((visibility("hidden"))) as::string GetObjectAnimeName(s32, s32);
__attribute__((visibility("hidden"))) void ChangeObjectLightAnime(s32, const as::string&);
__attribute__((visibility("hidden"))) void WaitObjectLoopedLightAnime(s32);
__attribute__((visibility("hidden"))) void WaitReadyObject(s32);
__attribute__((visibility("hidden"))) void SetBakeFade(s32, const as::string&, f32);
__attribute__((visibility("hidden"))) void CreateLocatorObject(s32, const as::string&);
__attribute__((visibility("hidden"))) void SetObjectDrawTranslucent(s32);
__attribute__((visibility("hidden"))) void SetObjectModelFadeModeToOriginalOpacity(s32);
__attribute__((visibility("hidden"))) void SunlightSetup(wld::btl::mobj::MobjHandle, const as::string&, f32, f32, const math::Vec3&);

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
