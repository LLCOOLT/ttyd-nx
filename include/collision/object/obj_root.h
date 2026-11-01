#pragma once

// A collision object (RTTI: collision::object::ObjRoot): the shapes and hit records of one
// character, kept in the shape manager's pool (0x110 bytes per object). Not mapped yet.

#include "types.h"

namespace collision {
namespace object {

class ObjRoot {
public:
    u8 pad_00[0x110];
};

}  // namespace object
}  // namespace collision
