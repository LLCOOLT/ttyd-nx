#pragma once

// The field's bounding shapes (RTTI wld::fld::col::Manager): named boxes and spheres the map
// and the scripts place (gmap::IsExistBoundingShape, AddBoundingBox, ...). Only what the written
// functions use is mapped.

#include <string>
#include <vector>

#include "collision/shape/shape.h"
#include "math/vector.h"
#include "types.h"

namespace wld {
namespace fld {
namespace col {

// The kinds of BoundingShape::m_Type that the field's shapes use.
const s32 BOUNDING_SHAPE_SPHERE = 2;
const s32 BOUNDING_SHAPE_BOX = 6;

// A shape registered with the collision (the class is not mapped).
struct BoundingShape {
    u8 pad_0[0x30];
    union {
        collision::shape::Sphere m_Sphere;  // 0x30, BOUNDING_SHAPE_SPHERE
        collision::shape::OBB m_Box;        // 0x30, BOUNDING_SHAPE_BOX
    };
    s32 m_Type;  // 0x80
};

class Manager {
public:
    // One named shape (0x50 bytes).
    struct Entry {
        std::string m_Name;        // 0x0: may end in a priority number
        std::string m_Attribute;   // 0x18: what findAttribute returns
        std::string m_Label;       // 0x30
        BoundingShape* m_Shape;    // 0x48
    };

    virtual ~Manager();  // 0x71003dae3c

    // The attribute of the shape that contains `pos` and whose name holds the highest number, or
    // null (0x71003dd5fc).
    const char* findAttribute(const math::Vec3& pos);

    bool m_Initialized;  // 0x8
    std::vector<Entry> m_Entries;  // 0x10
};

}  // namespace col
}  // namespace fld
}  // namespace wld
