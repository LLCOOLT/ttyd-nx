// The script namespace `koopa`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"
#include "wld/fld/npc/npc.h"
#include "pouch/pouch.h"

#include "as/manager.h"
#include "collision/object/obj_root.h"
#include "collision/hit/shape_obj.h"
#include "wld/chr/manager.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/item/item.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/manager.h"
#include "wld/res/res_script.h"
#include <cstdio>
#include <functional>
#include <list>
#include <string>
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/item/manager.h"

using pouch::g_PouchData;

namespace as {
// FAKE: ContextHandle::get, inlined only at the link (src/as/handle/handle.cpp).
Context* GetContextAtLink(const ContextHandle& handle);
}  // namespace as

// The Koopa minigame's coins and score start at zero. In this file, away from the pouch, so that the
// link joins it with PouchData's constructor.
pouch::PouchData::KoopaWork::KoopaWork() : coin(0), score(0) {}

namespace {

/** The shape "." of the character's collision. */
inline collision::hit::ShapeObj* GetBodyShape(wld::chr::Chr* chr) {
    return chr->m_HitShape->FindShape(".");
}

/** Whether the spheres of two body shapes overlap. */
inline bool IsTouching(const collision::hit::ShapeObj* a, const collision::hit::ShapeObj* b) {
    f32 distSq = (b->m_BoundsCenter - a->m_BoundsCenter).LengthSquared();
    f32 radius = a->m_BoundsRadius + b->m_BoundsRadius;
    return distSq < radius * radius;
}

/** The characters of `chrs` that are set up and not being removed. */
template <typename T, typename List>
inline std::list<T*> GetLiveChrs(List& chrs) {
    std::list<T*> list;
    for (wld::chr::Chr& chr : chrs) {
        bool active = chr.m_ExistState != wld::chr::EXIST_STATE_REMOVED && chr.m_StateReady;
        if (active) {
            list.push_back(wld::chr::DynamicCast<T>(&chr));
        }
    }
    return list;
}

}  // namespace

/** The coins of Bowser's 2D stages. */
static s32 GetCoin() {
    as::Context::current()->done();
    return g_PouchData->koopaWork.coin;
}

/** Adds `num` coins; the count wraps at 100. */
static bool AddCoin(u32 num) {
    as::Context::current()->done();
    u8 coin = g_PouchData->koopaWork.coin + num;
    if (coin >= 100) {
        coin -= 100;
    }
    g_PouchData->koopaWork.coin = coin;
    return false;
}

/** Sets the coins of the Bowser stage. */
static void SetCoin(u32 num) {
    as::Context::current()->done();
    g_PouchData->koopaWork.coin = num;
}

/** The score of the Bowser stage. */
static s32 GetScore() {
    as::Context::current()->done();
    return g_PouchData->koopaWork.score;
}

/** Scores the koopa `handle` defeated: 300 points, on top of at most 10000. */
static void AddScore(wld::fld::npc::NpcHandle handle) {
    as::Context::current()->done();
    u32 score = g_PouchData->koopaWork.score;
    if (score >= 10000) {
        score = 10000;
    }
    g_PouchData->koopaWork.score = score + 300;
}

/** Sets the score of the Bowser stage. */
static void SetScore(u32 num) {
    as::Context::current()->done();
    g_PouchData->koopaWork.score = num;
}

/**
 * Every NPC and item whose body touches the body of the broken map object `break_mobj` runs the map script's
 * function "void <func>(void)" at once, in a context "MobjBreakReaction_npc_<name>" or
 * "MobjBreakReaction_item_<name>" (its own name) that holds the map object and the character.
 */
static void MobjBreakReaction(wld::fld::mobj::MobjHandle break_mobj, as::string func) {
    collision::hit::ShapeObj* mobjShape = GetBodyShape(break_mobj.get());
    wld::fld::gmap::Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap();
    wld::res::ResScript* res = gmap->m_ScriptRes.getAs<wld::res::ResScript>();
    as::ScriptHandle script = res->getScript();
    char decl[256];
    sprintf(decl, "void %s(void)", func.c_str());

    std::list<wld::fld::npc::Npc*> npcs = GetLiveChrs<wld::fld::npc::Npc>(wld::fld::g_Manager->m_NpcManager->m_ChrList);
    for (wld::fld::npc::Npc* npc : npcs) {
        if (npc->m_HitShape == nullptr || !IsTouching(mobjShape, GetBodyShape(npc))) {
            continue;
        }
        std::string reaction = std::string("MobjBreakReaction_npc_") + npc->m_Name;
        as::ContextHandle ctx = as::g_Manager->createNamedContext(reaction.c_str(), script, decl,
                                                                  0, wld::fld::RUN_CTRL_FIELD_ENV, as::CONTEXT_MAIN_THREAD);
        if (as::GetContextAtLink(ctx) != nullptr) {
            as::GetContextAtLink(ctx)->m_Mobj = break_mobj;
            as::GetContextAtLink(ctx)->m_Npc = wld::fld::npc::NpcHandle(npc);
            as::g_Manager->executeContext(ctx);
        }
    }

    std::list<wld::fld::item::Item*> items = GetLiveChrs<wld::fld::item::Item>(wld::fld::g_Manager->m_ItemManager->m_ChrList);
    for (wld::fld::item::Item* item : items) {
        if (item->m_HitShape == nullptr || !IsTouching(mobjShape, GetBodyShape(item))) {
            continue;
        }
        std::string reaction = std::string("MobjBreakReaction_item_") + item->m_Name;
        as::ContextHandle ctx = as::g_Manager->createNamedContext(reaction.c_str(), script, decl,
                                                                  0, wld::fld::RUN_CTRL_FIELD_ENV, as::CONTEXT_MAIN_THREAD);
        if (as::GetContextAtLink(ctx) != nullptr) {
            as::GetContextAtLink(ctx)->m_Mobj = break_mobj;
            as::GetContextAtLink(ctx)->m_Item = wld::fld::item::ItemHandle(item);
            as::g_Manager->executeContext(ctx);
        }
    }
    as::Context::current()->done();
}

/** The script API of namespace `koopa`. */
static as::RegisterGlobalFunction s_GetCoin("koopa", asFUNCTION(GetCoin), "int GetCoin()");
static as::RegisterGlobalFunction s_AddCoin("koopa", asFUNCTION(AddCoin), "bool AddCoin(u32 num)");
static as::RegisterGlobalFunction s_SetCoin("koopa", asFUNCTION(SetCoin), "void SetCoin(u32 num)");
static as::RegisterGlobalFunction s_GetScore("koopa", asFUNCTION(GetScore), "int GetScore()");
static as::RegisterGlobalFunction s_AddScore("koopa", asFUNCTION(AddScore), "void AddScore(npc::Handle handle)");
static as::RegisterGlobalFunction s_SetScore("koopa", asFUNCTION(SetScore), "void SetScore(u32 num)");
static as::RegisterGlobalFunction s_MobjBreakReaction("koopa", asFUNCTION(MobjBreakReaction), "void MobjBreakReaction(mobj::Handle break_mobj, string func)");
