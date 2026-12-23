#pragma once

// The parts of a character's hit shape by name.

#include <string_view>

#include "collision/object/obj_root.h"

namespace wld {
namespace chr {

/** The shape of `shape` called `name`, or the empty one (m_Active false) when it has none (ObjRoot::FindShape). */
static inline collision::hit::ShapeObj* FindPart(collision::object::ObjRoot* shape, std::string_view name) {
    return shape->FindShape(name);
}

}  // namespace chr
}  // namespace wld
