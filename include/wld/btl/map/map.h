#pragma once

// The battle map (RTTI wld::btl::map::Map, a wld::map::MapBase), its state machine (RTTI
// wld::btl::map::MapStateManager) and their manager (RTTI wld::btl::map::Manager, a wld::chr::Manager;
// BattleWork::init makes the "main" map and, when the set has one, the "sub" one).

#include <string>

#include "as/handle.h"
#include "types.h"
#include "wld/base/state.h"
#include "util/handle.h"
#include "wld/chr/chr.h"
#include "wld/chr/manager.h"
#include "wld/chr/script_func.h"
#include "wld/map/map_base.h"
#include "wld/res/res.h"

namespace wld {
namespace btl {

class BattleWork;

struct BgSetAttackData;

namespace map {

class Map;

/** The ids the MapStateManager constructor stores each state at. */
enum MapStateId {
    MAP_STATE_IDLE = 0,
    MAP_STATE_INIT = 1,
    MAP_STATE_MAIN = 2,
    MAP_STATE_NUM = 3,
};

/** The map's action scripts: "init" (run by the Init state) and "main" (run by the Main state). */
enum MapActionType {
    MAP_ACTION_INIT = 0,
    MAP_ACTION_MAIN = 1,
    MAP_ACTION_NUM = 2,
};

/** The state machine of the battle map (RTTI wld::btl::map::MapStateManager, 0x48 bytes). */
class MapStateManager : public base::StateManager<Map, MapStateId> {
public:
    explicit MapStateManager(Map* owner);
    ~MapStateManager() override;

    Map* m_Map;  // 0x40: the owner again
};
static_assert(sizeof(MapStateManager) == 0x48, "MapStateManager layout");
static_assert(offsetof(MapStateManager, m_Map) == 0x40, "MapStateManager layout");

/** The manager of the battle's maps (BattleWork + 0x12d8). */
class Manager : public chr::Manager {
public:
    /** `group` is the battle work (BattleWork::init). */
    explicit Manager(BattleWork* work);
    ~Manager() override;
    void update() override;
    void updateBefore() override;

    /**
     * Places the stage's map objects: the battle set's, then the stage's props for the pouch's stage set, the
     * lighting, and the level-up objects out of sight.
     */
    void entryStageMobjs(const BgSetAttackData* data);

    // The battle the maps belong to.
    BattleWork* m_BattleWork;  // 0x28
    Map* m_Main;    // 0x30
    Map* m_Sub;     // 0x38: "sub", or null
};
static_assert(sizeof(Manager) == 0x40, "Manager layout");
static_assert(offsetof(Manager, m_BattleWork) == 0x28, "Manager layout");
static_assert(offsetof(Manager, m_Sub) == 0x38, "Manager layout");

// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

/** A battle map. */
class Map : public wld::map::MapBase {
public:
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<Map, wld::map::MapBase>(); }

    /** A map of `manager`. */
    Map(Manager* manager, BattleWork* work);
    ~Map() override;
    void updateVisibility() override;
    void updateBefore() override;
    void* getDefaultParam() override;  // the type node (GetStaticType)
    void updateChildren() override;
    void show() override;
    void hide() override;

    /** Names the map, keeps its model and starts the Init state. */
    void init(const char* name, const char* modelName, bool isSub);
    /** Starts loading the model from "map/battle", then the map's script "btl_map_<model>.bin". */
    void load();
    void loadScript();
    /** Sets the actions up from the script once it is loaded. */
    void setupScript();
    void setupActions(const as::ScriptHandle& script);
    /** Show or hide the model's group `name` (btl::map ShowGrp, HideGrp). */
    void showGrp(const char* name);
    void hideGrp(const char* name);

    // The battle the map belongs to.
    BattleWork* m_BattleWork;  // 0xf38
    MapStateManager m_StateManager;  // 0xf40
    // The map's script ("contents:/script/wld/btl/map/btl_map_<model>.bin").
    res::ResHandle m_ScriptRes;  // 0xf88
    chr::ScriptFunc m_ActionFuncs[MAP_ACTION_NUM];  // 0xfa8
    // The model, under "map/battle"; empty for none.
    std::string m_ModelName;  // 0x1088
    bool m_InitDone;  // 0x10a0: set when the Init state is left
    bool m_IsSub;     // 0x10a1
    // Unknown: four halfwords the constructor sets to -1; nothing reads them.
    s16 m_Slots[4] = {-1, -1, -1, -1};  // 0x10a2
};

static_assert(offsetof(Map, m_StateManager) == 0xf40, "Map layout");
static_assert(offsetof(Map, m_ScriptRes) == 0xf88, "Map layout");
static_assert(offsetof(Map, m_ModelName) == 0x1088, "Map layout");
static_assert(offsetof(Map, m_InitDone) == 0x10a0, "Map layout");

/** A handle to a battle map (RTTI wld::btl::map::MapHandle). */
class MapHandle : public Handle<Map> {
public:
    MapHandle() {}
    /** Out of line in its own unit (src/wld/btl/map/map_handle.cpp), which keeps the vtable. */
    ~MapHandle() override;
};

}  // namespace map
}  // namespace btl
}  // namespace wld

// Instantiated in src/wld/btl/map/map.cpp.
extern template class wld::base::StateManager<wld::btl::map::Map, wld::btl::map::MapStateId>;
// Kept (possibly original): the node is instantiated in one file only (see wld::chr::StaticChrType).
extern template const wld::chr::ChrType* wld::chr::StaticChrType<wld::btl::map::Map, wld::map::MapBase>();
