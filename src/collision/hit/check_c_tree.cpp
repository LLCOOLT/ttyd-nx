// The collision checks of characters against the map's octree (collision::hit::CheckCTree) and the
// results of the hit records.

#include "collision/hit/check_c_tree.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "collision/dynamic_tuple.h"
#include "collision/hit/hit_info.h"
#include "collision/hit/shape_obj.h"
#include "collision/hit/shape_obj_manager.h"
#include "collision/object/obj_root.h"
#include "global/c_collision_scene.h"
#include "wld/chr/chr.h"
#include "wld/fld/player/hammer.h"
#include "wld/manager.h"
#include "collision/hit/result_area_hit.h"
#include "collision/shape/shape.h"
#include "collision/special_functions.h"

// FAKE: CheckCTree's area hits (0x7100217e40, not decompiled yet) store points with this
// SpecialFunctionsTemplate; until they are, an explicit instantiation emits its members.
template class util::type_traits::SpecialFunctionsTemplate<collision::shape::Point>;

// FAKE: CheckCTree is created with std::make_shared by code not decompiled yet; until it is, an
// explicit instantiation emits the control block's members.
template class std::__1::__shared_ptr_emplace<collision::hit::CheckCTree, std::allocator<collision::hit::CheckCTree> >;

// FAKE: CheckCTree's area hits (not decompiled yet) are stored in these tuples; until they are, an
// explicit instantiation emits the members.
template class util::DynamicTuple::DynamicTupleCore<collision::hit::ResultAreaHit>;

namespace collision {

namespace hit {

// ---- the hit records' results ------------------------------------------------------------------

// 0x7100221910
const std::string& HitInfo::getMeshName() const {
    const result::ResultMeshHit* mesh = GetResult<result::ResultMeshHit>();
    if (mesh != nullptr) {
        return mesh->node;
    }
    static const std::string s_Empty;
    return s_Empty;
}

// 0x71002219ac
s32 HitInfo::getType() const {
    const ResultAreaHit* area = GetResult<ResultAreaHit>();
    if (area != nullptr) {
        return area->m_Type;
    }
    return GetResult<result::ResultMeshHit>() != nullptr ? HIT_TYPE_MESH : HIT_TYPE_SHAPE;
}

// 0x7100221a24
const std::string& HitInfo::getName() const {
    const ResultAreaHit* area = GetResult<ResultAreaHit>();
    if (area != nullptr) {
        return area->m_Name;
    }
    if (m_Self != nullptr && m_Self->m_Group == 0x200) {
        return m_Self->m_Name;
    }
    if (m_Other != nullptr && m_Other->m_Owner != nullptr) {
        return m_Other->m_Owner->m_Name;
    }
    static const std::string s_Empty;
    return s_Empty;
}

// ---- the map checks ----------------------------------------------------------------------------

// The name of what `contact` hit: a part of the scene's mesh or a mesh of the model.
static const char* GetContactName(const CCollisionScene* scene, const walker::HitContactData& contact) {
    if (contact.m_Mesh == -1) {
        return scene->GetFacePartName(contact.m_Face);
    }
    if (contact.m_Mesh < -1) {
        return nullptr;
    }
    return scene->GetMesh(contact.m_Mesh)->GetName();
}

// The object whose shape "mesh" holds `data`, or null.
static object::ObjRoot* FindMeshObj(const mesh::MeshData* data) {
    std::vector<object::ObjRoot*>& objects = ::g_Wld->m_ShapeObjManager->m_Objects;
    for (std::vector<object::ObjRoot*>::iterator it = objects.begin(); it != objects.end(); ++it) {
        ShapeObj* shape = (*it)->FindShape("mesh");
        if (shape->m_ShapeKind != 0) {
            continue;
        }
        ShapeObj* meshShape = (*it)->FindShape("mesh");
        meshShape->MarkChanged();
        std::shared_ptr<mesh::MeshData> held = meshShape->GetShape<SMesh>().data.lock();
        if (held.get() == data) {
            return *it;
        }
    }
    return nullptr;
}

// 0x710021f864
void CheckCTree::entryMeshHit(wld::chr::Chr* chr, object::ObjRoot* mesh, const char* name, HitPlace place,
                              u64 attribute, u32 word, const nn::util::Float3& pos, const nn::util::Float3& normal,
                              std::vector<result::ResultPair>& results) {
    ShapeObj* self = reinterpret_cast<object::ObjRoot*>(chr->m_HitShape)->FindShape(".");
    ShapeObj* other = mesh->FindShape("mesh");
    result::ResultMeshHit hit;
    hit.node.assign(name);
    hit.pos = math::Vec3(pos.x, pos.y, pos.z);
    hit.normal = math::Vec3(normal.x, normal.y, normal.z);
    hit.face = 0;
    hit.flags = attribute;
    hit.attribute = word;
    result::ResultHitPlace hitPlace;
    hitPlace.m_Place = place;
    std::unique_ptr<util::DynamicTuple::DynamicTupleBase> tuple(
        new util::DynamicTuple::DynamicTupleCore<result::ResultMeshHit, result::ResultHitPlace>(hit, hitPlace));
    result::ResultPair pair;
    pair.m_Self = self;
    pair.m_Other = other;
    pair.m_Word10 = 0;
    pair.m_Word18 = 0;
    pair.m_Result = tuple->Clone();
    results.push_back(std::move(pair));
}

// 0x710021fb38
void CheckCTree::searchAndEntryMeshHit(wld::chr::Chr* chr, const HitContactList& contacts,
                                       std::function<HitPlace(const walker::HitContactData&)> place,
                                       std::vector<result::ResultPair>& results) const {
    for (u32 i = 0; i < contacts.m_Count; i++) {
        const walker::HitContactData& contact = contacts.m_Data[i];
        HitPlace hitPlace = place(contact);
        const CCollisionScene* scene = m_MeshData->m_Scene.get();
        object::ObjRoot* obj = nullptr;
        if (contact.m_Mesh < 0) {
            obj = FindMeshObj(m_MeshData.get());
        } else {
            // TODO: a model mesh with an object name (the std::string at CMeshWiiU + 0x1b0, not
            // mapped yet) is entered for the object of that name; one without, for the object
            // that holds this mesh data.
            obj = FindMeshObj(m_MeshData.get());
        }
        if (obj == nullptr) {
            continue;
        }
        entryMeshHit(chr, obj, GetContactName(scene, contact), hitPlace, contact.m_Attribute, contact.m_Word08,
                     contact.m_Pos, contact.m_Normal, results);
    }
}

// 0x710021ff94
void CheckCTree::searchAndEntryMeshHit(wld::chr::Chr* chr, const walker::HitContactData& contact, HitPlace place,
                                       std::vector<result::ResultPair>& results) const {
    HitContactList contacts;
    contacts.m_Data = &contact;
    contacts.m_Count = 1;
    searchAndEntryMeshHit(chr, contacts, [place](const walker::HitContactData&) { return place; }, results);
}

// 0x710022000c
void CheckCTree::_checkWaterSurface(wld::chr::Chr* chr, bool react) const {
    // TODO: main casts `chr` to the player (through its virtual function at 0x38 and the type
    // list of wld::fld::player::Player), raises the test segment by the player's height (at
    // least 4.2 in its swimming mode, more while jumping), runs the scene's segment test
    // (0x710020a6f0) with the character's hit mask (its virtual function at 0x168) minus the
    // water kinds, and reads the hit mesh's matrix; only the result handling is written here.
    chr->m_SurfaceFound = false;
    if (!react) {
        return;
    }
}

// 0x71002203c0
void CheckCTree::_checkMap(wld::chr::Chr* chr, std::vector<result::ResultPair>& results) const {
    if (chr == nullptr) {
        return;
    }
    // TODO: the walker part (0x71008fd04c, 0x71008fb700 and 0x71008fd670, not decompiled yet):
    // a character without an enabled hit shape only gets the water surface test; otherwise the
    // walker sweeps the character's shape through the scene and the contacts are entered by
    // kind with searchAndEntryMeshHit and the places lambdas $_6 to $_11 give (floor, wall,
    // ceiling, ...), the floor under the character with HIT_PLACE_FLOOR, then the debug
    // counters of the character (the flags at 0x17f55-0x17f59) are updated.
    if (!reinterpret_cast<object::ObjRoot*>(chr->m_HitShape)->m_Enabled ||
        !reinterpret_cast<object::ObjRoot*>(chr->m_HitShape)->m_Active) {
        _checkWaterSurface(chr, false);
        return;
    }
    _checkWaterSurface(chr, true);
}

}  // namespace hit
}  // namespace collision
