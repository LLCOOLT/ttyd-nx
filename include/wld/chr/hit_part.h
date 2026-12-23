#pragma once

// The parts of a character's hit shape by name.

#include <string_view>

#include "collision/object/obj_root.h"
#include "wld/chr/chr.h"

namespace wld {
namespace chr {

// The part of `shape` called `name`, or the empty one (reactionActive false) when it has none. HitShape
// is the character's view of a collision::object::ObjRoot, and its parts are the object's ShapeObjs:
// the search is ObjRoot::FindShape (0x71008cc100).
static inline HitShape::Part* FindPart(HitShape* shape, std::string_view name) {
    return reinterpret_cast<HitShape::Part*>(reinterpret_cast<collision::object::ObjRoot*>(shape)->FindShape(name));
}

}  // namespace chr
}  // namespace wld
