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
#include "wld/fld/chr_views.h"

namespace wld {
namespace fld {
namespace player {

/** Adds the cylinder `cyl` to `hitShape` as the part `name` in the group `group`; it touches nothing by itself. */
static inline collision::hit::ShapeObj* AddHammerShapePart(collision::object::ObjRoot* hitShape, std::string_view name,
                                                           const collision::shape::AACylinder& cyl, u32 group) {
    return hitShape->addCylinder(name, cyl, group, 0);
}

/** The same for a sphere. */
static inline collision::hit::ShapeObj* AddHammerShapePart(collision::object::ObjRoot* hitShape, std::string_view name,
                                                           const collision::shape::Sphere& sphere, u32 group) {
    return hitShape->addSphere(name, sphere, group, 0);
}

/**
 * Gives the player's hit part `name` the shape `value`, of the kind `kind`, and turns it on; adds the part to the group
 * `group` when there is none.
 */
template <typename T>
static inline void ActivateHammerShape(Player* player, std::string_view name, const T& value,
                                       collision::hit::ShapeKind kind, u32 group) {
    collision::hit::ShapeObj* part = player->m_HitShape->FindShape(name);
    if (part->m_Active) {
        collision::hit::ShapeObj* shape = part;
        // FAKE: the caller names the kind of the shape.
        T* target = reinterpret_cast<T*>(shape->m_Shape);
        shape->MarkChanged();
        shape->ClearShape();
        new (target) T(value);
        shape->m_ShapeKind = kind;
        shape->m_ShapeFuncs = &util::type_traits::SpecialFunctionsTemplate<T>::s_Instance;
        shape->m_Enabled = true;
    } else {
        AddHammerShapePart(player->m_HitShape, name, value, group)->m_BlocksMask = 0;
    }
}

}  // namespace player
}  // namespace fld
}  // namespace wld
