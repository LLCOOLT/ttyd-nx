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

ShapeObjManager::ShapeObjManager() {
    m_ObjAlloc.Initialize(OBJ_MAX, 0x20);
    m_NoShapeCtrl = new NoShapeCtrl;
    m_Ctrls[0] = new SegmentCtrl;
    m_Ctrls[1] = new SphereCtrl;
    m_Ctrls[2] = new AABBCtrl;
    m_Ctrls[3] = new AACylinderCtrl;
    m_Ctrls[4] = new YAOBBCtrl();
    m_Ctrls[5] = new OBBCtrl;
    m_Ctrls[6] = new AAEllipseCtrl;
    m_Ctrls[7] = new UndefinedCtrl;
    m_Ctrls[8] = new HammerCtrl;
    m_Ctrls[9] = new UndefinedCtrl;
}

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

// A character without a collision shape.
void NoShapeCtrl::Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) {}

void NoShapeCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                         f32 offsetZ) {}

void NoShapeCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                         f32 offsetZ) {}

void NoShapeCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {}

void NoShapeCtrl::Move(object::ObjRoot* obj, const wld::chr::Chr& chr) {}

// The controller of the shape kinds without one of their own.
void UndefinedCtrl::Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) {}

void UndefinedCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                           f32 offsetZ) {}

void UndefinedCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                           f32 offsetZ) {}

void UndefinedCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {}

void UndefinedCtrl::Move(object::ObjRoot* obj, const wld::chr::Chr& chr) {}


// 0x71002277d0
u32 GetRelayMeshAttribute(u32 group) {
    RelayPoint* point = GetRelayTable().findKind(group, RELAY_PLACE_MESH);
    if (point == nullptr) {
        return 0;
    }
    const result::ResultMeshHit* mesh = point->m_Info->GetResult<result::ResultMeshHit>();
    return mesh != nullptr ? mesh->attribute : 0;
}

// 0x71002279d0
bool ForEachRelayPoint(u32 groupMask, const wld::chr::Chr* chr, std::function<void(RelayPoint*)> func) {
    RelayTable& table = GetRelayTable();
    std::function<void(RelayPoint*)> call(func);
    bool found = false;
    for (u32 group = 0; group < RelayTable::GROUP_MAX; group++) {
        if (((groupMask >> group) & 1) == 0) {
            continue;
        }
        RelayPoint* point = table.m_Lists[group];
        while (point != nullptr) {
            RelayPoint* last = nullptr;
            for (; point != nullptr; point = point->m_Next) {
                if (point->m_Info->m_Group == group) {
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

// 0x71002278a0
bool CheckBranch(wld::chr::Chr* chr, const char* branch, const char* node) {
    if (chr == nullptr) {
        return false;
    }
    if (std::shared_ptr<mesh::MeshData>(chr->m_MapMesh) == nullptr) {
        return false;
    }
    std::shared_ptr<mesh::MeshData> data = chr->m_MapMesh;
    return IsInCollisionGroup(branch, node, reinterpret_cast<const CCollisionSceneWiiU*>(data->m_Scene.get()));
}

// ---- the objects -------------------------------------------------------------------------------

namespace {
inline object::ObjRoot* CreateObjRoot(void* mem) {
    object::ObjRoot* obj = static_cast<object::ObjRoot*>(mem);
    std::memset(mem, 0, 56);
    new (&obj->m_HitInfos) hit::HitInfoList();
    const math::Mtx43& id = math::Mtx43::Identity();
    new (&obj->m_Matrix) math::Mtx43(id);
    new (&obj->m_BoundsCenter) math::Vec3();
    obj->m_BoundsRadius = __builtin_inff();
    new (&obj->m_PrevBoundsCenter) math::Vec3();
    obj->m_PrevBoundsRadius = __builtin_inff();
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

// 0x7100226d08
object::ObjRoot* ShapeObjManager::createObj() {
    object::ObjRoot* obj = CreateObjRoot(m_ObjAlloc.Alloc());
    m_ActiveObjects.push_back(obj);
    return obj;
}

// 0x7100226f48
void ShapeObjManager::removeObj(object::ObjRoot* obj) {
    if (obj == nullptr) {
        return;
    }
    std::vector<object::ObjRoot*>::iterator it = std::find(m_Objects.begin(), m_Objects.end(), obj);
    if (it != m_Objects.end()) {
        m_Objects.erase(it);
    }
    it = std::find(m_ActiveObjects.begin(), m_ActiveObjects.end(), obj);
    if (it != m_ActiveObjects.end()) {
        m_ActiveObjects.erase(it);
    }
    obj->m_User = nullptr;
    m_RemovedObjects.push_back(obj);
}

// 0x7100227110
void ShapeObjManager::cleanup() {
    for (object::ObjRoot* obj : m_RemovedObjects) {
        if (obj != nullptr) {
            obj->~ObjRoot();
            m_ObjAlloc.Free(obj);
        }
    }
    m_RemovedObjects.clear();
    m_RemovedObjects.shrink_to_fit();
    for (object::ObjRoot*& obj : m_ActiveObjects) {
        m_Objects.push_back(std::move(obj));
    }
    m_ActiveObjects.clear();
    m_ActiveObjects.shrink_to_fit();
}

}  // namespace hit

namespace object {

// 0x710022767c
// FAKE: noinline (docs/FAKES.md): main calls it out of line from ShapeObjManager::cleanup.
__attribute__((noinline)) ObjRoot::~ObjRoot() {}

}  // namespace object
}  // namespace collision
