#pragma once

// The battle map (RTTI wld::btl::map::Map, a wld::map::MapBase; vtable 0x7100ee1f78), its state
// machine (RTTI wld::btl::map::MapStateManager) and their manager (RTTI wld::btl::map::Manager,
// a wld::chr::Manager; BattleWork::init makes the "main" map and, when the set has one, the
// "sub" one).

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

struct BgSetAttackData;

namespace map {

class Map;

// The ids the MapStateManager constructor stores each state at.
enum MapStateId {
    MAP_STATE_IDLE = 0,
    MAP_STATE_INIT = 1,
    MAP_STATE_MAIN = 2,
    MAP_STATE_NUM = 3,
};

// The map's action scripts: "init" (run by the Init state) and "main" (run by the Main state).
enum MapActionType {
    MAP_ACTION_INIT = 0,
    MAP_ACTION_MAIN = 1,
    MAP_ACTION_NUM = 2,
};

// The state machine of the battle map (RTTI wld::btl::map::MapStateManager, 0x48 bytes).
class MapStateManager : public base::StateManager<Map, MapStateId> {
public:
    explicit MapStateManager(Map* owner);  // 0x71007a93f4
    ~MapStateManager() override;  // 0x71007a9618 (deleting)

    Map* m_Map;  // 0x40: the owner again
};
static_assert(sizeof(MapStateManager) == 0x48, "MapStateManager layout");
static_assert(offsetof(MapStateManager, m_Map) == 0x40, "MapStateManager layout");

// The manager of the battle's maps (BattleWork + 0x12d8).
class Manager : public chr::Manager {
public:
    // `group` is the battle work (BattleWork::init).
    explicit Manager(void* group);
    ~Manager() override;           // 0x71007a7c24
    void update() override;        // 0x71007a7c50
    void updateBefore() override;  // 0x71007a7cd4

    // Places the stage's map objects: the battle set's, then the stage's props for the pouch's
    // stage set, the lighting, and the level-up objects out of sight (0x71007a7d74).
    void entryStageMobjs(const BgSetAttackData* data);

    // What the maps are made with (the Map constructor's second argument; not mapped).
    void* m_Group;  // 0x28
    Map* m_Main;    // 0x30: "main"
    Map* m_Sub;     // 0x38: "sub", or null
};
static_assert(sizeof(Manager) == 0x40, "Manager layout");
static_assert(offsetof(Manager, m_Group) == 0x28, "Manager layout");
static_assert(offsetof(Manager, m_Sub) == 0x38, "Manager layout");

// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

class Map : public wld::map::MapBase {
public:
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<Map, wld::map::MapBase>(); }

    // A map of `manager` (0x71007a8210).
    Map(Manager* manager, void* group);
    ~Map() override;                   // 0x71007a8358
    void updateVisibility() override;  // 0x71007a875c
    void updateBefore() override;      // 0x71007a87b4
    void* getDefaultParam() override;  // 0x71007a9200: the type node (GetStaticType)
    void updateChildren() override;    // 0x71007a87c4
    void show() override;              // 0x71007a8a44
    void hide() override;              // 0x71007a8a50

    // Names the map, keeps its model and starts the Init state (0x71007a87d4).
    void init(const char* name, const char* modelName, bool isSub);
    // Starts loading the model from "map/battle" (0x71007a88b8), then the map's script
    // "btl_map_<model>.bin" (0x71007a8a58).
    void load();
    void loadScript();
    // Sets the actions up from the script once it is loaded (0x71007a8bbc, 0x71007a8cb8).
    void setupScript();
    void setupActions(const as::ScriptHandle& script);
    // Show or hide the model's group `name` (btl::map ShowGrp, HideGrp; 0x71007a8f3c,
    // 0x71007a90a4).
    void showGrp(const char* name);
    void hideGrp(const char* name);

    // The constructor's `group` (as the manager's m_Group; not mapped).
    void* m_Group;  // 0xf38
    MapStateManager m_StateManager;  // 0xf40
    // The map's script ("contents:/script/wld/btl/map/btl_map_<model>.bin").
    res::ResHandle m_ScriptRes;  // 0xf88
    chr::ScriptFunc m_ActionFuncs[MAP_ACTION_NUM];  // 0xfa8
    // The model, under "map/battle"; empty for none.
    std::string m_ModelName;  // 0x1088
    bool m_InitDone;  // 0x10a0: set when the Init state is left
    bool m_IsSub;     // 0x10a1
    // Four halfwords the constructor sets to -1 (no reader found yet).
    s16 m_Slots[4] = {-1, -1, -1, -1};  // 0x10a2
};

static_assert(offsetof(Map, m_StateManager) == 0xf40, "Map layout");
static_assert(offsetof(Map, m_ScriptRes) == 0xf88, "Map layout");
static_assert(offsetof(Map, m_ModelName) == 0x1088, "Map layout");
static_assert(offsetof(Map, m_InitDone) == 0x10a0, "Map layout");

// A handle to a battle map (RTTI wld::btl::map::MapHandle; its deleting destructor is
// 0x71007a81e8).
class MapHandle : public Handle<Map> {
public:
    MapHandle() {}
    // Out of line in its own unit (src/wld/btl/map/map_handle.cpp), which keeps the vtable.
    ~MapHandle() override;
};

}  // namespace map
}  // namespace btl
}  // namespace wld

// Instantiated in src/wld/btl/map/map.cpp (the manager's destructor reaches the base's vtable
// through the GOT).
extern template class wld::base::StateManager<wld::btl::map::Map, wld::btl::map::MapStateId>;
// Kept (possibly original): the node is instantiated in one file only (see wld::chr::StaticChrType).
extern template const wld::chr::ChrType* wld::chr::StaticChrType<wld::btl::map::Map, wld::map::MapBase>();
