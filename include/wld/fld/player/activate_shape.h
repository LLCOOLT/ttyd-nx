#pragma once

// Gives a part of a character's hit shape a new shape: the part is changed in place when it is
// already registered, otherwise it is added (the hammer's and the hip attack's impact shapes).

#include <new>
#include <string_view>

#include "collision/hit/shape_obj.h"
#include "collision/object/obj_root.h"
#include "collision/shape/shape.h"
#include "collision/special_functions.h"
#include "wld/chr/chr.h"

namespace wld {
namespace fld {
namespace player {

// Dispatches hit-shape creation to `addCylinder` or `addSphere` for `ActivateHammerShape`.
static inline chr::HitShape::Part* AddHammerShapePart(chr::HitShape* hitShape, std::string_view name,
                                                      const collision::shape::AACylinder& cyl, u32 group) {
    return hitShape->addCylinder(name, cyl, group, 0);
}

static inline chr::HitShape::Part* AddHammerShapePart(chr::HitShape* hitShape, std::string_view name,
                                                      const collision::shape::Sphere& sphere, u32 group) {
    return hitShape->addSphere(name, sphere, group, 0);
}

// Re-equips an existing hammer hit-shape part in place or adds a new one when inactive.
template <typename T>
static inline void ActivateHammerShape(Player* player, std::string_view name, const T& value,
                                       collision::hit::ShapeKind kind, u32 group) {
    // chr::FindPart written out: with a call of it here Player::updateHammerHit and HipAttack::update
    // come out shorter than main's.
    chr::HitShape::Part* part = reinterpret_cast<chr::HitShape::Part*>(
        reinterpret_cast<collision::object::ObjRoot*>(player->m_HitShape)->FindShape(name));
    if (part->reactionActive) {
        collision::hit::ShapeObj* shape = reinterpret_cast<collision::hit::ShapeObj*>(part);
        T* target = reinterpret_cast<T*>(shape->m_Shape);
        shape->MarkChanged();
        shape->ClearShape();
        new (target) T(value);
        shape->m_ShapeKind = kind;
        shape->m_ShapeFuncs = &util::type_traits::SpecialFunctionsTemplate<T>::s_Instance;
        shape->m_Enabled = true;
    } else {
        AddHammerShapePart(player->m_HitShape, name, value, group)->reaction = 0;
    }
}

}  // namespace player
}  // namespace fld
}  // namespace wld
