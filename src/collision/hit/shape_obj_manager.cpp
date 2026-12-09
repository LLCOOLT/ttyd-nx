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

// FAKE: the hit record pool's Initialize is inlined into every user here, but main also keeps it
// out of line (0x7100222534); an explicit instantiation emits it.
template void util::FastAllocBase<collision::hit::HitInfoUnit, 0, u8>::Pool::Initialize(u8 capacity, u32 alignment);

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


// ---- the hit records ---------------------------------------------------------------------------

// 0x7100221af0
HitInfoList::~HitInfoList() {
    for (std::vector<HitInfoUnit*>::iterator it = m_Units.begin(), end = m_Units.end(); it != end; ++it) {
        HitInfoUnit* unit = *it;
        unit->~HitInfoUnit();
        m_Alloc.Free(unit);
    }
    m_Units.clear();
}

// 0x7100221c50
void HitInfoList::entry(const HitInfo& info) {
    std::vector<HitInfoUnit*>::iterator it =
        std::find_if(m_Units.begin(), m_Units.end(), [&](const HitInfoUnit* unit) { return unit->IsSame(info); });
    if (it != m_Units.end()) {
        HitInfoUnit* unit = *it;
        if (unit->m_Updated) {
            return;
        }
        unit->m_Result = info.m_Result != nullptr ? info.m_Result->Clone() : nullptr;
        unit->m_Updated = true;
        return;
    }
    HitInfoUnit* unit = new (m_Alloc.Alloc()) HitInfoUnit(info);
    unit->m_Updated = true;
    m_Units.push_back(unit);
    dbg::g_DebugFlag.m_HitInfoCount = m_Alloc.m_Pool.m_Used;
}

// The state a record moves to when it was not entered again (from HIT_STATE_ENTER, STAY, LEAVE).
static const s32 sNextStateUnhit[] = {HIT_STATE_LEAVE, HIT_STATE_LEAVE, HIT_STATE_DEAD};

// 0x7100221f60
void HitInfoList::update() {
    for (std::vector<HitInfoUnit*>::iterator it = m_Units.begin(), end = m_Units.end(); it != end; ++it) {
        HitInfoUnit* unit = *it;
        if (!unit->m_Updated) {
            s32 idx = unit->m_State - HIT_STATE_ENTER;
            if (static_cast<u32>(idx) <= 2) {
                unit->m_State = sNextStateUnhit[idx];
            }
        } else {
            switch (unit->m_State) {
            case HIT_STATE_NONE:
            case HIT_STATE_LEAVE:
                unit->m_State = HIT_STATE_ENTER;
                break;
            case HIT_STATE_ENTER:
                unit->m_State = HIT_STATE_STAY;
                break;
            default:
                break;
            }
        }
        unit->m_Updated = false;
    }
    std::vector<HitInfoUnit*>::iterator dead = std::partition(
        m_Units.begin(), m_Units.end(), [](const HitInfoUnit* unit) { return unit->m_State != HIT_STATE_DEAD; });
    if (dead != m_Units.end()) {
        for (std::vector<HitInfoUnit*>::iterator it = dead, end = m_Units.end(); it != end; ++it) {
            HitInfoUnit* unit = *it;
            unit->~HitInfoUnit();
            m_Alloc.Free(unit);
        }
        m_Units.erase(dead, m_Units.end());
    }
}

// 0x7100222110
const HitInfo* HitInfoList::find(std::function<bool(const HitInfo&)> pred) const {
    std::vector<HitInfoUnit*>::const_iterator it =
        std::find_if(m_Units.begin(), m_Units.end(), [pred](const HitInfoUnit* unit) { return pred(*unit); });
    return it != m_Units.end() ? *it : nullptr;
}

// ---- the player's contacts ---------------------------------------------------------------------

// 0x710022270c
std::string RelayPoint::getPath() const {
    std::string name(m_Shape == nullptr ? m_Info->getName().c_str() : m_Name.c_str());
    const std::string& mesh = m_Info->getMeshName();
    if (mesh == "") {
        return name;
    }
    return name + "/" + m_Info->getMeshName();
}

// 0x7100222a98
bool RelayPoint::isHit(const char* path) const {
    return isHit(std::string(path));
}

// 0x7100222ba0
bool RelayPoint::isHit(const std::string& path) const {
    size_t slash = path.find('/');
    if (slash != std::string::npos && m_Info->getType() == HIT_TYPE_MESH) {
        std::string name = path.substr(0, slash);
        std::string mesh = path.substr(slash + 1);
        bool hit = false;
        if (name == "map") {
            if (m_ShapeGroup == 0x100 || (m_ShapeGroup == 0 && m_Info->getType() == HIT_TYPE_MESH)) {
                hit = mesh == m_Info->getMeshName().c_str();
            }
        } else if (name == (m_Shape == nullptr ? m_Info->getName().c_str() : m_Name.c_str())) {
            hit = mesh == m_Info->getMeshName().c_str();
        }
        return hit;
    }
    return path == (m_Shape == nullptr ? m_Info->getName().c_str() : m_Name.c_str());
}

// 0x7100222f34
s32 RelayPoint::getPlace() const {
    switch (m_ShapeGroup) {
    case 0: {
        const HitInfo* info = m_Info;
        const ResultAreaHit* area = info->GetResult<ResultAreaHit>();
        if (area != nullptr) {
            return area->m_Type == 2 ? RELAY_PLACE_MESH : (area->m_Type == 3 ? RELAY_PLACE_MESH_SIDE : RELAY_PLACE_NONE);
        }
        return info->GetResult<result::ResultMeshHit>() != nullptr ? RELAY_PLACE_MESH : RELAY_PLACE_NONE;
    }
    case 2:
        return RELAY_PLACE_OTHER;
    case 8:
        return RELAY_PLACE_SHAPE;
    case 0x10:
        return 3;
    case 0x100:
        return RELAY_PLACE_MESH;
    case 0x200:
        return RELAY_PLACE_MESH_SIDE;
    case 0x800:
        return RELAY_PLACE_SHAPE;
    case 0x4000:
    case 0x8000:
        return RELAY_PLACE_OTHER;
    }
    return RELAY_PLACE_NONE;
}

// The partners whose contacts do not count as Mario's (wld::chr::Chr::m_Name, UTF-8).
static bool IsSeparatePartner(const char* name) {
    return strcmp(name, "\xe3\x83\x90\xe3\x83\xac\xe3\x83\xab") == 0 ||                          // Bobbery
           strcmp(name, "\xe3\x82\xaf\xe3\x83\xa9\xe3\x82\xa6\xe3\x83\x80") == 0 ||              // Flurrie
           strcmp(name, "\xe3\x83\x8e\xe3\x82\xb3\xe3\x82\xbf\xe3\x83\xad\xe3\x82\xa6") == 0;  // Koops
}

// The object a shape belongs to, or null.
static object::ObjRoot* GetShapeOwner(const ShapeObj* shape) {
    return shape != nullptr ? shape->m_Owner : nullptr;
}

// 0x7100223114
void RelayTable::update() {
    for (size_t i = 0; i < m_Count; i++) {
        m_Points[i].m_Name.clear();
        m_Points[i].m_Name.shrink_to_fit();
    }
    m_Count = 0;
    for (u32 i = 0; i < GROUP_MAX; i++) {
        m_Lists[i] = nullptr;
    }

    wld::chr::Chr* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    if (mario == nullptr) {
        return;
    }
    object::ObjRoot* marioObj = reinterpret_cast<object::ObjRoot*>(mario->m_HitShape);
    wld::chr::Chr* partner = nullptr;
    std::list<wld::fld::party::Party*> parties = wld::fld::g_Manager->m_PartyManager->getPartyList();
    if (!parties.empty()) {
        wld::fld::party::Party* first = parties.front();
        if (!IsSeparatePartner(first->m_Name)) {
            partner = first;
        }
    }

    // Mario's records: the hits of his shapes, the area hits of type 3 on him and the hits of the
    // shapes in group 0x10000.
    std::vector<const HitInfo*> infos;
    std::vector<object::ObjRoot*>& objects = ::g_Wld->m_ShapeObjManager->m_Objects;
    for (std::vector<object::ObjRoot*>::iterator obj = objects.begin(); obj != objects.end(); ++obj) {
        std::vector<HitInfoUnit*>& units = (*obj)->m_HitInfos.m_Units;
        for (std::vector<HitInfoUnit*>::iterator it = units.begin(); it != units.end(); ++it) {
            const HitInfo* info = *it;
            bool take = GetShapeOwner(info->m_Other) == marioObj;
            if (!take && GetShapeOwner(info->m_Self) == marioObj) {
                const ResultAreaHit* area = info->GetResult<ResultAreaHit>();
                take = area != nullptr && area->m_Type == 3;
            }
            if (!take && info->m_Other != nullptr && info->m_Other->m_Group == 0x10000) {
                take = true;
            }
            if (take) {
                infos.push_back(info);
            }
        }
    }

    for (std::vector<const HitInfo*>::iterator it = infos.begin(); it != infos.end(); ++it) {
        const HitInfo* info = *it;
        u32 group = info->m_Group;
        if (group == static_cast<u32>(-1) || m_Count >= POINT_MAX) {
            continue;
        }
        RelayPoint* point = &m_Points[m_Count++];
        point->m_Info = info;
        point->m_Prev = nullptr;
        point->m_Next = nullptr;
        point->m_Shape = nullptr;
        point->m_Flags = 0;
        point->m_ShapeGroup = 0;
        // The shape of the other side: the one that is not Mario's (or the partner's).
        object::ObjRoot* other = GetShapeOwner(info->m_Other);
        if (other == reinterpret_cast<object::ObjRoot*>(partner) || other == marioObj) {
            point->m_Shape = info->m_Self;
        } else {
            point->m_Shape = info->m_Other;
        }
        if (point->m_Shape != nullptr) {
            point->m_ShapeGroup = point->m_Shape->m_Group;
            switch (point->m_ShapeGroup) {
            case 0x10:
                point->m_Name = point->m_Shape->m_Name;
                break;
            case 0x100:
            case 0x200:
                point->m_Name = info->getName();
                break;
            default:
                if (point->m_ShapeGroup == 0 && info->getType() == HIT_TYPE_MESH) {
                    point->m_Name = info->getName();
                } else {
                    point->m_Name = point->m_Shape->m_Name;
                }
                break;
            }
        }
        RelayPoint*& head = m_Lists[group];
        if (head != nullptr) {
            head->m_Prev = point;
            point->m_Next = head;
        }
        head = point;
    }

    for (u32 i = 0; i < GROUP_MAX; i++) {
        RelayPoint* first = m_Lists[i];
        for (RelayPoint* point = first; point != nullptr; point = point->m_Next) {
            point->m_Flags = 0;
            switch (point->m_Info->m_State) {
            case HIT_STATE_LEAVE:
                point->m_Flags = RELAY_FLAG_LEAVE;
                if (point == first) {
                    first->m_Flags |= RELAY_FLAG_FIRST_LEAVE;
                }
                break;
            case HIT_STATE_STAY:
                point->m_Flags = RELAY_FLAG_STAY;
                if (point == first) {
                    first->m_Flags |= RELAY_FLAG_FIRST_STAY;
                }
                break;
            case HIT_STATE_ENTER:
                point->m_Flags = RELAY_FLAG_ENTER;
                if (point == first) {
                    first->m_Flags |= RELAY_FLAG_FIRST_ENTER;
                }
                break;
            }
        }
    }
}

// 0x7100223940
RelayPoint* RelayTable::find(u32 group, const wld::chr::Chr* chr, const char* path) {
    RelayPoint* found = nullptr;
    for (RelayPoint* point = m_Lists[group]; point != nullptr; point = point->m_Next) {
        if (point->m_Info->m_Group == group && point->isHit(std::string(path))) {
            found = point;
            if ((point->m_Flags & RELAY_FLAG_STAY) != 0) {
                break;
            }
        }
    }
    return found;
}

// 0x7100223a94
RelayPoint* RelayTable::findNext(const RelayPoint* prev, u32 group, u32 unused, const char* path) {
    RelayPoint* const* first = prev != nullptr ? &prev->m_Next : &m_Lists[group];
    RelayPoint* found = nullptr;
    for (RelayPoint* point = *first; point != nullptr; point = point->m_Next) {
        if (point->m_Info->m_Group == group && point->isHit(std::string(path))) {
            found = point;
            if ((point->m_Flags & RELAY_FLAG_STAY) != 0) {
                break;
            }
        }
    }
    return found;
}

// 0x7100223bfc
RelayPoint* RelayTable::findKind(u32 group, s32 place) {
    RelayPoint* found = nullptr;
    for (RelayPoint* point = m_Lists[group]; point != nullptr; point = point->m_Next) {
        if (point->m_Info->m_Group == group && point->getPlace() == place) {
            found = point;
            if ((point->m_Flags & RELAY_FLAG_STAY) != 0) {
                break;
            }
        }
    }
    return found;
}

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
bool ForEachRelayPoint(u32 groupMask, u32 unused, std::function<void(RelayPoint*)> func) {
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

// 0x7100226d08
object::ObjRoot* ShapeObjManager::createObj() {
    object::ObjRoot* obj = new (m_ObjAlloc.Alloc()) object::ObjRoot();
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
    for (std::vector<object::ObjRoot*>::iterator it = m_RemovedObjects.begin(); it != m_RemovedObjects.end(); ++it) {
        object::ObjRoot* obj = *it;
        if (obj != nullptr) {
            obj->~ObjRoot();
            m_ObjAlloc.Free(obj);
        }
    }
    m_RemovedObjects.clear();
    m_RemovedObjects.shrink_to_fit();
    for (std::vector<object::ObjRoot*>::iterator it = m_ActiveObjects.begin(); it != m_ActiveObjects.end(); ++it) {
        m_Objects.push_back(*it);
    }
    m_ActiveObjects.clear();
    m_ActiveObjects.shrink_to_fit();
}

// ---- the shape controllers ---------------------------------------------------------------------

// The name of the entry each controller keeps its shape in.
static const char sShapeName[] = ".";

// Gives `obj` an entry "." holding a default T, or turns its entry into one.
template <class T>
__attribute__((always_inline)) void PrepareShapeBody(object::ObjRoot* obj) {
    if (!obj->FindShape(sShapeName)->m_Active) {
        std::string name(sShapeName);
        ShapeObj* entry = new ShapeObj;
        entry->SetShape<T>();
        std::unique_ptr<ShapeObj> shape(entry);
        ShapeObj* added = obj->m_Shapes.AddShape(std::move(shape));
        obj->m_Changed = true;
        added->m_Name.assign(name.data(), name.size());
        added->m_Owner = obj;
        obj->m_Dirty = true;
        added->SetGroup(0);
        added->m_CollideMask = 0;
    } else if (obj->FindShape(sShapeName)->m_ShapeKind != ShapeKindOf<T>::value) {
        obj->FindShape(sShapeName)->ReplaceShape<T>();
    }
}

template <class T>
void PrepareShapeLocal(object::ObjRoot* obj) {
    PrepareShapeBody<T>(obj);
}

// 0x7100223e20
void SegmentCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                         f32 offsetZ) {
    PrepareShapeLocal<shape::Segment>(obj);
    Resize(obj->FindShape(sShapeName), width, height, depth, offsetX, offsetY, offsetZ);
}

// 0x71002240dc
void SegmentCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                         f32 offsetZ) {
    shape::Segment& segment = shape->SetShape<shape::Segment>();
    math::Vec3 start;
    start.set_x(offsetX);
    start.set_y(offsetY);
    start.set_z(offsetZ);
    math::Vec3 end;
    end.set_x(offsetX);
    end.set_y(height + offsetY);
    end.set_z(offsetZ);
    segment.start = start;
    segment.end = end;
}

// 0x7100224198
void SegmentCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {
    ShapeObj* shape = obj->FindShape(sShapeName);
    shape->MarkChanged();
    shape::Segment& segment = shape->GetShape<shape::Segment>();
    math::Vec3 delta = segment.end - segment.start;
    math::Vec3 start;
    start.set_x(x);
    start.set_y(y);
    start.set_z(z);
    math::Vec3 end;
    end.set_x(delta.get_x() + x);
    end.set_y(delta.get_y() + y);
    end.set_z(delta.get_z() + z);
    segment.start = start;
    segment.end = end;
}

// 0x710022426c
void SphereCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                        f32 offsetZ) {
    PrepareShapeLocal<shape::Sphere>(obj);
    Resize(obj->FindShape(sShapeName), width, height, depth, offsetX, offsetY, offsetZ);
}

// 0x7100224520
void SphereCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                        f32 offsetZ) {
    shape::Sphere& sphere = shape->SetShape<shape::Sphere>();
    sphere.radius = width * 0.5f;
    sphere.center = math::Vec3(offsetX, offsetY, offsetZ);
}

// 0x71002245d8
void SphereCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {
    ShapeObj* shape = obj->FindShape(sShapeName);
    shape->MarkChanged();
    shape->GetShape<shape::Sphere>().center = math::Vec3(x, y, z);
}

// 0x7100224648
void SphereCtrl::Move(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    obj->FindShape(sShapeName)->MarkChanged();
    math::Vec3 offset = chr.m_HitOffsetPos;
    Move(obj, offset.get_x(), offset.get_y(), offset.get_z());
}

// 0x71002246d8
void AABBCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                      f32 offsetZ) {
    PrepareShapeLocal<shape::AABB>(obj);
    Resize(obj->FindShape(sShapeName), width, height, depth, offsetX, offsetY, offsetZ);
}

// 0x7100224998
void AABBCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                      f32 offsetZ) {
    shape::AABB& box = shape->SetShape<shape::AABB>();
    box.extent = math::Vec3(width * 0.5f, height * 0.5f, depth * 0.5f);
    box.center = math::Vec3(offsetX, height * 0.5f + offsetY, offsetZ);
}

// 0x7100224a74
void AABBCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {
    ShapeObj* shape = obj->FindShape(sShapeName);
    shape->MarkChanged();
    shape::AABB& box = shape->GetShape<shape::AABB>();
    box.center = math::Vec3(x, box.extent.get_y() + y, z);
}

// 0x7100224b2c
void AACylinderCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                            f32 offsetZ) {
    PrepareShapeLocal<shape::AACylinder>(obj);
    Resize(obj->FindShape(sShapeName), width, height, depth, offsetX, offsetY, offsetZ);
}

// 0x7100224de0
void AACylinderCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                            f32 offsetZ) {
    shape::AACylinder& cylinder = shape->SetShape<shape::AACylinder>();
    cylinder.height = height;
    cylinder.center = math::Vec3(offsetX, offsetY, offsetZ);
    cylinder.radius = width * 0.5f;
}

// 0x7100224ea0
void AACylinderCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {
    ShapeObj* shape = obj->FindShape(sShapeName);
    shape->MarkChanged();
    shape->GetShape<shape::AACylinder>().center = math::Vec3(x, y, z);
}

// 0x71002250f0
void YAOBBCtrl::Create(object::ObjRoot* obj) {
    PrepareShapeBody<shape::YAOBB>(obj);
}

// 0x7100224f28
void YAOBBCtrl::Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    m_Initialized = true;
    Create(obj);
    ShapeObj* shape = obj->FindShape(sShapeName);
    shape->MarkChanged();
    shape::YAOBB& box = shape->GetShape<shape::YAOBB>();
    box.extent = math::Vec3(chr.m_HitWidth * 0.5f, chr.m_HitHeight * 0.5f, chr.m_HitDepth * 0.5f);
    box.matrix = math::Mtx43::Identity();
    math::Vec3 offset = chr.m_HitOffsetPos;
    box.matrix.SetTranslate(math::Vec3(offset.get_x(), offset.get_y() + box.extent.get_y(), offset.get_z()));
}

// 0x710022505c
void YAOBBCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                       f32 offsetZ) {
    Create(obj);
    Resize(obj->FindShape(sShapeName), width, height, depth, offsetX, offsetY, offsetZ);
}

// 0x7100225328
void YAOBBCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                       f32 offsetZ) {
    shape::YAOBB& box = shape->SetShape<shape::YAOBB>();
    box.extent = math::Vec3(width * 0.5f, height * 0.5f, depth * 0.5f);
    box.matrix = math::Mtx43::Identity();
    box.matrix.SetTranslate(math::Vec3(offsetX, box.extent.get_y() + offsetY, offsetZ));
}

// 0x710022549c
void YAOBBCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {
    ShapeObj* shape = obj->FindShape(sShapeName);
    shape->MarkChanged();
    shape::YAOBB& box = shape->GetShape<shape::YAOBB>();
    box.matrix.SetTranslate(
        math::Vec3(vsetq_lane_f32(0.0f, box.matrix.TransformNormal(math::Vec3(x, box.extent.get_y() + y, z))._v, 3)));
}

// 0x710022555c
void OBBCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                     f32 offsetZ) {
    PrepareShapeLocal<shape::OBB>(obj);
    Resize(obj->FindShape(sShapeName), width, height, depth, offsetX, offsetY, offsetZ);
}

// 0x7100225808
void OBBCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                     f32 offsetZ) {
    shape::OBB& box = shape->SetShape<shape::OBB>();
    f32 halfHeight = height * 0.5f;
    box.extent = math::Vec3(width * 0.5f, halfHeight, depth * 0.5f);
    math::Vec3 translate(offsetX, halfHeight + offsetY, offsetZ);
    box.matrix = math::Mtx43::Identity();
    box.matrix.SetTranslate(translate);
}

// 0x7100225984
void OBBCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {
    ShapeObj* shape = obj->FindShape(sShapeName);
    shape->MarkChanged();
    shape::OBB& box = shape->GetShape<shape::OBB>();
    box.matrix.SetTranslate(
        math::Vec3(vsetq_lane_f32(0.0f, box.matrix.TransformNormal(math::Vec3(x, box.extent.get_y() + y, z))._v, 3)));
}

// 0x7100225a44
void AAEllipseCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                           f32 offsetZ) {
    PrepareShapeLocal<shape::Ellipse>(obj);
    Resize(obj->FindShape(sShapeName), width, height, depth, offsetX, offsetY, offsetZ);
}

// 0x7100225cf4
void AAEllipseCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                           f32 offsetZ) {
    shape::Ellipse& ellipse = shape->SetShape<shape::Ellipse>();
    ellipse.radiusX = width * 0.5f;
    ellipse.radiusZ = depth * 0.5f;
    ellipse.height = height;
    ellipse.matrix = math::Mtx43::Identity();
    ellipse.matrix.SetTranslate(math::Vec3(offsetX, offsetY, offsetZ));
}

// 0x7100225e5c
void AAEllipseCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {
    ShapeObj* shape = obj->FindShape(sShapeName);
    shape->MarkChanged();
    shape::Ellipse& ellipse = shape->GetShape<shape::Ellipse>();
    ellipse.matrix.SetTranslate(
        math::Vec3(vsetq_lane_f32(0.0f, ellipse.matrix.TransformNormal(math::Vec3(x, ellipse.height * 0.5f + y, z))._v, 3)));
}

}  // namespace hit

namespace object {

// 0x710022767c
ObjRoot::~ObjRoot() {}

}  // namespace object

namespace hit {

}  // namespace hit
}  // namespace collision
