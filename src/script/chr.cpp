// The script handle types of the field's characters: chr::Handle and the handles of players,
// NPCs, partners, items, the map and map objects (constructors, conversions, comparison), the
// lists and iterators of the `npc`, `party`, `item` and `mobj` namespaces, the `chr` constants and
// the wind natives.

#include <list>
#include <new>
#include <random>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/random.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/chr/handle_list.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/item/handle_list.h"
#include "wld/fld/item/item.h"
#include "wld/fld/item/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/mobj/handle_list.h"
#include "wld/fld/mobj/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/npc/handle_list.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/handle_list.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/handle.h"
#include "wld/fld/player/manager.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;
using wld::fld::gmap::Gmap;
using wld::fld::gmap::GmapHandle;
using wld::fld::item::Item;
using wld::fld::item::ItemHandle;
using wld::fld::mobj::Mobj;
using wld::fld::mobj::MobjHandle;
using wld::fld::npc::Npc;
using wld::fld::npc::NpcHandle;
using wld::fld::party::Party;
using wld::fld::party::PartyHandle;
using wld::fld::player::Player;
using wld::fld::player::PlayerHandle;
namespace npc = wld::fld::npc;
namespace party = wld::fld::party;
namespace item = wld::fld::item;
namespace mobj = wld::fld::mobj;

/**
 * What scripts run to make, copy and destroy a character handle. One can be made from the handle of each kind
 * of character: Mario, an NPC, a partner, an item, the map or a map object.
 */
static void ConstructChrHandle(ChrHandle* self) {
    new (self) ChrHandle();
}

static void CopyConstructChrHandle(const ChrHandle& h, ChrHandle* self) {
    new (self) ChrHandle(h);
}

static void ConstructChrHandleFromPlayer(const PlayerHandle& h, ChrHandle* self) {
    new (self) ChrHandle(h);
}

static void ConstructChrHandleFromNpc(const NpcHandle& h, ChrHandle* self) {
    new (self) ChrHandle(h);
}

static void ConstructChrHandleFromParty(const PartyHandle& h, ChrHandle* self) {
    new (self) ChrHandle(h);
}

static void ConstructChrHandleFromItem(const ItemHandle& h, ChrHandle* self) {
    new (self) ChrHandle(h);
}

static void ConstructChrHandleFromGmap(const GmapHandle& h, ChrHandle* self) {
    new (self) ChrHandle(h);
}

static void ConstructChrHandleFromMobj(const MobjHandle& h, ChrHandle* self) {
    new (self) ChrHandle(h);
}

static void DestructChrHandle(ChrHandle* self) {
    self->~ChrHandle();
}

/** What scripts run to make, copy and destroy a handle of Mario, also from a character's. */
static void ConstructPlayerHandle(PlayerHandle* self) {
    new (self) PlayerHandle();
}

static void ConstructPlayerHandleFromChr(const ChrHandle& h, PlayerHandle* self) {
    new (self) PlayerHandle(h);
}

static void CopyConstructPlayerHandle(const PlayerHandle& h, PlayerHandle* self) {
    new (self) PlayerHandle(h);
}

static void DestructPlayerHandle(PlayerHandle* self) {
    self->~PlayerHandle();
}

/** What scripts run to make, copy and destroy a handle of an NPC, also from a character's. */
static void ConstructNpcHandle(NpcHandle* self) {
    new (self) NpcHandle();
}

static void ConstructNpcHandleFromChr(const ChrHandle& h, NpcHandle* self) {
    new (self) NpcHandle(h);
}

static void CopyConstructNpcHandle(const NpcHandle& h, NpcHandle* self) {
    new (self) NpcHandle(h);
}

static void DestructNpcHandle(NpcHandle* self) {
    self->~NpcHandle();
}

/** What scripts run to make, copy and destroy a handle of a partner, also from a character's. */
static void ConstructPartyHandle(PartyHandle* self) {
    new (self) PartyHandle();
}

static void ConstructPartyHandleFromChr(const ChrHandle& h, PartyHandle* self) {
    new (self) PartyHandle(h);
}

static void CopyConstructPartyHandle(const PartyHandle& h, PartyHandle* self) {
    new (self) PartyHandle(h);
}

static void DestructPartyHandle(PartyHandle* self) {
    self->~PartyHandle();
}

/** What scripts run to make, copy and destroy a handle of an item, also from a character's. */
static void ConstructItemHandle(ItemHandle* self) {
    new (self) ItemHandle();
}

static void ConstructItemHandleFromChr(const ChrHandle& h, ItemHandle* self) {
    new (self) ItemHandle(h);
}

static void CopyConstructItemHandle(const ItemHandle& h, ItemHandle* self) {
    new (self) ItemHandle(h);
}

static void DestructItemHandle(ItemHandle* self) {
    self->~ItemHandle();
}

/** What scripts run to make, copy and destroy a handle of the map, also from a character's. */
static void ConstructGmapHandle(GmapHandle* self) {
    new (self) GmapHandle();
}

static void ConstructGmapHandleFromChr(const ChrHandle& h, GmapHandle* self) {
    new (self) GmapHandle(h);
}

static void CopyConstructGmapHandle(const GmapHandle& h, GmapHandle* self) {
    new (self) GmapHandle(h);
}

static void DestructGmapHandle(GmapHandle* self) {
    self->~GmapHandle();
}

/** What scripts run to make, copy and destroy a handle of a map object, also from a character's. */
static void ConstructMobjHandle(MobjHandle* self) {
    new (self) MobjHandle();
}

static void ConstructMobjHandleFromChr(const ChrHandle& h, MobjHandle* self) {
    new (self) MobjHandle(h);
}

static void CopyConstructMobjHandle(const MobjHandle& h, MobjHandle* self) {
    new (self) MobjHandle(h);
}

static void DestructMobjHandle(MobjHandle* self) {
    self->~MobjHandle();
}

/** The character called `name`. */
static ChrHandle GetChrHandle(const as::string& name) {
    return wld::chr::GetHandle(name.c_str(), ChrHandle());
}

/** Mario, or the character played in his place. */
static PlayerHandle GetPlayerHandle() {
    return PlayerHandle(wld::fld::player::GetMario());
}

/** The NPC called `name`; the script's own NPC for an empty name. */
static NpcHandle GetNpcHandle(const as::string& name) {
    const char* id = name.c_str();
    as::Context* context = as::Context::current();
    return npc::GetHandle(id, NpcHandle(static_cast<Npc*>(context->m_Npc.get())));
}

/** What scripts run to make and destroy the iterator over all NPCs. */
static void ConstructNpcHandleIterator(npc::HandleIterator* self) {
    new (self) npc::HandleIterator();
}

static void DestructNpcHandleIterator(npc::HandleIterator* self) {
    self->~HandleIterator();
}

/** The list of all NPCs, without the first two of the manager's. */
static npc::HandleList* CreateNpcHandleList() {
    std::list<Chr*> list = wld::fld::g_Manager->m_NpcManager->getChrList();
    list.pop_front();
    list.pop_front();
    return new npc::HandleList(list);
}

/** The partner called `name`; the script's own partner for an empty name. */
static PartyHandle GetPartyHandle(const as::string& name) {
    const char* id = name.c_str();
    as::Context* context = as::Context::current();
    return party::GetHandle(id, PartyHandle(static_cast<Party*>(context->m_Party.get())));
}

/** What scripts run to make and destroy the iterator over all partners. */
static void ConstructPartyHandleIterator(party::HandleIterator* self) {
    new (self) party::HandleIterator();
}

static void DestructPartyHandleIterator(party::HandleIterator* self) {
    self->~HandleIterator();
}

/** The list of all partners. */
static party::HandleList* CreatePartyHandleList() {
    return new party::HandleList(wld::fld::g_Manager->m_PartyManager->getChrList());
}

/** The item called `name`; the script's own item for an empty name. */
static ItemHandle GetItemHandle(const as::string& name) {
    const char* id = name.c_str();
    as::Context* context = as::Context::current();
    return item::GetHandle(id, ItemHandle(static_cast<Item*>(context->m_Item.get())));
}

/** What scripts run to make and destroy the iterator over all items. */
static void ConstructItemHandleIterator(item::HandleIterator* self) {
    new (self) item::HandleIterator();
}

static void DestructItemHandleIterator(item::HandleIterator* self) {
    self->~HandleIterator();
}

/** The list of all items on the map. */
static item::HandleList* CreateItemHandleList() {
    return new item::HandleList(wld::fld::g_Manager->m_ItemManager->getChrList());
}

/** The loaded map. */
static GmapHandle GetGmapHandle() {
    return GmapHandle(wld::fld::gmap::g_Manager->getGmap());
}

/** The map object called `name`; the script's own map object for an empty name. */
static MobjHandle GetMobjHandle(const as::string& name) {
    const char* id = name.c_str();
    as::Context* context = as::Context::current();
    return mobj::GetHandle(id, MobjHandle(static_cast<Mobj*>(context->m_Mobj.get())));
}

/** What scripts run to make and destroy the iterator over all map objects. */
static void ConstructMobjHandleIterator(mobj::HandleIterator* self) {
    new (self) mobj::HandleIterator();
}

static void DestructMobjHandleIterator(mobj::HandleIterator* self) {
    self->~HandleIterator();
}

/** The list of all map objects. */
static mobj::HandleList* CreateMobjHandleList() {
    return new mobj::HandleList(wld::fld::g_Manager->m_MobjManager->getChrList());
}

static const f32 EventWalkSpeed = 0.1f;
static const f32 EventDashSpeed = 0.3f;
static const s32 ROTATE_XYZ = 0;
static const s32 ROTATE_ZYX = 1;
static const s32 ROTATE_YXZ = 2;
static const s32 ROTATE_ZXY = 3;
static const s32 STATUS_GROUND = 1;
static const s32 STATUS_JUMP = 2;
static const s32 STATUS_FALL = 4;
static const s32 STATUS_TALKABLE = 8;
static const s32 STATUS_TALKING = 0x10;
static const s32 STATUS_EXIT = 0x20;
static const s32 STATUS_MUTEKI = 0x40;
static const s32 STATUS_FLOAT = 0x200;
static const s32 STATUS_NO_EFFECT = 0x4000;
static const s32 STATUS_NO_TOUCH = 0x10000;
static const s32 STATUS_NO_HITMAP = 0x20000;
static const s32 STATUS_CHECK_MOBJ = 0x8000;
static const s32 STATUS_NO_PINCH = 0x80000;
static const s32 STATUS_NO_CTRL = 0x40000;
static const s32 STATUS_FIX_ROT = 0x1000000;
static const s32 STATUS_FIX_TRANS = 0x2000000;
static const s32 STATUS_FIX_SRT = 0x3000000;
static const s32 ATTR_KAKURE_BLOCK = 0x80000;
static const s32 ATTR_MATERIAL_HARD = 0x10000;
static const s32 ATTR_MATERIAL_VERY_HARD = 0x20000;
static const s32 ATTR_MATERIAL_WOOD = 0x40000;
static const s32 ATTR_MATERIAL_METAL = 0x100000;
static const s32 ATTR_MATERIAL_WATER = 0x200000;
static const s32 ATTR_MATERIAL_GRASS = 0x2000000;
static const s32 ATTR_MATERIAL_BUSH = 0x4000000;
static const s32 ATTR_MATERIAL_STONE = 0x8000000;
static const s32 ATTR_NO_KUSYA = 0x10000000;
static const s32 ATTR_FAST_MOVE = 0x20000000;
static const s32 ATTR_MOVE_SPEED_UNLIMITED = 0x40000000;
static const s32 ATTR_MATERIAL_TAPE = 0x8000;
static const s32 ATTR_NO_ROTATE_HIT = static_cast<s32>(0x80000000);
static const s32 HIT_MAP = 0x10000;
static const s32 HIT_MAP_WALL = 0x100000;
static const s32 HIT_MAP_CEILING = 0x80000;
static const s32 PeraType_Nothing = 0;
static const s32 PeraType_Normal = 1;
static const s32 PeraType_HaveBackModel = 2;
static const s32 PeraType_NoFlip = 3;
static const s32 PeraType_FixFront = 4;
static const s32 PeraType_3D = 5;
static const s32 PeraType_PaperMode = 9;
static const s32 PeraType_Hammer = 0xa;
static const s32 PeraType_DotMode = 0xb;
static const s32 PeraType_NoFlip_ForPeraDirCheck = 0xc;
static const s32 LOOK_LEFT = 0;
static const s32 LOOK_RIGHT = 1;
static const s32 LOOK_LEFT_BACK = 2;
static const s32 LOOK_RIGHT_BACK = 3;
static const s32 LOOK_FRONT = 4;
static const s32 LOOK_BACK = 5;
static const s32 HIT_MOVE_REACTION_STOP = 0;
static const s32 HIT_MOVE_REACTION_SLIDE = 1;
static const s32 HIT_MOVE_REACTION_REFLECT = 2;
static const s32 SPEED_CONST = 0;
static const s32 SPEED_ACCEL = 1;
static const s32 SPEED_DECEL = 2;
static const s32 ShapeAACylinder = 3;
static const s32 ShapeYAOBB = 4;
static const s32 ShapeOBB = 5;
static const s32 ShapeSphere = 1;
static const s32 ShapeAABB = 2;
static const s32 ShapeAAEllipse = 6;
static const s32 ShapeSegment = 0;
static const s32 CorrectNone = 0;
static const s32 CorrectTight = 1;
static const s32 CorrectLoose = 2;
static const s32 CorrectKanban = 3;
static const s32 CorrectParty = 5;
static const s32 CHECK_FLG_PLAYER_BODY = 1;
static const s32 CHECK_FLG_PLAYER_JUMP = 2;
static const s32 CHECK_FLG_PLAYER_ACCESS = 4;
static const s32 CHECK_FLG_PLAYER_FRONT_ACCESS = 0x10;
static const s32 CHECK_FLG_PLAYER_TOUCH_ACCESS = 0x20;
static const s32 CHECK_FLG_PLAYER_FOOT_ACCESS = 0x40;
static const s32 CHECK_FLG_PLAYER_PUSH = 0x80;
static const s32 CHECK_FLG_HAMMER = 0x200;
static const s32 CHECK_FLG_HAMMER_IMPACT_RANGE = 0x400;
static const s32 CHECK_FLG_HAMMER_SHAKE_RANGE = 0x800;
static const s32 CHECK_FLG_HAMMER_FRONT = 0x1000;
static const s32 CHECK_FLG_SOFT_ENCOUNT = 0x2000;
static const s32 CHECK_FLG_PLAYER_JUMP_ADVANTAGE = 0x4000;
static const s32 CHECK_FLG_HAMMER_DISABLE_SWING = 0x8000;
static const s32 CHECK_FLG_LOCKED = 0x10000;
static const s32 CHECK_FLG_SKIP_PLAYER = 0x20000;
static const s32 CHECK_FLG_PLAYER_ACCESS_NO_RIDE = 0x40000;
static const s32 CHECK_FLG_BLOCK_PLAYER_JUMP_OVER = 0x80000;
static const s32 AffectType_Normal = 0;
static const s32 AffectType_Joy = 1;
static const s32 AffectType_Panic = 2;
static const s32 AffectType_Terror = 3;
static const s32 AffectType_Anger = 4;
static const s32 AffectType_Sad = 5;
static const s32 AffectType_Surprise = 6;
static const s32 AffectType_Trouble = 7;
static const s32 AffectType_SlantedEyes = 8;
static const s32 AffectType_DroopingEyes = 9;
static const s32 ActionBalloonType_No = 0;
static const s32 ActionBalloonType_access = 1;
static const s32 ActionBalloonType_talk = 2;
static const s32 ActionBalloonType_tear_off = 3;
static const s32 ActionBalloonType_pull = 4;
static const s32 ActionBalloonType_open = 5;
static const s32 ActionBalloonType_close = 6;
static const s32 ActionBalloonType_read = 7;
static const s32 ActionBalloonType_in = 8;
static const s32 ActionBalloonType_ride = 9;
static const s32 ActionBalloonType_push = 0xa;
static const s32 ActionBalloonType_shipmode = 0xb;
static const s32 ActionBalloonType_shipmode_cancel = 0xc;
static const s32 ActionBalloonType_planemode = 0xd;
static const s32 ActionBalloonType_play = 0xe;
static const s32 ActionBalloonType_put = 0xf;
static const s32 ActionBalloonType_get = 0x10;
static const s32 ActionBalloonType_drink = 0x11;
static const s32 ActionBalloonType_monosiri_only = 0x12;
static const s32 ActionBalloonType_rest = 0x13;
static const s32 BalloonDir_Normal = 0;
static const s32 BalloonDir_Left = 1;
static const s32 BalloonDir_Right = 2;
static const s32 AccessType_Auto = 0;
static const s32 AccessType_Normal = 1;
static const s32 AccessType_Talk = 2;
static const s32 AccessType_MonosiriOnly = 4;
static const s32 PullDir_Auto = -1;
static const s32 PullDir_Side = 0;
static const s32 PullDir_Down = 1;
static const s32 PullDir_Up = 2;

/** Lets the wind blow on a character, faded in over `fadeMsec` milliseconds. */
static void EnableWind(ChrHandle handle, f32 fadeMsec) {
    wld::chr::Wind* wind = handle.get()->getWind();
    if (!wind->m_Enabled) {
        wind->m_FadeTime = 0.0f;
        wind->m_Enabled = true;
        wind->m_State = fadeMsec != 0.0f ? wld::chr::Wind::STATE_FADE_IN : wld::chr::Wind::STATE_ON;
        wind->m_FadeMsec = fadeMsec;
        if (wind->m_Table.size == 0) {
            wind->m_Phase = 0.0f;
        } else {
            wind->m_Phase = math::Randi(wind->m_Table.size - 1);
        }
        wind->updateOffset();
    }
    as::Context::current()->done();
}

/** Ends the wind on a character, faded out over `fadeMsec` milliseconds. */
static void DisableWind(ChrHandle handle, f32 fadeMsec) {
    wld::chr::Wind* wind = handle.get()->getWind();
    if (wind->m_Enabled) {
        wind->m_FadeTime = fadeMsec;
        wind->m_FadeMsec = fadeMsec;
        if (fadeMsec == 0.0f) {
            wind->m_Enabled = false;
            wind->m_State = wld::chr::Wind::STATE_ON;
            wind->m_FadeTime = 0.0f;
            wind->m_FadeMsec = 0.0f;
            wind->m_Phase = 0.0f;
            wind->clearOffset();
        } else {
            wind->m_State = wld::chr::Wind::STATE_FADE_OUT;
        }
    }
    as::Context::current()->done();
}

/** Sets how the wind sways the character. */
static void SetWindRotType(ChrHandle handle, const as::string& rotType) {
    handle.get()->getWind()->setRotType(rotType.c_str());
    as::Context::current()->done();
}

/** Sets how fast the wind sways the character. */
static void SetWindRotSpeed(ChrHandle handle, f32 speed) {
    handle.get()->getWind()->m_RotSpeed = speed;
    as::Context::current()->done();
}

/** Sets how far the wind sways the character. */
static void SetWindRotScale(ChrHandle handle, f32 scale) {
    handle.get()->getWind()->m_RotScale = scale;
    as::Context::current()->done();
}

/** Sets the character's system flags. */
static void SetSystemFlag(ChrHandle handle, s32 flag) {
    handle->m_SystemFlag = flag;
    as::Context::current()->done();
}

/** Whether the character is a map object. */
static bool IsMobj(ChrHandle handle) {
    Mobj* mobj = wld::chr::DynamicCast<Mobj>(handle.get());
    as::Context::current()->done();
    return mobj != nullptr;
}

/** Whether `chr` is a T (wld::chr::DynamicCast's test). */
template <class T>
static bool IsKindOf(Chr* chr) {
    if (chr == nullptr) {
        return false;
    }
    const wld::chr::ChrType* type = static_cast<const wld::chr::ChrType*>(chr->getChrType());
    const wld::chr::ChrType* target = T::GetStaticType();
    if (type != target) {
        do {
            type = type->m_Parent;
        } while (type != nullptr && type != target);
        if (type == nullptr) {
            return false;
        }
    }
    return true;
}

/** Whether the character is the player. */
static bool IsPlayer(ChrHandle handle) {
    bool isPlayer = IsKindOf<Player>(handle.get());
    as::Context::current()->done();
    return isPlayer;
}

/** Whether the character is an NPC. */
static bool IsNpc(ChrHandle handle) {
    bool isNpc = IsKindOf<Npc>(handle.get());
    as::Context::current()->done();
    return isNpc;
}

/** Whether the character is an item. */
static bool IsItem(ChrHandle handle) {
    Item* item = wld::chr::DynamicCast<Item>(handle.get());
    as::Context::current()->done();
    return item != nullptr;
}

static as::RegisterObjectType s_chr_Handle("chr", "Handle", 0x20, 0x1f02);
static as::RegisterObjectBehaviour s_chr_Handle_construct("chr", "Handle", asFUNCTION(ConstructChrHandle), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_chr_Handle_construct_2("chr", "Handle", asFUNCTION(CopyConstructChrHandle), "void f(const Handle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_chr_Handle_construct_3("chr", "Handle", asFUNCTION(ConstructChrHandleFromPlayer), "void f(const player::Handle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_chr_Handle_construct_4("chr", "Handle", asFUNCTION(ConstructChrHandleFromNpc), "void f(const npc::Handle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_chr_Handle_construct_5("chr", "Handle", asFUNCTION(ConstructChrHandleFromParty), "void f(const party::Handle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_chr_Handle_construct_6("chr", "Handle", asFUNCTION(ConstructChrHandleFromItem), "void f(const item::Handle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_chr_Handle_construct_7("chr", "Handle", asFUNCTION(ConstructChrHandleFromGmap), "void f(const gmap::Handle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_chr_Handle_construct_8("chr", "Handle", asFUNCTION(ConstructChrHandleFromMobj), "void f(const mobj::Handle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_chr_Handle_destruct("chr", "Handle", asFUNCTION(DestructChrHandle), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_chr_Handle_opAssign("chr", "Handle", asMETHODPR(ChrHandle, operator=, (const ChrHandle&), ChrHandle&), "Handle &opAssign(const Handle &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_chr_Handle_opEquals("chr", "Handle", asMETHODPR(wld::Handle<Chr>, operator==, (const wld::Handle<Chr>&) const, bool), "bool opEquals(const Handle &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_chr_Handle_IsValid("chr", "Handle", asMETHOD(util::HandleBase, isValid), "bool IsValid(void) const", asCALL_THISCALL);
static as::RegisterObjectType s_player_Handle("player", "Handle", 0x20, 0x1f02);
static as::RegisterObjectBehaviour s_player_Handle_construct("player", "Handle", asFUNCTION(ConstructPlayerHandle), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_player_Handle_construct_2("player", "Handle", asFUNCTION(ConstructPlayerHandleFromChr), "void f(const chr::Handle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_player_Handle_construct_3("player", "Handle", asFUNCTION(CopyConstructPlayerHandle), "void f(const Handle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_player_Handle_destruct("player", "Handle", asFUNCTION(DestructPlayerHandle), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_player_Handle_opAssign("player", "Handle", asMETHODPR(PlayerHandle, operator=, (const PlayerHandle&), PlayerHandle&), "Handle &opAssign(const Handle &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_player_Handle_opEquals("player", "Handle", asMETHODPR(wld::Handle<Player>, operator==, (const wld::Handle<Player>&) const, bool), "bool opEquals(const Handle &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_player_Handle_IsValid("player", "Handle", asMETHOD(util::HandleBase, isValid), "bool IsValid(void) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_player_Handle_opImplConv("player", "Handle", asMETHODPR(PlayerHandle, toChrHandle, () const, ChrHandle), "chr::Handle opImplConv()", asCALL_THISCALL);
static as::RegisterObjectType s_npc_Handle("npc", "Handle", 0x20, 0x1f02);
static as::RegisterObjectBehaviour s_npc_Handle_construct("npc", "Handle", asFUNCTION(ConstructNpcHandle), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_npc_Handle_construct_2("npc", "Handle", asFUNCTION(ConstructNpcHandleFromChr), "void f(const chr::Handle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_npc_Handle_construct_3("npc", "Handle", asFUNCTION(CopyConstructNpcHandle), "void f(const Handle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_npc_Handle_destruct("npc", "Handle", asFUNCTION(DestructNpcHandle), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_npc_Handle_opAssign("npc", "Handle", asMETHODPR(NpcHandle, operator=, (const NpcHandle&), NpcHandle&), "Handle &opAssign(const Handle &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_npc_Handle_opEquals("npc", "Handle", asMETHODPR(wld::Handle<Npc>, operator==, (const wld::Handle<Npc>&) const, bool), "bool opEquals(const Handle &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_npc_Handle_IsValid("npc", "Handle", asMETHOD(util::HandleBase, isValid), "bool IsValid(void) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_npc_Handle_opImplConv("npc", "Handle", asMETHODPR(NpcHandle, toChrHandle, () const, ChrHandle), "chr::Handle opImplConv()", asCALL_THISCALL);
static as::RegisterObjectType s_party_Handle("party", "Handle", 0x20, 0x1f02);
static as::RegisterObjectBehaviour s_party_Handle_construct("party", "Handle", asFUNCTION(ConstructPartyHandle), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_party_Handle_construct_2("party", "Handle", asFUNCTION(ConstructPartyHandleFromChr), "void f(const chr::Handle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_party_Handle_construct_3("party", "Handle", asFUNCTION(CopyConstructPartyHandle), "void f(const Handle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_party_Handle_destruct("party", "Handle", asFUNCTION(DestructPartyHandle), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_party_Handle_opAssign("party", "Handle", asMETHODPR(PartyHandle, operator=, (const PartyHandle&), PartyHandle&), "Handle &opAssign(const Handle &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_party_Handle_opEquals("party", "Handle", asMETHODPR(wld::Handle<Party>, operator==, (const wld::Handle<Party>&) const, bool), "bool opEquals(const Handle &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_party_Handle_IsValid("party", "Handle", asMETHOD(util::HandleBase, isValid), "bool IsValid(void) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_party_Handle_opImplConv("party", "Handle", asMETHODPR(PartyHandle, toChrHandle, () const, ChrHandle), "chr::Handle opImplConv()", asCALL_THISCALL);
static as::RegisterObjectType s_item_Handle("item", "Handle", 0x20, 0x1f02);
static as::RegisterObjectBehaviour s_item_Handle_construct("item", "Handle", asFUNCTION(ConstructItemHandle), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_item_Handle_construct_2("item", "Handle", asFUNCTION(ConstructItemHandleFromChr), "void f(const chr::Handle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_item_Handle_construct_3("item", "Handle", asFUNCTION(CopyConstructItemHandle), "void f(const Handle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_item_Handle_destruct("item", "Handle", asFUNCTION(DestructItemHandle), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_item_Handle_opAssign("item", "Handle", asMETHODPR(ItemHandle, operator=, (const ItemHandle&), ItemHandle&), "Handle &opAssign(const Handle &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_item_Handle_opEquals("item", "Handle", asMETHODPR(wld::Handle<Item>, operator==, (const wld::Handle<Item>&) const, bool), "bool opEquals(const Handle &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_item_Handle_IsValid("item", "Handle", asMETHOD(util::HandleBase, isValid), "bool IsValid(void) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_item_Handle_opImplConv("item", "Handle", asMETHODPR(ItemHandle, toChrHandle, () const, ChrHandle), "chr::Handle opImplConv()", asCALL_THISCALL);
static as::RegisterObjectType s_gmap_Handle("gmap", "Handle", 0x20, 0x1f02);
static as::RegisterObjectBehaviour s_gmap_Handle_construct("gmap", "Handle", asFUNCTION(ConstructGmapHandle), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_gmap_Handle_construct_2("gmap", "Handle", asFUNCTION(ConstructGmapHandleFromChr), "void f(const chr::Handle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_gmap_Handle_construct_3("gmap", "Handle", asFUNCTION(CopyConstructGmapHandle), "void f(const Handle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_gmap_Handle_destruct("gmap", "Handle", asFUNCTION(DestructGmapHandle), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_gmap_Handle_opAssign("gmap", "Handle", asMETHODPR(GmapHandle, operator=, (const GmapHandle&), GmapHandle&), "Handle &opAssign(const Handle &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_gmap_Handle_opEquals("gmap", "Handle", asMETHODPR(wld::Handle<Gmap>, operator==, (const wld::Handle<Gmap>&) const, bool), "bool opEquals(const Handle &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_gmap_Handle_IsValid("gmap", "Handle", asMETHOD(util::HandleBase, isValid), "bool IsValid(void) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_gmap_Handle_opImplConv("gmap", "Handle", asMETHODPR(GmapHandle, toChrHandle, () const, ChrHandle), "chr::Handle opImplConv()", asCALL_THISCALL);
static as::RegisterObjectType s_mobj_Handle("mobj", "Handle", 0x20, 0x1f02);
static as::RegisterObjectBehaviour s_mobj_Handle_construct("mobj", "Handle", asFUNCTION(ConstructMobjHandle), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_mobj_Handle_construct_2("mobj", "Handle", asFUNCTION(ConstructMobjHandleFromChr), "void f(const chr::Handle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_mobj_Handle_construct_3("mobj", "Handle", asFUNCTION(CopyConstructMobjHandle), "void f(const Handle&)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_mobj_Handle_destruct("mobj", "Handle", asFUNCTION(DestructMobjHandle), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_mobj_Handle_opAssign("mobj", "Handle", asMETHODPR(MobjHandle, operator=, (const MobjHandle&), MobjHandle&), "Handle &opAssign(const Handle &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_mobj_Handle_opEquals("mobj", "Handle", asMETHODPR(wld::Handle<Mobj>, operator==, (const wld::Handle<Mobj>&) const, bool), "bool opEquals(const Handle &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_mobj_Handle_IsValid("mobj", "Handle", asMETHOD(util::HandleBase, isValid), "bool IsValid(void) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_mobj_Handle_opImplConv("mobj", "Handle", asMETHODPR(MobjHandle, toChrHandle, () const, ChrHandle), "chr::Handle opImplConv()", asCALL_THISCALL);
static as::RegisterGlobalFunction s_chr_GetHandle("chr", asFUNCTION(GetChrHandle), "Handle GetHandle(const string& name)");
static as::RegisterGlobalFunction s_player_GetHandle("player", asFUNCTION(GetPlayerHandle), "Handle GetHandle()");
static as::RegisterGlobalFunction s_npc_GetHandle("npc", asFUNCTION(GetNpcHandle), "Handle GetHandle(const string& name)");
static as::RegisterObjectType s_npc_HandleIterator("npc", "HandleIterator", 0x10, 0x1f02);
static as::RegisterObjectBehaviour s_npc_HandleIterator_construct("npc", "HandleIterator", asFUNCTION(ConstructNpcHandleIterator), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_npc_HandleIterator_destruct("npc", "HandleIterator", asFUNCTION(DestructNpcHandleIterator), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_npc_HandleIterator_opAssign("npc", "HandleIterator", asMETHODPR(npc::HandleIterator, operator=, (const npc::HandleIterator&), npc::HandleIterator&), "HandleIterator &opAssign(const HandleIterator &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_npc_HandleIterator_opEquals("npc", "HandleIterator", asMETHOD(wld::chr::HandleIterator, operator==), "bool opEquals(const HandleIterator &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_npc_HandleIterator_opPreInc("npc", "HandleIterator", asMETHODPR(wld::chr::HandleIterator, operator++, (), wld::chr::HandleIterator&), "HandleIterator &opPreInc()", asCALL_THISCALL);
static as::RegisterObjectMethod s_npc_HandleIterator_opPostInc("npc", "HandleIterator", asMETHODPR(wld::chr::HandleIterator, operator++, (int), wld::chr::HandleIterator&), "HandleIterator &opPostInc()", asCALL_THISCALL);
static as::RegisterObjectMethod s_npc_HandleIterator_opPreDec("npc", "HandleIterator", asMETHODPR(wld::chr::HandleIterator, operator--, (), wld::chr::HandleIterator&), "HandleIterator &opPreDec()", asCALL_THISCALL);
static as::RegisterObjectMethod s_npc_HandleIterator_opPostDec("npc", "HandleIterator", asMETHODPR(wld::chr::HandleIterator, operator--, (int), wld::chr::HandleIterator&), "HandleIterator &opPostDec()", asCALL_THISCALL);
static as::RegisterObjectMethod s_npc_HandleIterator_GetHandle("npc", "HandleIterator", asMETHOD(npc::HandleIterator, GetHandle), "npc::Handle GetHandle()", asCALL_THISCALL);
static as::RegisterObjectType s_npc_HandleList("npc", "HandleList", 0x0, 0x1);
static as::RegisterObjectBehaviour s_npc_HandleList_factory("npc", "HandleList", asFUNCTION(CreateNpcHandleList), "HandleList@ f()", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_npc_HandleList_addref("npc", "HandleList", asMETHOD(wld::chr::HandleList, addRef), "void f()", asBEHAVE_ADDREF, asCALL_THISCALL);
static as::RegisterObjectBehaviour s_npc_HandleList_release("npc", "HandleList", asMETHOD(wld::chr::HandleList, release), "void f()", asBEHAVE_RELEASE, asCALL_THISCALL);
static as::RegisterObjectMethod s_npc_HandleList_begin("npc", "HandleList", asMETHOD(wld::chr::HandleList, begin), "HandleIterator begin()", asCALL_THISCALL);
static as::RegisterObjectMethod s_npc_HandleList_end("npc", "HandleList", asMETHOD(wld::chr::HandleList, end), "HandleIterator end()", asCALL_THISCALL);
static as::RegisterObjectMethod s_npc_HandleList_empty("npc", "HandleList", asMETHOD(wld::chr::HandleList, empty), "bool empty() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_npc_HandleList_size("npc", "HandleList", asMETHOD(wld::chr::HandleList, size), "as_s32 size() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_npc_HandleList_front("npc", "HandleList", asMETHOD(npc::HandleList, getFrontHandle), "npc::Handle front()", asCALL_THISCALL);
static as::RegisterObjectMethod s_npc_HandleList_back("npc", "HandleList", asMETHOD(npc::HandleList, getBackHandle), "npc::Handle back()", asCALL_THISCALL);
static as::RegisterGlobalFunction s_party_GetHandle("party", asFUNCTION(GetPartyHandle), "Handle GetHandle(const string& name)");
static as::RegisterObjectType s_party_HandleIterator("party", "HandleIterator", 0x10, 0x1f02);
static as::RegisterObjectBehaviour s_party_HandleIterator_construct("party", "HandleIterator", asFUNCTION(ConstructPartyHandleIterator), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_party_HandleIterator_destruct("party", "HandleIterator", asFUNCTION(DestructPartyHandleIterator), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_party_HandleIterator_opAssign("party", "HandleIterator", asMETHODPR(party::HandleIterator, operator=, (const party::HandleIterator&), party::HandleIterator&), "HandleIterator &opAssign(const HandleIterator &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_party_HandleIterator_opEquals("party", "HandleIterator", asMETHOD(wld::chr::HandleIterator, operator==), "bool opEquals(const HandleIterator &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_party_HandleIterator_opPreInc("party", "HandleIterator", asMETHODPR(wld::chr::HandleIterator, operator++, (), wld::chr::HandleIterator&), "HandleIterator &opPreInc()", asCALL_THISCALL);
static as::RegisterObjectMethod s_party_HandleIterator_opPostInc("party", "HandleIterator", asMETHODPR(wld::chr::HandleIterator, operator++, (int), wld::chr::HandleIterator&), "HandleIterator &opPostInc()", asCALL_THISCALL);
static as::RegisterObjectMethod s_party_HandleIterator_opPreDec("party", "HandleIterator", asMETHODPR(wld::chr::HandleIterator, operator--, (), wld::chr::HandleIterator&), "HandleIterator &opPreDec()", asCALL_THISCALL);
static as::RegisterObjectMethod s_party_HandleIterator_opPostDec("party", "HandleIterator", asMETHODPR(wld::chr::HandleIterator, operator--, (int), wld::chr::HandleIterator&), "HandleIterator &opPostDec()", asCALL_THISCALL);
static as::RegisterObjectMethod s_party_HandleIterator_GetHandle("party", "HandleIterator", asMETHOD(party::HandleIterator, GetHandle), "party::Handle GetHandle()", asCALL_THISCALL);
static as::RegisterObjectType s_party_HandleList("party", "HandleList", 0x0, 0x1);
static as::RegisterObjectBehaviour s_party_HandleList_factory("party", "HandleList", asFUNCTION(CreatePartyHandleList), "HandleList@ f()", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_party_HandleList_addref("party", "HandleList", asMETHOD(wld::chr::HandleList, addRef), "void f()", asBEHAVE_ADDREF, asCALL_THISCALL);
static as::RegisterObjectBehaviour s_party_HandleList_release("party", "HandleList", asMETHOD(wld::chr::HandleList, release), "void f()", asBEHAVE_RELEASE, asCALL_THISCALL);
static as::RegisterObjectMethod s_party_HandleList_begin("party", "HandleList", asMETHOD(wld::chr::HandleList, begin), "HandleIterator begin()", asCALL_THISCALL);
static as::RegisterObjectMethod s_party_HandleList_end("party", "HandleList", asMETHOD(wld::chr::HandleList, end), "HandleIterator end()", asCALL_THISCALL);
static as::RegisterObjectMethod s_party_HandleList_empty("party", "HandleList", asMETHOD(wld::chr::HandleList, empty), "bool empty() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_party_HandleList_size("party", "HandleList", asMETHOD(wld::chr::HandleList, size), "as_s32 size() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_party_HandleList_front("party", "HandleList", asMETHOD(party::HandleList, getFrontHandle), "party::Handle front()", asCALL_THISCALL);
static as::RegisterObjectMethod s_party_HandleList_back("party", "HandleList", asMETHOD(party::HandleList, getBackHandle), "party::Handle back()", asCALL_THISCALL);
static as::RegisterGlobalFunction s_item_GetHandle("item", asFUNCTION(GetItemHandle), "Handle GetHandle(const string& name)");
static as::RegisterObjectType s_item_HandleIterator("item", "HandleIterator", 0x10, 0x1f02);
static as::RegisterObjectBehaviour s_item_HandleIterator_construct("item", "HandleIterator", asFUNCTION(ConstructItemHandleIterator), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_item_HandleIterator_destruct("item", "HandleIterator", asFUNCTION(DestructItemHandleIterator), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_item_HandleIterator_opAssign("item", "HandleIterator", asMETHODPR(item::HandleIterator, operator=, (const item::HandleIterator&), item::HandleIterator&), "HandleIterator &opAssign(const HandleIterator &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_item_HandleIterator_opEquals("item", "HandleIterator", asMETHOD(wld::chr::HandleIterator, operator==), "bool opEquals(const HandleIterator &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_item_HandleIterator_opPreInc("item", "HandleIterator", asMETHODPR(wld::chr::HandleIterator, operator++, (), wld::chr::HandleIterator&), "HandleIterator &opPreInc()", asCALL_THISCALL);
static as::RegisterObjectMethod s_item_HandleIterator_opPostInc("item", "HandleIterator", asMETHODPR(wld::chr::HandleIterator, operator++, (int), wld::chr::HandleIterator&), "HandleIterator &opPostInc()", asCALL_THISCALL);
static as::RegisterObjectMethod s_item_HandleIterator_opPreDec("item", "HandleIterator", asMETHODPR(wld::chr::HandleIterator, operator--, (), wld::chr::HandleIterator&), "HandleIterator &opPreDec()", asCALL_THISCALL);
static as::RegisterObjectMethod s_item_HandleIterator_opPostDec("item", "HandleIterator", asMETHODPR(wld::chr::HandleIterator, operator--, (int), wld::chr::HandleIterator&), "HandleIterator &opPostDec()", asCALL_THISCALL);
static as::RegisterObjectMethod s_item_HandleIterator_GetHandle("item", "HandleIterator", asMETHOD(item::HandleIterator, GetHandle), "item::Handle GetHandle()", asCALL_THISCALL);
static as::RegisterObjectType s_item_HandleList("item", "HandleList", 0x0, 0x1);
static as::RegisterObjectBehaviour s_item_HandleList_factory("item", "HandleList", asFUNCTION(CreateItemHandleList), "HandleList@ f()", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_item_HandleList_addref("item", "HandleList", asMETHOD(wld::chr::HandleList, addRef), "void f()", asBEHAVE_ADDREF, asCALL_THISCALL);
static as::RegisterObjectBehaviour s_item_HandleList_release("item", "HandleList", asMETHOD(wld::chr::HandleList, release), "void f()", asBEHAVE_RELEASE, asCALL_THISCALL);
static as::RegisterObjectMethod s_item_HandleList_begin("item", "HandleList", asMETHOD(wld::chr::HandleList, begin), "HandleIterator begin()", asCALL_THISCALL);
static as::RegisterObjectMethod s_item_HandleList_end("item", "HandleList", asMETHOD(wld::chr::HandleList, end), "HandleIterator end()", asCALL_THISCALL);
static as::RegisterObjectMethod s_item_HandleList_empty("item", "HandleList", asMETHOD(wld::chr::HandleList, empty), "bool empty() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_item_HandleList_size("item", "HandleList", asMETHOD(wld::chr::HandleList, size), "as_s32 size() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_item_HandleList_front("item", "HandleList", asMETHOD(item::HandleList, getFrontHandle), "item::Handle front()", asCALL_THISCALL);
static as::RegisterObjectMethod s_item_HandleList_back("item", "HandleList", asMETHOD(item::HandleList, getBackHandle), "item::Handle back()", asCALL_THISCALL);
static as::RegisterGlobalFunction s_gmap_GetHandle("gmap", asFUNCTION(GetGmapHandle), "Handle GetHandle()");
static as::RegisterGlobalFunction s_mobj_GetHandle("mobj", asFUNCTION(GetMobjHandle), "Handle GetHandle(const string& name)");
static as::RegisterObjectType s_mobj_HandleIterator("mobj", "HandleIterator", 0x10, 0x1f02);
static as::RegisterObjectBehaviour s_mobj_HandleIterator_construct("mobj", "HandleIterator", asFUNCTION(ConstructMobjHandleIterator), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_mobj_HandleIterator_destruct("mobj", "HandleIterator", asFUNCTION(DestructMobjHandleIterator), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_mobj_HandleIterator_opAssign("mobj", "HandleIterator", asMETHODPR(mobj::HandleIterator, operator=, (const mobj::HandleIterator&), mobj::HandleIterator&), "HandleIterator &opAssign(const HandleIterator &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_mobj_HandleIterator_opEquals("mobj", "HandleIterator", asMETHOD(wld::chr::HandleIterator, operator==), "bool opEquals(const HandleIterator &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_mobj_HandleIterator_opPreInc("mobj", "HandleIterator", asMETHODPR(wld::chr::HandleIterator, operator++, (), wld::chr::HandleIterator&), "HandleIterator &opPreInc()", asCALL_THISCALL);
static as::RegisterObjectMethod s_mobj_HandleIterator_opPostInc("mobj", "HandleIterator", asMETHODPR(wld::chr::HandleIterator, operator++, (int), wld::chr::HandleIterator&), "HandleIterator &opPostInc()", asCALL_THISCALL);
static as::RegisterObjectMethod s_mobj_HandleIterator_opPreDec("mobj", "HandleIterator", asMETHODPR(wld::chr::HandleIterator, operator--, (), wld::chr::HandleIterator&), "HandleIterator &opPreDec()", asCALL_THISCALL);
static as::RegisterObjectMethod s_mobj_HandleIterator_opPostDec("mobj", "HandleIterator", asMETHODPR(wld::chr::HandleIterator, operator--, (int), wld::chr::HandleIterator&), "HandleIterator &opPostDec()", asCALL_THISCALL);
static as::RegisterObjectMethod s_mobj_HandleIterator_GetHandle("mobj", "HandleIterator", asMETHOD(mobj::HandleIterator, GetHandle), "mobj::Handle GetHandle()", asCALL_THISCALL);
static as::RegisterObjectType s_mobj_HandleList("mobj", "HandleList", 0x0, 0x1);
static as::RegisterObjectBehaviour s_mobj_HandleList_factory("mobj", "HandleList", asFUNCTION(CreateMobjHandleList), "HandleList@ f()", asBEHAVE_FACTORY, asCALL_CDECL);
static as::RegisterObjectBehaviour s_mobj_HandleList_addref("mobj", "HandleList", asMETHOD(wld::chr::HandleList, addRef), "void f()", asBEHAVE_ADDREF, asCALL_THISCALL);
static as::RegisterObjectBehaviour s_mobj_HandleList_release("mobj", "HandleList", asMETHOD(wld::chr::HandleList, release), "void f()", asBEHAVE_RELEASE, asCALL_THISCALL);
static as::RegisterObjectMethod s_mobj_HandleList_begin("mobj", "HandleList", asMETHOD(wld::chr::HandleList, begin), "HandleIterator begin()", asCALL_THISCALL);
static as::RegisterObjectMethod s_mobj_HandleList_end("mobj", "HandleList", asMETHOD(wld::chr::HandleList, end), "HandleIterator end()", asCALL_THISCALL);
static as::RegisterObjectMethod s_mobj_HandleList_empty("mobj", "HandleList", asMETHOD(wld::chr::HandleList, empty), "bool empty() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_mobj_HandleList_size("mobj", "HandleList", asMETHOD(wld::chr::HandleList, size), "as_s32 size() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_mobj_HandleList_front("mobj", "HandleList", asMETHOD(mobj::HandleList, getFrontHandle), "mobj::Handle front()", asCALL_THISCALL);
static as::RegisterObjectMethod s_mobj_HandleList_back("mobj", "HandleList", asMETHOD(mobj::HandleList, getBackHandle), "mobj::Handle back()", asCALL_THISCALL);
static as::RegisterGlobalProperty s_EventWalkSpeed("chr", "float EventWalkSpeed", &EventWalkSpeed);
static as::RegisterGlobalProperty s_EventDashSpeed("chr", "float EventDashSpeed", &EventDashSpeed);
static as::RegisterGlobalProperty s_ROTATE_XYZ("chr", "const as_s32 ROTATE_XYZ", &ROTATE_XYZ);
static as::RegisterGlobalProperty s_ROTATE_ZYX("chr", "const as_s32 ROTATE_ZYX", &ROTATE_ZYX);
static as::RegisterGlobalProperty s_ROTATE_YXZ("chr", "const as_s32 ROTATE_YXZ", &ROTATE_YXZ);
static as::RegisterGlobalProperty s_ROTATE_ZXY("chr", "const as_s32 ROTATE_ZXY", &ROTATE_ZXY);
static as::RegisterGlobalProperty s_STATUS_GROUND("chr", "const as_s32 STATUS_GROUND", &STATUS_GROUND);
static as::RegisterGlobalProperty s_STATUS_JUMP("chr", "const as_s32 STATUS_JUMP", &STATUS_JUMP);
static as::RegisterGlobalProperty s_STATUS_FALL("chr", "const as_s32 STATUS_FALL", &STATUS_FALL);
static as::RegisterGlobalProperty s_STATUS_TALKABLE("chr", "const as_s32 STATUS_TALKABLE", &STATUS_TALKABLE);
static as::RegisterGlobalProperty s_STATUS_TALKING("chr", "const as_s32 STATUS_TALKING", &STATUS_TALKING);
static as::RegisterGlobalProperty s_STATUS_EXIT("chr", "const as_s32 STATUS_EXIT", &STATUS_EXIT);
static as::RegisterGlobalProperty s_STATUS_MUTEKI("chr", "const as_s32 STATUS_MUTEKI", &STATUS_MUTEKI);
static as::RegisterGlobalProperty s_STATUS_FLOAT("chr", "const as_s32 STATUS_FLOAT", &STATUS_FLOAT);
static as::RegisterGlobalProperty s_STATUS_NO_EFFECT("chr", "const as_s32 STATUS_NO_EFFECT", &STATUS_NO_EFFECT);
static as::RegisterGlobalProperty s_STATUS_NO_TOUCH("chr", "const as_s32 STATUS_NO_TOUCH", &STATUS_NO_TOUCH);
static as::RegisterGlobalProperty s_STATUS_NO_HITMAP("chr", "const as_s32 STATUS_NO_HITMAP", &STATUS_NO_HITMAP);
static as::RegisterGlobalProperty s_STATUS_CHECK_MOBJ("chr", "const as_s32 STATUS_CHECK_MOBJ", &STATUS_CHECK_MOBJ);
static as::RegisterGlobalProperty s_STATUS_NO_PINCH("chr", "const as_s32 STATUS_NO_PINCH", &STATUS_NO_PINCH);
static as::RegisterGlobalProperty s_STATUS_NO_CTRL("chr", "const as_s32 STATUS_NO_CTRL", &STATUS_NO_CTRL);
static as::RegisterGlobalProperty s_STATUS_FIX_ROT("chr", "const as_s32 STATUS_FIX_ROT", &STATUS_FIX_ROT);
static as::RegisterGlobalProperty s_STATUS_FIX_TRANS("chr", "const as_s32 STATUS_FIX_TRANS", &STATUS_FIX_TRANS);
static as::RegisterGlobalProperty s_STATUS_FIX_SRT("chr", "const as_s32 STATUS_FIX_SRT", &STATUS_FIX_SRT);
static as::RegisterGlobalProperty s_ATTR_KAKURE_BLOCK("chr", "const as_s32 ATTR_KAKURE_BLOCK", &ATTR_KAKURE_BLOCK);
static as::RegisterGlobalProperty s_ATTR_MATERIAL_HARD("chr", "const as_s32 ATTR_MATERIAL_HARD", &ATTR_MATERIAL_HARD);
static as::RegisterGlobalProperty s_ATTR_MATERIAL_VERY_HARD("chr", "const as_s32 ATTR_MATERIAL_VERY_HARD", &ATTR_MATERIAL_VERY_HARD);
static as::RegisterGlobalProperty s_ATTR_MATERIAL_WOOD("chr", "const as_s32 ATTR_MATERIAL_WOOD", &ATTR_MATERIAL_WOOD);
static as::RegisterGlobalProperty s_ATTR_MATERIAL_METAL("chr", "const as_s32 ATTR_MATERIAL_METAL", &ATTR_MATERIAL_METAL);
static as::RegisterGlobalProperty s_ATTR_MATERIAL_WATER("chr", "const as_s32 ATTR_MATERIAL_WATER", &ATTR_MATERIAL_WATER);
static as::RegisterGlobalProperty s_ATTR_MATERIAL_GRASS("chr", "const as_s32 ATTR_MATERIAL_GRASS", &ATTR_MATERIAL_GRASS);
static as::RegisterGlobalProperty s_ATTR_MATERIAL_BUSH("chr", "const as_s32 ATTR_MATERIAL_BUSH", &ATTR_MATERIAL_BUSH);
static as::RegisterGlobalProperty s_ATTR_MATERIAL_STONE("chr", "const as_s32 ATTR_MATERIAL_STONE", &ATTR_MATERIAL_STONE);
static as::RegisterGlobalProperty s_ATTR_NO_KUSYA("chr", "const as_s32 ATTR_NO_KUSYA", &ATTR_NO_KUSYA);
static as::RegisterGlobalProperty s_ATTR_FAST_MOVE("chr", "const as_s32 ATTR_FAST_MOVE", &ATTR_FAST_MOVE);
static as::RegisterGlobalProperty s_ATTR_MOVE_SPEED_UNLIMITED("chr", "const as_s32 ATTR_MOVE_SPEED_UNLIMITED", &ATTR_MOVE_SPEED_UNLIMITED);
static as::RegisterGlobalProperty s_ATTR_MATERIAL_TAPE("chr", "const as_s32 ATTR_MATERIAL_TAPE", &ATTR_MATERIAL_TAPE);
static as::RegisterGlobalProperty s_ATTR_NO_ROTATE_HIT("chr", "const as_s32 ATTR_NO_ROTATE_HIT", &ATTR_NO_ROTATE_HIT);
static as::RegisterGlobalProperty s_HIT_MAP("chr", "const as_s32 HIT_MAP", &HIT_MAP);
static as::RegisterGlobalProperty s_HIT_MAP_WALL("chr", "const as_s32 HIT_MAP_WALL", &HIT_MAP_WALL);
static as::RegisterGlobalProperty s_HIT_MAP_CEILING("chr", "const as_s32 HIT_MAP_CEILING", &HIT_MAP_CEILING);
static as::RegisterGlobalProperty s_PeraType_Nothing("chr", "const as_s32 PeraType_Nothing", &PeraType_Nothing);
static as::RegisterGlobalProperty s_PeraType_Normal("chr", "const as_s32 PeraType_Normal", &PeraType_Normal);
static as::RegisterGlobalProperty s_PeraType_HaveBackModel("chr", "const as_s32 PeraType_HaveBackModel", &PeraType_HaveBackModel);
static as::RegisterGlobalProperty s_PeraType_NoFlip("chr", "const as_s32 PeraType_NoFlip", &PeraType_NoFlip);
static as::RegisterGlobalProperty s_PeraType_FixFront("chr", "const as_s32 PeraType_FixFront", &PeraType_FixFront);
static as::RegisterGlobalProperty s_PeraType_3D("chr", "const as_s32 PeraType_3D", &PeraType_3D);
static as::RegisterGlobalProperty s_PeraType_PaperMode("chr", "const as_s32 PeraType_PaperMode", &PeraType_PaperMode);
static as::RegisterGlobalProperty s_PeraType_Hammer("chr", "const as_s32 PeraType_Hammer", &PeraType_Hammer);
static as::RegisterGlobalProperty s_PeraType_DotMode("chr", "const as_s32 PeraType_DotMode", &PeraType_DotMode);
static as::RegisterGlobalProperty s_PeraType_NoFlip_ForPeraDirCheck("chr", "const as_s32 PeraType_NoFlip_ForPeraDirCheck", &PeraType_NoFlip_ForPeraDirCheck);
static as::RegisterGlobalProperty s_LOOK_LEFT("chr", "const as_s32 LOOK_LEFT", &LOOK_LEFT);
static as::RegisterGlobalProperty s_LOOK_RIGHT("chr", "const as_s32 LOOK_RIGHT", &LOOK_RIGHT);
static as::RegisterGlobalProperty s_LOOK_LEFT_BACK("chr", "const as_s32 LOOK_LEFT_BACK", &LOOK_LEFT_BACK);
static as::RegisterGlobalProperty s_LOOK_RIGHT_BACK("chr", "const as_s32 LOOK_RIGHT_BACK", &LOOK_RIGHT_BACK);
static as::RegisterGlobalProperty s_LOOK_FRONT("chr", "const as_s32 LOOK_FRONT", &LOOK_FRONT);
static as::RegisterGlobalProperty s_LOOK_BACK("chr", "const as_s32 LOOK_BACK", &LOOK_BACK);
static as::RegisterGlobalProperty s_HIT_MOVE_REACTION_STOP("chr", "const as_s32 HIT_MOVE_REACTION_STOP", &HIT_MOVE_REACTION_STOP);
static as::RegisterGlobalProperty s_HIT_MOVE_REACTION_SLIDE("chr", "const as_s32 HIT_MOVE_REACTION_SLIDE", &HIT_MOVE_REACTION_SLIDE);
static as::RegisterGlobalProperty s_HIT_MOVE_REACTION_REFLECT("chr", "const as_s32 HIT_MOVE_REACTION_REFLECT", &HIT_MOVE_REACTION_REFLECT);
static as::RegisterGlobalProperty s_SPEED_CONST("chr", "const as_s32 SPEED_CONST", &SPEED_CONST);
static as::RegisterGlobalProperty s_SPEED_ACCEL("chr", "const as_s32 SPEED_ACCEL", &SPEED_ACCEL);
static as::RegisterGlobalProperty s_SPEED_DECEL("chr", "const as_s32 SPEED_DECEL", &SPEED_DECEL);
static as::RegisterGlobalProperty s_ShapeAACylinder("chr", "const as_s32 ShapeAACylinder", &ShapeAACylinder);
static as::RegisterGlobalProperty s_ShapeYAOBB("chr", "const as_s32 ShapeYAOBB", &ShapeYAOBB);
static as::RegisterGlobalProperty s_ShapeOBB("chr", "const as_s32 ShapeOBB", &ShapeOBB);
static as::RegisterGlobalProperty s_ShapeSphere("chr", "const as_s32 ShapeSphere", &ShapeSphere);
static as::RegisterGlobalProperty s_ShapeAABB("chr", "const as_s32 ShapeAABB", &ShapeAABB);
static as::RegisterGlobalProperty s_ShapeAAEllipse("chr", "const as_s32 ShapeAAEllipse", &ShapeAAEllipse);
static as::RegisterGlobalProperty s_ShapeSegment("chr", "const as_s32 ShapeSegment", &ShapeSegment);
static as::RegisterGlobalProperty s_CorrectNone("chr", "const as_s32 CorrectNone", &CorrectNone);
static as::RegisterGlobalProperty s_CorrectTight("chr", "const as_s32 CorrectTight", &CorrectTight);
static as::RegisterGlobalProperty s_CorrectLoose("chr", "const as_s32 CorrectLoose", &CorrectLoose);
static as::RegisterGlobalProperty s_CorrectKanban("chr", "const as_s32 CorrectKanban", &CorrectKanban);
static as::RegisterGlobalProperty s_CorrectParty("chr", "const as_s32 CorrectParty", &CorrectParty);
static as::RegisterGlobalProperty s_CHECK_FLG_PLAYER_BODY("chr", "const as_s32 CHECK_FLG_PLAYER_BODY", &CHECK_FLG_PLAYER_BODY);
static as::RegisterGlobalProperty s_CHECK_FLG_PLAYER_JUMP("chr", "const as_s32 CHECK_FLG_PLAYER_JUMP", &CHECK_FLG_PLAYER_JUMP);
static as::RegisterGlobalProperty s_CHECK_FLG_PLAYER_ACCESS("chr", "const as_s32 CHECK_FLG_PLAYER_ACCESS", &CHECK_FLG_PLAYER_ACCESS);
static as::RegisterGlobalProperty s_CHECK_FLG_PLAYER_FRONT_ACCESS("chr", "const as_s32 CHECK_FLG_PLAYER_FRONT_ACCESS", &CHECK_FLG_PLAYER_FRONT_ACCESS);
static as::RegisterGlobalProperty s_CHECK_FLG_PLAYER_TOUCH_ACCESS("chr", "const as_s32 CHECK_FLG_PLAYER_TOUCH_ACCESS", &CHECK_FLG_PLAYER_TOUCH_ACCESS);
static as::RegisterGlobalProperty s_CHECK_FLG_PLAYER_FOOT_ACCESS("chr", "const as_s32 CHECK_FLG_PLAYER_FOOT_ACCESS", &CHECK_FLG_PLAYER_FOOT_ACCESS);
static as::RegisterGlobalProperty s_CHECK_FLG_PLAYER_PUSH("chr", "const as_s32 CHECK_FLG_PLAYER_PUSH", &CHECK_FLG_PLAYER_PUSH);
static as::RegisterGlobalProperty s_CHECK_FLG_HAMMER("chr", "const as_s32 CHECK_FLG_HAMMER", &CHECK_FLG_HAMMER);
static as::RegisterGlobalProperty s_CHECK_FLG_HAMMER_IMPACT_RANGE("chr", "const as_s32 CHECK_FLG_HAMMER_IMPACT_RANGE", &CHECK_FLG_HAMMER_IMPACT_RANGE);
static as::RegisterGlobalProperty s_CHECK_FLG_HAMMER_SHAKE_RANGE("chr", "const as_s32 CHECK_FLG_HAMMER_SHAKE_RANGE", &CHECK_FLG_HAMMER_SHAKE_RANGE);
static as::RegisterGlobalProperty s_CHECK_FLG_HAMMER_FRONT("chr", "const as_s32 CHECK_FLG_HAMMER_FRONT", &CHECK_FLG_HAMMER_FRONT);
static as::RegisterGlobalProperty s_CHECK_FLG_SOFT_ENCOUNT("chr", "const as_s32 CHECK_FLG_SOFT_ENCOUNT", &CHECK_FLG_SOFT_ENCOUNT);
static as::RegisterGlobalProperty s_CHECK_FLG_PLAYER_JUMP_ADVANTAGE("chr", "const as_s32 CHECK_FLG_PLAYER_JUMP_ADVANTAGE", &CHECK_FLG_PLAYER_JUMP_ADVANTAGE);
static as::RegisterGlobalProperty s_CHECK_FLG_HAMMER_DISABLE_SWING("chr", "const as_s32 CHECK_FLG_HAMMER_DISABLE_SWING", &CHECK_FLG_HAMMER_DISABLE_SWING);
static as::RegisterGlobalProperty s_CHECK_FLG_LOCKED("chr", "const as_s32 CHECK_FLG_LOCKED", &CHECK_FLG_LOCKED);
static as::RegisterGlobalProperty s_CHECK_FLG_SKIP_PLAYER("chr", "const as_s32 CHECK_FLG_SKIP_PLAYER", &CHECK_FLG_SKIP_PLAYER);
static as::RegisterGlobalProperty s_CHECK_FLG_PLAYER_ACCESS_NO_RIDE("chr", "const as_s32 CHECK_FLG_PLAYER_ACCESS_NO_RIDE", &CHECK_FLG_PLAYER_ACCESS_NO_RIDE);
static as::RegisterGlobalProperty s_CHECK_FLG_BLOCK_PLAYER_JUMP_OVER("chr", "const as_s32 CHECK_FLG_BLOCK_PLAYER_JUMP_OVER", &CHECK_FLG_BLOCK_PLAYER_JUMP_OVER);
static as::RegisterGlobalProperty s_AffectType_Normal("chr", "const as_s32 AffectType_Normal", &AffectType_Normal);
static as::RegisterGlobalProperty s_AffectType_Joy("chr", "const as_s32 AffectType_Joy", &AffectType_Joy);
static as::RegisterGlobalProperty s_AffectType_Panic("chr", "const as_s32 AffectType_Panic", &AffectType_Panic);
static as::RegisterGlobalProperty s_AffectType_Terror("chr", "const as_s32 AffectType_Terror", &AffectType_Terror);
static as::RegisterGlobalProperty s_AffectType_Anger("chr", "const as_s32 AffectType_Anger", &AffectType_Anger);
static as::RegisterGlobalProperty s_AffectType_Sad("chr", "const as_s32 AffectType_Sad", &AffectType_Sad);
static as::RegisterGlobalProperty s_AffectType_Surprise("chr", "const as_s32 AffectType_Surprise", &AffectType_Surprise);
static as::RegisterGlobalProperty s_AffectType_Trouble("chr", "const as_s32 AffectType_Trouble", &AffectType_Trouble);
static as::RegisterGlobalProperty s_AffectType_SlantedEyes("chr", "const as_s32 AffectType_SlantedEyes", &AffectType_SlantedEyes);
static as::RegisterGlobalProperty s_AffectType_DroopingEyes("chr", "const as_s32 AffectType_DroopingEyes", &AffectType_DroopingEyes);
static as::RegisterGlobalProperty s_ActionBalloonType_No("chr", "const as_s32 ActionBalloonType_No", &ActionBalloonType_No);
static as::RegisterGlobalProperty s_ActionBalloonType_access("chr", "const as_s32 ActionBalloonType_access", &ActionBalloonType_access);
static as::RegisterGlobalProperty s_ActionBalloonType_talk("chr", "const as_s32 ActionBalloonType_talk", &ActionBalloonType_talk);
static as::RegisterGlobalProperty s_ActionBalloonType_tear_off("chr", "const as_s32 ActionBalloonType_tear_off", &ActionBalloonType_tear_off);
static as::RegisterGlobalProperty s_ActionBalloonType_pull("chr", "const as_s32 ActionBalloonType_pull", &ActionBalloonType_pull);
static as::RegisterGlobalProperty s_ActionBalloonType_open("chr", "const as_s32 ActionBalloonType_open", &ActionBalloonType_open);
static as::RegisterGlobalProperty s_ActionBalloonType_close("chr", "const as_s32 ActionBalloonType_close", &ActionBalloonType_close);
static as::RegisterGlobalProperty s_ActionBalloonType_read("chr", "const as_s32 ActionBalloonType_read", &ActionBalloonType_read);
static as::RegisterGlobalProperty s_ActionBalloonType_in("chr", "const as_s32 ActionBalloonType_in", &ActionBalloonType_in);
static as::RegisterGlobalProperty s_ActionBalloonType_ride("chr", "const as_s32 ActionBalloonType_ride", &ActionBalloonType_ride);
static as::RegisterGlobalProperty s_ActionBalloonType_push("chr", "const as_s32 ActionBalloonType_push", &ActionBalloonType_push);
static as::RegisterGlobalProperty s_ActionBalloonType_shipmode("chr", "const as_s32 ActionBalloonType_shipmode", &ActionBalloonType_shipmode);
static as::RegisterGlobalProperty s_ActionBalloonType_shipmode_cancel("chr", "const as_s32 ActionBalloonType_shipmode_cancel", &ActionBalloonType_shipmode_cancel);
static as::RegisterGlobalProperty s_ActionBalloonType_planemode("chr", "const as_s32 ActionBalloonType_planemode", &ActionBalloonType_planemode);
static as::RegisterGlobalProperty s_ActionBalloonType_play("chr", "const as_s32 ActionBalloonType_play", &ActionBalloonType_play);
static as::RegisterGlobalProperty s_ActionBalloonType_put("chr", "const as_s32 ActionBalloonType_put", &ActionBalloonType_put);
static as::RegisterGlobalProperty s_ActionBalloonType_get("chr", "const as_s32 ActionBalloonType_get", &ActionBalloonType_get);
static as::RegisterGlobalProperty s_ActionBalloonType_drink("chr", "const as_s32 ActionBalloonType_drink", &ActionBalloonType_drink);
static as::RegisterGlobalProperty s_ActionBalloonType_monosiri_only("chr", "const as_s32 ActionBalloonType_monosiri_only", &ActionBalloonType_monosiri_only);
static as::RegisterGlobalProperty s_ActionBalloonType_rest("chr", "const as_s32 ActionBalloonType_rest", &ActionBalloonType_rest);
static as::RegisterGlobalProperty s_BalloonDir_Normal("chr", "const as_s32 BalloonDir_Normal", &BalloonDir_Normal);
static as::RegisterGlobalProperty s_BalloonDir_Left("chr", "const as_s32 BalloonDir_Left", &BalloonDir_Left);
static as::RegisterGlobalProperty s_BalloonDir_Right("chr", "const as_s32 BalloonDir_Right", &BalloonDir_Right);
static as::RegisterGlobalProperty s_AccessType_Auto("chr", "const as_s32 AccessType_Auto", &AccessType_Auto);
static as::RegisterGlobalProperty s_AccessType_Normal("chr", "const as_s32 AccessType_Normal", &AccessType_Normal);
static as::RegisterGlobalProperty s_AccessType_Talk("chr", "const as_s32 AccessType_Talk", &AccessType_Talk);
static as::RegisterGlobalProperty s_AccessType_MonosiriOnly("chr", "const as_s32 AccessType_MonosiriOnly", &AccessType_MonosiriOnly);
static as::RegisterGlobalProperty s_PullDir_Auto("chr", "const as_s32 PullDir_Auto", &PullDir_Auto);
static as::RegisterGlobalProperty s_PullDir_Side("chr", "const as_s32 PullDir_Side", &PullDir_Side);
static as::RegisterGlobalProperty s_PullDir_Down("chr", "const as_s32 PullDir_Down", &PullDir_Down);
static as::RegisterGlobalProperty s_PullDir_Up("chr", "const as_s32 PullDir_Up", &PullDir_Up);
static as::RegisterGlobalFunction s_chr_EnableWind("chr", asFUNCTION(EnableWind), "void EnableWind( Handle handle, float fade_msec )");
static as::RegisterGlobalFunction s_chr_DisableWind("chr", asFUNCTION(DisableWind), "void DisableWind( Handle handle, float fade_msec )");
static as::RegisterGlobalFunction s_chr_SetWindRotType("chr", asFUNCTION(SetWindRotType), "void SetWindRotType( Handle handle, const string& rot_type )");
static as::RegisterGlobalFunction s_chr_SetWindRotSpeed("chr", asFUNCTION(SetWindRotSpeed), "void SetWindRotSpeed( Handle handle, float speed )");
static as::RegisterGlobalFunction s_chr_SetWindRotScale("chr", asFUNCTION(SetWindRotScale), "void SetWindRotScale( Handle handle, float scale )");
static as::RegisterGlobalFunction s_chr_SetSystemFlag("chr", asFUNCTION(SetSystemFlag), "void SetSystemFlag( Handle handle, int flag )");
static as::RegisterGlobalFunction s_chr_IsMobj("chr", asFUNCTION(IsMobj), "bool IsMobj(Handle handle)");
static as::RegisterGlobalFunction s_chr_IsPlayer("chr", asFUNCTION(IsPlayer), "bool IsPlayer(Handle handle)");
static as::RegisterGlobalFunction s_chr_IsNpc("chr", asFUNCTION(IsNpc), "bool IsNpc(Handle handle)");
static as::RegisterGlobalFunction s_chr_IsItem("chr", asFUNCTION(IsItem), "bool IsItem(Handle handle)");
