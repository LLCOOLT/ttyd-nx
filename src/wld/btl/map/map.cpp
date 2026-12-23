// The battle map (wld::btl::map::Map).

#include "wld/btl/map/map.h"

#include <cstdio>
#include <cstring>

#include "collision/hit/shape_obj_manager.h"
#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "wld/base/model.h"
#include "wld/btl/map/state.h"
#include "wld/manager.h"
#include "wld/res/manager.h"
#include "wld/res/res_script.h"

// Kept (possibly original): instantiated here, the file that has the code in main.
template class wld::base::StateManager<wld::btl::map::Map, wld::btl::map::MapStateId>;

namespace wld {
namespace btl {
namespace map {

namespace {

struct MatchBoneIndex {
    s32 m_Index;
    bool operator()(const gfx::lct::Locator& locator) const { return locator.m_BoneIndex == m_Index; }
};

// The locator of the model's group `name`: the one on the bone if there is one, else one made
// for it; null when the model has no such bone or no render object.
// FAKE: always_inline: main inlines it into both showGrp and hideGrp.
__attribute__((always_inline)) inline gfx::lct::Locator* FindGrpLocator(Map* map, const char* name) {
    gfx::lct::Locator* locator = nullptr;
    if (gfx::models::DefaultObj* obj = map->m_ModelLoads.m_Model->getCurrentObj()) {
        gfx::lct::Manager* locators = obj->m_Locators;
        s32 boneIndex = gfx::lct::FindBoneIndex(locators->m_Skeleton, name);
        gfx::lct::LocatorList::iterator it =
            std::find_if(locators->m_Locators.begin(), locators->m_Locators.end(), MatchBoneIndex{boneIndex});
        if (it != locators->m_Locators.end()) {
            locator = &*it;
        }
    }
    if (locator == nullptr) {
        if (gfx::models::DefaultObj* obj = map->m_ModelLoads.m_Model->getCurrentObj()) {
            if (obj->m_Locators->findBoneIndex(name) >= 0) {
                locator = map->m_ModelLoads.m_Model->getObj()->m_Locators->find(name);
            }
        }
    }
    return locator;
}

}  // namespace

// The members after the state manager start empty.
// 0x71007a8210
// FAKE: noinline: main calls it from BattleWork::init.
__attribute__((noinline)) Map::Map(Manager* manager, void* group)
    : MapBase(reinterpret_cast<chr::Owner*>(manager)), m_Group(group), m_StateManager(this), m_ModelName(""), m_InitDone(false), m_IsSub(false) {}

// 0x71007a8358 (the deleting destructor 0x71007a8718 follows it)
Map::~Map() {
    if (m_ScriptRes.get() != nullptr) {
        g_Wld->m_ResManager->release(res::ResHandle(m_ScriptRes.get()));
    }
    // m_ModelName, m_ActionFuncs, m_ScriptRes and m_StateManager are destroyed here, then
    // MapBase.
}

// 0x71007a875c
void Map::updateVisibility() {
    if (!m_UpdateEnabled) {
        return;
    }
    Chr::updateVisibility();
    m_ActionScripts.releaseEnded(1);
    m_StateManager.update();
}

// 0x71007a87b4
void Map::updateBefore() {
    if (m_UpdateEnabled) {
        Chr::updateBefore();
    }
}

// 0x71007a87c4
void Map::updateChildren() {
    if (m_UpdateEnabled) {
        Chr::updateChildren();
    }
}

// 0x71007a87d4
void Map::init(const char* name, const char* modelName, bool isSub) {
    m_IsSub = isSub;
    std::strcpy(m_Name, name);
    m_ModelName.assign(modelName);
    m_Direction.setPeraType(0);
    // FIXME: the shape is handed to the collision's shape manager as an object root.
    if (m_HitShape != nullptr) {
        g_Wld->m_ShapeObjManager->removeObj(reinterpret_cast<collision::object::ObjRoot*>(m_HitShape));
    }
    m_HitShape = nullptr;
    m_HitObject = nullptr;
    m_StateManager.change(MAP_STATE_INIT);
    m_UpdateEnabled = true;
}

// 0x71007a88b8
void Map::load() {
    if (m_ModelName == "") {
        return;
    }
    res::PushCategory(1);
    loadBattle(m_Name, "map/battle", m_ModelName.c_str(), nullptr);
    m_ModelLoads.resizeCh(2);
    m_BlendCh = 1;
    m_ModelLoads.m_Model.get()->disableSoundSignal(true, true);
    res::g_ResManager->popCategory();
}

// 0x71007a8a44
void Map::show() {
    m_Visible = true;
}

// 0x71007a8a50
void Map::hide() {
    m_Visible = false;
}

// 0x71007a8a58
void Map::loadScript() {
    if (m_ModelName == "") {
        return;
    }
    res::PushCategory(1);
    char path[0x80];
    std::sprintf(path, "contents:/script/wld/btl/map/btl_map_%s.bin", m_ModelName.c_str());
    m_ScriptRes = res::g_ResManager->load<res::ResScript>(path);
    res::g_ResManager->popCategory();
}

// 0x71007a8bbc
void Map::setupScript() {
    if (m_ScriptRes.get() == nullptr) {
        return;
    }
    setupActions(m_ScriptRes.getAs<res::ResScript>()->getScript());
}

// 0x71007a8cb8
void Map::setupActions(const as::ScriptHandle& script) {
    // FAKE: keeps &m_ActionFuncs[0] in x20 from the entry block so m_Funcs and
    // m_ActionFuncs[1].m_Started use it without CodeGenPrepare splitting m_Started offsets.
    chr::ScriptFunc* funcs = m_ActionFuncs;
    FAKE_VALUE(funcs);
    // Each function takes its own copy of the script's handle.
    as::ScriptHandle initScript(script.get());
    m_ActionFuncs[MAP_ACTION_INIT].set("init", "init", initScript, true, false, nullptr);
    as::ScriptHandle mainScript(script.get());
    m_ActionFuncs[MAP_ACTION_MAIN].set("main", "main", mainScript, true, false, nullptr);
    // The action table is the map's two functions (as Gmap::init's).
    m_ActionScripts.m_Owner.assign(this);
    m_ActionScripts.m_Funcs = funcs;
    m_ActionScripts.m_Num = MAP_ACTION_NUM;
    m_ActionScripts.m_Last = nullptr;
    m_ActionScripts.m_LastType = 0;
    m_ActionScripts.m_Stopped.reset();
    m_ActionScripts.m_Current.reset();
    m_ActionFuncs[MAP_ACTION_INIT].m_Context.reset();
    m_ActionFuncs[MAP_ACTION_INIT].m_Started = false;
    m_ActionFuncs[MAP_ACTION_MAIN].m_Context.reset();
    funcs[MAP_ACTION_MAIN].m_Started = false;
    // FAKE: main reads m_Num (and m_Funcs) again here and keeps this loop; without the clobber the
    // m_Num = MAP_ACTION_NUM store is forwarded and the loop is dropped.
    FAKE_CLOBBER();
    for (u32 i = MAP_ACTION_NUM; i < m_ActionScripts.m_Num; i++) {
        m_ActionScripts.m_Funcs[i].m_Context.reset();
        m_ActionScripts.m_Funcs[i].m_Started = false;
    }
    for (u32 i = 0; i < 16; i++) {
        m_ActionScripts.m_RunWords[i] = 0;
    }
}

// 0x71007a8f3c
void Map::showGrp(const char* name) {
    gfx::lct::Locator* locator = FindGrpLocator(this, name);
    if (locator == nullptr) {
        return;
    }
    if (!locator->m_IsVisible) {
        if (!locator->m_IsEnabled) {
            locator->m_IsEnabled = true;
        }
        locator->m_IsVisible = true;
    }
}

// 0x71007a90a4
void Map::hideGrp(const char* name) {
    gfx::lct::Locator* locator = FindGrpLocator(this, name);
    if (locator == nullptr) {
        return;
    }
    if (!locator->m_IsEnabled) {
        locator->m_IsEnabled = true;
    }
    locator->m_IsVisible = false;
}

// 0x71007a9200
void* Map::getDefaultParam() {
    return const_cast<chr::ChrType*>(GetStaticType());
}

}  // namespace map
}  // namespace btl
}  // namespace wld
