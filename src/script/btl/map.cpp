// The script namespace `btl::map`: natives that move the battle stage's floor board and work on
// the groups (locators) and animations of the battle map's model.

#include <cstring>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "wld/base/model.h"
#include "wld/btl/battle.h"
#include "wld/btl/map/map.h"
#include "wld/btl/stage.h"
#include "wld/btl/ui/ui.h"

using namespace wld::btl;

// The number of objects of the stage.
static const s32 STAGE_OBJECT_NUM = 32;

// The battle map.
static inline map::Map* GetMap() {
    return g_BattleWork->m_MapManager->m_Main;
}

// The locator of group `name` of the map's model, or null.
static inline gfx::lct::Locator* FindGroup(map::Map* map, const char* name) {
    gfx::models::DefaultObj* obj = map->m_ModelLoads.m_Model->getCurrentObj();
    if (obj == nullptr) {
        return nullptr;
    }
    return obj->m_Locators->findLocator(name);
}

// Sets the position of the stage's floor boards.
// 0x7100844880
static void SetFloorBoardPosition(f32 x, f32 y, f32 z) {
    s32 idx = g_BattleWork->m_StageWork->findObject("floor");
    if (idx >= 0) {
        g_BattleWork->m_StageWork->m_Objects[idx].m_Position = math::Vec3(x, y, z) / wld::btl::ui::g_DispScale;
    }
    as::Context::current()->done();
}

// Sets the rotation of a group of the battle map's model.
// 0x71008449f0
static void SetGrpRotate(const as::string& name, f32 x, f32 y, f32 z) {
    map::Map* map = GetMap();
    if (gfx::lct::Locator* locator = FindGroup(map, name.c_str())) {
        auto* rot = locator->m_Rotate;
        rot->setX(x);
        rot->setY(y);
        rot->setZ(z);
    }
    as::Context::current()->done();
}

// Sets the size of a group of the battle map's model.
// 0x7100844be0
static void SetGrpScale(const as::string& name, f32 x, f32 y, f32 z) {
    map::Map* map = GetMap();
    if (gfx::lct::Locator* locator = FindGroup(map, name.c_str())) {
        auto* scale = locator->m_Scale;
        scale->setX(x);
        scale->setY(y);
        scale->setZ(z);
    }
    as::Context::current()->done();
}

// Shows a group of the battle map's model.
// 0x7100844dd0
static void ShowGrp(const as::string& name) {
    GetMap()->showGrp(name.c_str());
    as::Context::current()->done();
}

// Hides a group of the battle map's model.
// 0x7100844eb0
static void HideGrp(const as::string& name) {
    GetMap()->hideGrp(name.c_str());
    as::Context::current()->done();
}

// Fades the baked lighting of a material of the battle map to its second picture, by `rate` from 0
// to 1.
// 0x7100844f90
static void SetBakeFade(const as::string& name, f32 rate) {
    map::Map* map = GetMap();
    const char* str = name.c_str();
    if (gfx::models::DefaultObj* obj = map->m_ModelLoads.m_Model->getCurrentObj()) {
        obj->setBakeFade(str, rate);
    }
    as::Context::current()->done();
}

// Plays an animation of the battle map's model.
// 0x71008450c0
static void ChangeAnime(const as::string& name) {
    GetMap()->changeAnime(name.c_str(), 0, 0.0f, false, false);
    as::Context::current()->done();
}

static as::RegisterNamespace s_Namespace("btl::map");
static as::RegisterGlobalFunction s_SetFloorBoardPosition("btl::map", asFUNCTION(SetFloorBoardPosition), "void SetFloorBoardPosition(as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetGrpRotate("btl::map", asFUNCTION(SetGrpRotate), "void SetGrpRotate(const string& name, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetGrpScale("btl::map", asFUNCTION(SetGrpScale), "void SetGrpScale(const string& name, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_ShowGrp("btl::map", asFUNCTION(ShowGrp), "void ShowGrp(const string& name)");
static as::RegisterGlobalFunction s_HideGrp("btl::map", asFUNCTION(HideGrp), "void HideGrp(const string& name)");
static as::RegisterGlobalFunction s_SetBakeFade("btl::map", asFUNCTION(SetBakeFade), "void SetBakeFade(const string& name, as_f32 rate)");
static as::RegisterGlobalFunction s_ChangeAnime("btl::map", asFUNCTION(ChangeAnime), "void ChangeAnime(const string& name)");
