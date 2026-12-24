// collision::hit::ShapeObjManager: the pool of the characters' collision objects, and the functions the field
// asks the player's contacts with (relay_point.h).

#include "collision/hit/shape_obj_manager.h"

#include <string.h>

#include <algorithm>
#include <memory>
#include <string>
#include <utility>

#include "collision/dbg/debug_flag.h"
#include "collision/hit/relay_point.h"
#include "collision/hit/result_area_hit.h"
#include "collision/hit/shape_obj.h"
#include "collision/mesh/mesh_data.h"
#include "collision/object/obj_root.h"
#include "collision/shape/shape.h"
#include "global/c_collision_scene.h"
#include "math/matrix.h"
#include "wld/chr/chr.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/hammer.h"
#include "wld/fld/player/manager.h"
#include "wld/manager.h"

namespace collision {
namespace hit {

/** Makes the pool of shape objects and the functions for each kind of shape. */
ShapeObjManager::ShapeObjManager() {
    m_ObjAlloc.Initialize(OBJ_MAX, 0x20);
    m_NoShapeCtrl = new NoShapeCtrl;
    m_Ctrls[SHAPE_KIND_SEGMENT - 1] = new SegmentCtrl;
    m_Ctrls[SHAPE_KIND_SPHERE - 1] = new SphereCtrl;
    m_Ctrls[SHAPE_KIND_AABB - 1] = new AABBCtrl;
    m_Ctrls[SHAPE_KIND_AACYLINDER - 1] = new AACylinderCtrl;
    m_Ctrls[SHAPE_KIND_YAOBB - 1] = new YAOBBCtrl();
    m_Ctrls[SHAPE_KIND_OBB - 1] = new OBBCtrl;
    m_Ctrls[SHAPE_KIND_ELLIPSE - 1] = new AAEllipseCtrl;
    m_Ctrls[SHAPE_KIND_POINT - 1] = new UndefinedCtrl;
    m_Ctrls[SHAPE_KIND_HAMMER - 1] = new HammerCtrl;
    m_Ctrls[SHAPE_KIND_HAMMER_KAITEN - 1] = new UndefinedCtrl;
}

/** Frees the functions of the kinds of shapes. */
ShapeObjManager::~ShapeObjManager() {
    delete m_NoShapeCtrl;
    m_NoShapeCtrl = nullptr;
    for (u32 i = 0; i < SHAPE_KIND_MAX; i++) {
        if (m_Ctrls[i] != nullptr) {
            delete m_Ctrls[i];
            m_Ctrls[i] = nullptr;
        }
    }
    m_ObjAlloc.Finalize();
}

/** Does nothing: the character has no collision shape. */
void NoShapeCtrl::Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) {}

/** Does nothing: there is no shape. */
void NoShapeCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                         f32 offsetZ) {}

/** Does nothing: there is no shape. */
void NoShapeCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                         f32 offsetZ) {}

/** Does nothing: there is no shape. */
void NoShapeCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {}

/** Does nothing: there is no shape. */
void NoShapeCtrl::Move(object::ObjRoot* obj, const wld::chr::Chr& chr) {}

/** Does nothing: the kind has no shape. */
void UndefinedCtrl::Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) {}

/** Does nothing: the kind has no shape. */
void UndefinedCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                           f32 offsetZ) {}

/** Does nothing: the kind has no shape. */
void UndefinedCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                           f32 offsetZ) {}

/** Does nothing: the kind has no shape. */
void UndefinedCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {}

/** Does nothing: the kind has no shape. */
void UndefinedCtrl::Move(object::ObjRoot* obj, const wld::chr::Chr& chr) {}

/** The attribute of the mesh the point of place `place` hit, or 0. */
u32 GetRelayMeshAttribute(u32 place) {
    RelayPoint* point = GetRelayTable().findObjType(place, HITOBJTYPE_MAP);
    if (point == nullptr) {
        return 0;
    }
    const result::ResultMeshHit* mesh = point->m_Info->GetResult<result::ResultMeshHit>();
    return mesh != nullptr ? mesh->attribute : 0;
}

/** Calls `func` with every point of the places in `placeMask` (a bit per HitPlace); false when there was none. */
bool ForEachRelayPoint(u32 placeMask, const wld::chr::Chr* chr, std::function<void(RelayPoint*)> func) {
    RelayTable& table = GetRelayTable();
    std::function<void(RelayPoint*)> call(func);
    bool found = false;
    for (u32 place = 0; place < RelayTable::PLACE_MAX; place++) {
        if (((placeMask >> place) & 1) == 0) {
            continue;
        }
        RelayPoint* point = table.m_Lists[place];
        while (point != nullptr) {
            RelayPoint* last = nullptr;
            for (; point != nullptr; point = point->m_Next) {
                if (point->m_Info->m_Place == place) {
                    last = point;
                    if ((point->m_Flags & RELAY_FLAG_STAY) != 0) {
                        break;
                    }
                }
            }
            if (last == nullptr) {
                break;
            }
            call(last);
            found = true;
            point = last->m_Next;
        }
    }
    return found;
}

/** Whether the mesh node `node` of `chr`'s map model is `branch` or below it. */
bool CheckBranch(wld::chr::Chr* chr, const char* branch, const char* node) {
    if (chr == nullptr) {
        return false;
    }
    if (std::shared_ptr<mesh::MeshData>(chr->m_MapMesh) == nullptr) {
        return false;
    }
    std::shared_ptr<mesh::MeshData> data = chr->m_MapMesh;
    return IsInCollisionGroup(branch, node, static_cast<const CCollisionSceneWiiU*>(data->m_Scene.get()));
}

namespace {
/** Makes a collision object in the pool's memory `mem`. */
inline object::ObjRoot* CreateObjRoot(void* mem) {
    object::ObjRoot* obj = static_cast<object::ObjRoot*>(mem);
    std::memset(mem, 0, 56);
    new (&obj->m_HitInfos) hit::HitInfoList();
    const math::Mtx43& id = math::Mtx43::Identity();
    new (&obj->m_Matrix) math::Mtx43(id);
    new (&obj->m_BoundsCenter) math::Vec3();
    obj->m_BoundsRadius = __builtin_inff();
    new (&obj->m_WorldBoundsCenter) math::Vec3();
    obj->m_WorldBoundsRadius = __builtin_inff();
    obj->m_Group = 0;
    obj->m_CollideMask = 0;
    obj->m_Enabled = true;
    obj->m_FixedBounds = false;
    obj->m_Dirty = false;
    obj->m_Changed = false;
    obj->m_Active = true;
    return obj;
}
}  // namespace

/** Takes an object from the pool; it joins m_Objects at the next cleanup. */
object::ObjRoot* ShapeObjManager::createObj() {
    object::ObjRoot* obj = CreateObjRoot(m_ObjAlloc.Alloc());
    m_NewObjects.push_back(obj);
    return obj;
}

/** Takes `obj` out of the lists; cleanup gives it back to the pool. */
void ShapeObjManager::removeObj(object::ObjRoot* obj) {
    if (obj == nullptr) {
        return;
    }
    std::vector<object::ObjRoot*>::iterator it = std::find(m_Objects.begin(), m_Objects.end(), obj);
    if (it != m_Objects.end()) {
        m_Objects.erase(it);
    }
    it = std::find(m_NewObjects.begin(), m_NewObjects.end(), obj);
    if (it != m_NewObjects.end()) {
        m_NewObjects.erase(it);
    }
    obj->m_Chr = nullptr;
    m_RemovedObjects.push_back(obj);
}

/** Destroys the removed objects and moves the new ones to m_Objects. */
void ShapeObjManager::cleanup() {
    for (object::ObjRoot* obj : m_RemovedObjects) {
        if (obj != nullptr) {
            obj->~ObjRoot();
            m_ObjAlloc.Free(obj);
        }
    }
    m_RemovedObjects.clear();
    m_RemovedObjects.shrink_to_fit();
    for (object::ObjRoot*& obj : m_NewObjects) {
        m_Objects.push_back(std::move(obj));
    }
    m_NewObjects.clear();
    m_NewObjects.shrink_to_fit();
}

}  // namespace hit

namespace object {

// FAKE: noinline: the original calls it, where the compiler would copy it into ShapeObjManager::cleanup.
__attribute__((noinline)) ObjRoot::~ObjRoot() {}

}  // namespace object
}  // namespace collision
