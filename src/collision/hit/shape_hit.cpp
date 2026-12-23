// The tests of two collision entries against each other (0x71008c6bf4-0x71008c72a8): whether
// their groups let them meet, the placed copies of their shapes through the shape table, and the
// hit records a contact enters.

#include <memory>

#include "collision/hit/check_c_tree.h"
#include "collision/hit/hit_info.h"
#include "collision/hit/shape_visit.h"
#include "collision/object/obj_root.h"
#include "global/c_collision_scene.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "wld/chr/chr.h"
#include "wld/col/hammer_hit.h"
#include "wld/fld/manager.h"

namespace collision {
namespace hit {

std::shared_ptr<CheckCTree> GetMapTree() { return g_CollisionScene->m_Scene->m_Tree; }

// An object takes part in the tests while it is enabled and active (no object: always).
static inline bool IsActive(const object::ObjRoot* obj) { return obj == nullptr || (obj->m_Enabled && obj->m_Active); }

// Whether `a` reacts to `b`: their objects' groups and masks, both entries enabled and active,
// and the group of `b` in the mask of `a`.
static inline bool CanHit(const ShapeObj& a, const ShapeObj& b) {
    bool ownerHit =
        a.m_Owner == nullptr || b.m_Owner == nullptr || (b.m_Owner->m_Group & a.m_Owner->m_CollideMask) != 0;
    bool active = IsActive(a.m_Owner) && a.m_Enabled && a.m_Active && IsActive(b.m_Owner) && b.m_Enabled && b.m_Active;
    return ownerHit && active && (b.m_Group & a.m_CollideMask) != 0;
}

// The object test on a reference (as collision_step.cpp): its dereferenceable parameter lets the
// two flag loads merge into one compare (ccmp), as main does for the first shape's object.
static inline bool IsOwnerActive(const object::ObjRoot& obj) { return obj.m_Enabled && obj.m_Active; }

// The result's copy, in a helper: its inlined temporary goes first in the frame.
static inline void CopyResult(HitContact& info, const std::unique_ptr<util::DynamicTuple::DynamicTupleBase>& result) {
    info.m_Result = result != nullptr ? result->Clone() : nullptr;
}

// Whether `a` reacts to `b` in EntryHit: the form collision_step.cpp's step test uses (the object
// masks, then the shape masks only when both are active). HitShapeObj keeps CanHit's form.
static inline bool CanHitEntry(const ShapeObj& a, const ShapeObj& b) {
    bool groups = a.m_Owner == nullptr || b.m_Owner == nullptr || (a.m_Owner->m_CollideMask & b.m_Owner->m_Group) != 0;
    bool active = (a.m_Owner == nullptr || IsOwnerActive(*a.m_Owner)) && a.m_Enabled && a.m_Active &&
                  (b.m_Owner == nullptr || IsOwnerActive(*b.m_Owner)) && b.m_Enabled && b.m_Active;
    bool mask = (a.m_CollideMask & b.m_Group) != 0;
    return groups && (active ? mask : false);
}

// The test of the placed copies of two shapes; `pos` gets the hit position when it is given.
// The matrices are not read: the placing takes each owner's own.
// 0x71008c6bf4
bool HitShapeObj(const ShapeObj& a, const ShapeObj& b, const math::Mtx43& ma, const math::Mtx43& mb,
                 math::Vec3* pos) {
    if (!(CanHitEntry(a, b) | CanHitEntry(b, a))) {
        return false;
    }
    f32 scale = pos != nullptr ? 0.0f : collision::dbg::g_DebugFlag.m_ShapeMargin;
    ShapeCopy copyA(a);
    ShapeCopy copyB(b);
    if (a.m_Owner != nullptr) {
        PlaceContext context = {&a, scale};
        COLLISION_VISIT_SHAPE(PlaceShapeObjA, copyA.m_Kind, copyA.m_Shape, &context);
    }
    if (b.m_Owner != nullptr) {
        PlaceContext context = {&b, scale};
        COLLISION_VISIT_SHAPE(PlaceShapeObjB, copyB.m_Kind, copyB.m_Shape, &context);
    }
    CollisionWorld* world = g_CollisionScene;
    return world->checkShapes(ShapeType(copyA.m_Kind), ShapeType(copyB.m_Kind), copyA.m_Shape, copyB.m_Shape, pos);
}

// Enters the contact of `self` with `other` in the hit records of `self`'s object, with a copy
// of `result`: its group is the place the result names (ResultHitPlace), and the character of
// the object sees the record first (slot 43, which may change the group); a changed group enters
// the record a second time.
// 0x71008c708c
void EntryHit(ShapeObj* self, ShapeObj* other, std::unique_ptr<util::DynamicTuple::DynamicTupleBase>& result,
              bool react) {
    if (!CanHitEntry(*self, *other)) {
        return;
    }
    HitContact info;
    info.m_Self = self;
    info.m_Other = other;
    info.m_Group = static_cast<u32>(-1);
    s32 place = -1;
    if (result != nullptr) {
        const s32* hitPlace = static_cast<const s32*>(result->Get(typeid(result::ResultHitPlace)));
        if (hitPlace != nullptr) {
            place = *hitPlace;
            info.m_Group = place;
        }
    }
    CopyResult(info, result);
    wld::chr::Chr* chr = static_cast<wld::chr::Chr*>(self->m_Owner->m_User);
    if (chr != nullptr && !chr->m_FollowsHit && !chr->m_MoveByOwner && !wld::fld::g_Manager->m_InBattle &&
        !pouch::g_PouchData->gameoverNoCheck) {
        chr->checkHit(&info, react);
    }
    if (info.m_Group != (u32)-1) {
        self->m_Owner->m_HitInfos.entry(info);
        if (place != -1 && info.m_Group != (u32)place) {
            info.m_Group = place;
            self->m_Owner->m_HitInfos.entry(info);
        }
    }
}

}  // namespace hit
}  // namespace collision

namespace wld {
namespace chr {

// The test of the two parts' placed shapes, without the group checks (chr::HitCheck).
// 0x71008c6f00
bool HitShape::Part::isHitting(Part* other, const math::Mtx43&, const math::Mtx43&) {
    using namespace collision::hit;
    const ShapeObj& a = *reinterpret_cast<const ShapeObj*>(this);
    const ShapeObj& b = *reinterpret_cast<const ShapeObj*>(other);
    ShapeCopy copyA(a);
    ShapeCopy copyB(b);
    f32 scale = collision::dbg::g_DebugFlag.m_ShapeMargin;
    static const ShapeVisitFn tableA[] = COLLISION_SHAPE_TABLE(PlacePartA);
    static const ShapeVisitFn tableB[] = COLLISION_SHAPE_TABLE(PlacePartB);
    if (a.m_Owner != nullptr) {
        PlaceContext context = {&a, scale};
        tableA[copyA.m_Kind](copyA.m_Shape, &context);
    }
    if (b.m_Owner != nullptr) {
        PlaceContext context = {&b, scale};
        tableB[copyB.m_Kind](copyB.m_Shape, &context);
    }
    return g_CollisionScene->checkShapes(ShapeType(copyA.m_Kind), ShapeType(copyB.m_Kind), copyA.m_Shape,
                                         copyB.m_Shape, nullptr);
}

}  // namespace chr
}  // namespace wld
