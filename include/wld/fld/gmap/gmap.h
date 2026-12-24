#pragma once

// The field's map as a character (RTTI wld::fld::gmap::Gmap, derived from wld::map::MapBase).

#include <cstddef>
#include <vector>

#include "nn/util/util_Color.h"
#include "math/matrix.h"
#include "nn/util/util_MathTypes.h"
#include "types.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/fld/handles.h"
#include "wld/handle.h"
#include "wld/map/map_base.h"
#include "wld/res/res.h"

namespace wld {
namespace fld {
namespace gmap {

/**
 * The map's entry in the field's data table (the array `wld::fld::data::s_data`, 0x98-byte entries found by
 * name).
 */
struct MapData {
    const char* m_Name;
    // The group FindMapData searches in (the field passes its map's).
    const char* m_Group;     // 0x08
    const char* m_MapId;     // 0x10 (gmap::GetMapId)
    const char* m_CourseId;  // 0x18 (gmap::GetCourseId)
    // The field's map change keeps it as the last stage.
    const char* m_StageId;  // 0x20
    // The directory and the base name of the map's model and its files under "contents:/"
    // (fs::Manager::preLoad).
    const char* m_Directory;  // 0x28
    const char* m_ModelName;  // 0x30
    // The animation the map plays once loaded (Gmap::init), or null.
    const char* m_Anime;  // 0x38
    u8 pad_40[0x48 - 0x40];
    // The base name of the map's script ("contents:/script/wld/fld/map/<name>.bin"; Gmap::init).
    const char* m_ScriptName;  // 0x48
    // A second message slot the map loads after its course's (fld::Manager::loadMapMessage).
    const char* m_MessageSlot;  // 0x50
    // A second effect category the map loads at field entry (StateEnterField::update).
    const char* m_EffectGroup;  // 0x58
    // The NPC switch group of the map ("NPC_MapGroup_<n>"; fld::Manager::clearNpcGroups) and its kind ("2マップ"
    // maps keep the NPCs of the map before).
    s32 m_NpcGroup;           // 0x60
    const char* m_GroupName;  // 0x68
    u8 pad_70[0x74 - 0x70];
    // Positive: the field's GfxObj::m_MapOption is set (fld::Manager::setupMap).
    s32 m_MapOption;  // 0x74
    // The render parameter set the room loads instead of the one named after its map id, or null
    // (fld::Manager::setupMap).
    const char* m_RenderParamsId;  // 0x78
    // Appended to the map's name in the paths of its object modules (data_Mobj, data_Aobj and data_GobjRes;
    // fld::Manager::loadMapData).
    const char* m_ObjVariant;  // 0x80
    // Appended to the map's name in the path of its NPC module (fld::Manager::loadMapData and
    // cacheLoadMapData).
    const char* m_Variant;  // 0x88
    // Appended to the map's name in the path of its item module (fld::Manager::loadMapData).
    const char* m_ItemVariant;  // 0x90
};
static_assert(sizeof(MapData) == 0x98, "wld::fld::gmap::MapData layout");
static_assert(offsetof(MapData, m_RenderParamsId) == 0x78, "wld::fld::gmap::MapData layout");
static_assert(offsetof(MapData, m_MapOption) == 0x74, "wld::fld::gmap::MapData layout");

/** The entry of the map `mapId` in the data table, among the entries of `group` ("" for any). */
const MapData* FindMapData(const char* mapId, const char* group);
/** The entry whose key m_Name is `name`, or null. */
const MapData* FindMapDataByName(const char* name);

class GmapStateManager;
class Manager;

/** The links of one node of the map model's skeleton (12 bytes, by bone index; -1 for none). */
struct NodeLink {
    s32 parent;  // 0x0
    s32 next;    // 0x4: the next node under the same parent
    s32 child;   // 0x8: the first node below
};
static_assert(sizeof(NodeLink) == 0xc, "NodeLink layout");
static_assert(offsetof(NodeLink, child) == 0x8, "NodeLink layout");

/** The map's action scripts (ActionScripts::m_Funcs; Gmap::init sets them). */
enum GmapAction {
    GMAP_ACTION_PREPARE = 0,  // "prepare": run by the Prepare state
    GMAP_ACTION_START = 1,    // "start": run by the Init state
    GMAP_ACTION_EXIT = 2,     // run on leaving the map (m_ExitActionRun)
    GMAP_ACTION_NUM = 3,
};

/** Gmap derives from map::MapBase (its destructor ends in MapBase's); Chr is MapBase's base. */
class Gmap : public map::MapBase {
public:
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<Gmap, chr::Chr>(); }

    /** A map of the map manager `manager`. */
    explicit Gmap(Manager* manager);
    /** Loads the map `name` described by `data` and sets its scripts up. */
    void init(const char* name, const MapData* data);
    /** The script of the map. */
    as::ScriptHandle getScript();
    /**
     * The world position and matrix of the model node called `name` (gmap::GetWorldPosNode, GetWorldMtxNode).
     */
    math::Vec3 getNodeWorldPos(const char* name);
    math::Mtx43 getNodeWorldMtx(const char* name);
    /** Hides or shows the node `index`, and with `withSiblings` its next nodes and everything below them. */
    void hideNodeTree(s32 index, bool withSiblings);
    void showNodeTree(s32 index, bool withSiblings);

    ~Gmap() override;
    void* getChrType() override;  // The type node (GetStaticType)
    void update() override;
    void updateBefore() override;
    void updateMove() override;
    void updateHit() override;
    void updateModel() override;

    /**
     * Hides or shows the model node called `name`, with `copyToChildren` also everything below it, and whether it is
     * hidden or shown (gmap::HideNode, ShowNode, IsHideNode, IsShowNode).
     */
    void hideNode(const char* name, bool copyToChildren);
    void showNode(const char* name, bool copyToChildren);
    bool isHideNode(const char* name);
    bool isShowNode(const char* name);
    /** Turns the collision of the mesh `mesh` on or off, with `copyToChildren` also that of the meshes below it. */
    void setDisableMeshCollision(const char* mesh, bool ignore, bool copyToChildren);
    void enableMeshCollision(const char* mesh, bool copyToChildren);
    void disableMeshCollision(const char* mesh, bool copyToChildren);

    // The links of the model's nodes (built by init from the skeleton).
    std::vector<NodeLink> m_NodeLinks;  // 0xf38
    // The colours blended over the map (gmap::SetBlendColor, SetBlendColor2).
    nn::util::Color4u8 m_BlendColor = nn::util::Color4u8{0xff, 0xff, 0xff, 0xff};   // 0xf50
    nn::util::Color4u8 m_BlendColor2 = nn::util::Color4u8{0xff, 0xff, 0xff, 0xff};  // 0xf54
    const MapData* m_Data = nullptr;             // 0xf58
    GmapStateManager* m_StateManager = nullptr;  // 0xf60
    res::ResHandle m_ScriptRes;        // 0xf68: the map's script (the last place a partner's action is looked up)
    // The functions of the map's actions (GMAP_ACTION_*; m_ActionScripts runs them).
    chr::ScriptFunc m_ActionFuncs[GMAP_ACTION_NUM];  // 0xf88
    // Set while the map's Prepare state runs.
    bool m_Preparing;  // 0x10d8
    // GMAP_ACTION_EXIT has been run on leaving the map (once: maplink::Manager::update and the
    // field's map change both test it).
    bool m_ExitActionRun;  // 0x10d9
};
static_assert(sizeof(Gmap) == 0x10e0, "Gmap layout");
static_assert(offsetof(Gmap, m_NodeLinks) == 0xf38, "Gmap layout");
static_assert(offsetof(Gmap, m_ExitActionRun) == 0x10d9, "Gmap layout");

/** The script type gmap::Handle: wld/fld/handles.h. Its constructors: */
inline GmapHandle::GmapHandle(Gmap* gmap) : Handle<Gmap>(gmap) {}
inline GmapHandle::GmapHandle(Gmap* gmap, typename util::Handle<Gmap>::DeferredTag tag)
    : Handle<Gmap>(gmap, tag) {}
inline GmapHandle::GmapHandle(const GmapHandle& h) : Handle<Gmap>(h.get()) {}
inline GmapHandle::GmapHandle(const chr::ChrHandle& h) : Handle<Gmap>(chr::DynamicCast<Gmap>(h.get())) {}

}  // namespace gmap
}  // namespace fld
}  // namespace wld

// Kept (possibly original): the node is instantiated in one file only (see wld::chr::StaticChrType).
extern template const wld::chr::ChrType* wld::chr::StaticChrType<wld::fld::gmap::Gmap, wld::chr::Chr>();
