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

// The koopa minigame's coins and score start at zero. Defined here, away from the pouch, so link
// time inlines it into PouchData's constructor after that unit merged its other zero stores.
pouch::PouchData::KoopaWork::KoopaWork() : coin(0), score(0) {}

namespace {

// The shape "." of the character's collision.
inline collision::hit::ShapeObj* GetBodyShape(wld::chr::Chr* chr) {
    return reinterpret_cast<collision::object::ObjRoot*>(chr->m_HitShape)->FindShape(".");
}

// Whether the spheres of two body shapes overlap.
inline bool IsTouching(const collision::hit::ShapeObj* a, const collision::hit::ShapeObj* b) {
    // FIXME: m_HitDistance (0xc0) is read as the shape's radius here.
    f32 radius = a->m_HitDistance + b->m_HitDistance;
    return (b->m_HitPos - a->m_HitPos).LengthSquared() < radius * radius;
}

// Starts the function `decl` of the map's script in the context `name` and runs it at once.
// `setup` gives the context the broken map object and the character it belongs to.
template <typename Setup>
inline void RunReaction(const std::string& name, const as::ScriptHandle& script, const char* decl, Setup setup) {
    as::Context* context = as::g_Manager->createNamedContext(name.c_str(), script, decl, 0, 0x10, 2).get();
    if (context == nullptr) {
        return;
    }
    setup(context);
    if (context->m_State == as::Context::STATE_RUNNING) {
        as::g_Manager->executeContext(context, false, std::function<void(as::Context*)>(), false);
    }
    as::g_Manager->executeInherited();
}

}  // namespace


static s32 GetCoin() {
    as::Context::current()->done();
    return g_PouchData->koopaWork.coin;
}

// Adds `num` coins; the count wraps at 100.
static bool AddCoin(u32 num) {
    as::Context::current()->done();
    u8 coin = g_PouchData->koopaWork.coin + num;
    if (coin >= 100) {
        coin -= 100;
    }
    g_PouchData->koopaWork.coin = coin;
    return false;
}

static void SetCoin(u32 num) {
    as::Context::current()->done();
    g_PouchData->koopaWork.coin = num;
}

static s32 GetScore() {
    as::Context::current()->done();
    return g_PouchData->koopaWork.score;
}

// Scores the koopa `handle` defeated: 300 points, on top of at most 10000.
static void AddScore(wld::fld::npc::NpcHandle handle) {
    as::Context::current()->done();
    u32 score = g_PouchData->koopaWork.score;
    if (score >= 10000) {
        score = 10000;
    }
    g_PouchData->koopaWork.score = score + 300;
}

static void SetScore(u32 num) {
    as::Context::current()->done();
    g_PouchData->koopaWork.score = num;
}

// 0x7100a23280
// Every NPC and item whose body touches the body of the broken map object `break_mobj` runs the
// map script's "MobjBreakReaction_npc_<func>" or "MobjBreakReaction_item_<func>" (the function
// "void <func>(void)") at once, with the map object and itself as the context's own.
static void MobjBreakReaction(wld::fld::mobj::MobjHandle break_mobj, as::string func) {
    collision::hit::ShapeObj* mobjShape = GetBodyShape(break_mobj.get());
    wld::fld::gmap::Gmap* gmap = wld::fld::g_Manager->m_GmapManager->getGmap();
    wld::res::ResScript* res = gmap->m_ScriptRes.getAs<wld::res::ResScript>();
    as::ScriptHandle script;
    if (res != nullptr) {
        script = res->m_Script;
    }
    const char* name = func.c_str();
    char decl[256];
    sprintf(decl, "void %s(void)", name);

    // The NPCs and items taking part, listed straight from the managers' characters (main has no
    // getChrList call here).
    std::list<wld::fld::npc::Npc*> npcs;
    for (wld::chr::Chr& chr : wld::fld::g_Manager->m_NpcManager->m_ChrList) {
        bool active = chr.m_ExistState != wld::chr::EXIST_STATE_REMOVED && chr.m_StateReady;
        if (active) {
            npcs.push_back(wld::chr::DynamicCast<wld::fld::npc::Npc>(&chr));
        }
    }
    for (wld::fld::npc::Npc* npc : npcs) {
        if (npc->m_HitShape == nullptr || !IsTouching(mobjShape, GetBodyShape(npc))) {
            continue;
        }
        std::string reaction = std::string("MobjBreakReaction_npc_") + name;
        RunReaction(reaction, script, decl, [&](as::Context* context) {
            context->m_Mobj = break_mobj;
            context->m_Npc = util::Handle<wld::fld::npc::Npc>(npc);
        });
    }

    std::list<wld::fld::item::Item*> items;
    for (wld::chr::Chr& chr : wld::fld::g_Manager->m_ItemManager->m_ChrList) {
        bool active = chr.m_ExistState != wld::chr::EXIST_STATE_REMOVED && chr.m_StateReady;
        if (active) {
            items.push_back(wld::chr::DynamicCast<wld::fld::item::Item>(&chr));
        }
    }
    for (wld::fld::item::Item* item : items) {
        if (item->m_HitShape == nullptr || !IsTouching(mobjShape, GetBodyShape(item))) {
            continue;
        }
        std::string reaction = std::string("MobjBreakReaction_item_") + name;
        RunReaction(reaction, script, decl, [&](as::Context* context) {
            context->m_Mobj = break_mobj;
            context->m_Item = wld::fld::item::ItemHandle(item);
        });
    }
    as::Context::current()->done();
}


// The script API of namespace `koopa`.
static as::RegisterGlobalFunction s_GetCoin("koopa", asFUNCTION(GetCoin), "int GetCoin()");
static as::RegisterGlobalFunction s_AddCoin("koopa", asFUNCTION(AddCoin), "bool AddCoin(u32 num)");
static as::RegisterGlobalFunction s_SetCoin("koopa", asFUNCTION(SetCoin), "void SetCoin(u32 num)");
static as::RegisterGlobalFunction s_GetScore("koopa", asFUNCTION(GetScore), "int GetScore()");
static as::RegisterGlobalFunction s_AddScore("koopa", asFUNCTION(AddScore), "void AddScore(npc::Handle handle)");
static as::RegisterGlobalFunction s_SetScore("koopa", asFUNCTION(SetScore), "void SetScore(u32 num)");
static as::RegisterGlobalFunction s_MobjBreakReaction("koopa", asFUNCTION(MobjBreakReaction), "void MobjBreakReaction(mobj::Handle break_mobj, string func)");
