#pragma once

// The field's bounding shapes (RTTI wld::fld::col::Manager): named boxes and spheres the map
// and the scripts place (gmap::IsExistBoundingShape, AddBoundingBox, ...). Only what the written
// functions use is mapped.

#include <string>
#include <vector>

#include <string_view>

#include "collision/shape/shape.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "types.h"
#include "wld/chr/chr.h"

namespace wld {
namespace fld {
namespace col {

// The kinds of BoundingShape::m_Type that the field's shapes use.
const s32 BOUNDING_SHAPE_SPHERE = 2;
const s32 BOUNDING_SHAPE_CYLINDER = 4;  // the hammer's shake and impact shapes
const s32 BOUNDING_SHAPE_BOX = 6;

// A shape registered with the collision (0xd0 bytes; the class is not mapped). It is the object
// chr::HitShape::Part names from the character side: a map's parts are the Gmap's HitShape's.
struct BoundingShape {
    // Leaves the shape union to the maker (chr::HitShape::addPart builds its description in it).
    BoundingShape() {}
    ~BoundingShape() {}

    // Marks the owner's shapes read (HitShape::Part::getRadius does the same).
    void markRead() {
        if (m_Owner != nullptr) {
            m_Owner->sizeRead = true;
        }
    }

    // Turns the shape's collision on or off (setEnabledBoundingShape).
    void setEnabled(bool enabled) { m_Enabled = enabled; }

    std::string m_Name;  // 0x0
    chr::HitShape* m_Owner;  // 0x18
    bool m_Enabled;  // 0x20: setEnabledBoundingShape
    bool m_Active;   // 0x21: the lookups skip the shape while it is clear
    u8 pad_22[0x30 - 0x22];
    union {
        collision::shape::Sphere m_Sphere;  // 0x30, BOUNDING_SHAPE_SPHERE
        collision::shape::OBB m_Box;        // 0x30, BOUNDING_SHAPE_BOX
        collision::shape::AACylinder m_Cylinder;  // 0x30, BOUNDING_SHAPE_CYLINDER
    };
    s32 m_Type;  // 0x80
    u8 pad_84[0x88 - 0x84];
    // The shape kind's tests (a static object per kind; not mapped).
    const void* m_Kind;  // 0x88
    u32 m_Group;  // 0x90: SHAPE_GROUP_MAP for the map's shapes
    u32 m_Mask;   // 0x94
    u8 pad_98[0xd0 - 0x98];
};
static_assert(sizeof(BoundingShape) == 0xd0, "BoundingShape layout");
static_assert(offsetof(BoundingShape, m_Box) == 0x30, "BoundingShape layout");
static_assert(offsetof(BoundingShape, m_Mask) == 0x94, "BoundingShape layout");

// The group and collision mask of the shapes the field adds.
const u32 SHAPE_GROUP_MAP = 0x200;
const u32 SHAPE_MASK_MAP = 0x10001;

class Manager {
public:
    // One named shape (0x50 bytes).
    struct Entry {
        std::string m_Name;        // 0x0: may end in a priority number
        std::string m_Attribute;   // 0x18: what findAttribute returns
        std::string m_Label;       // 0x30
        BoundingShape* m_Shape;    // 0x48
    };

    // Out of line next to the destructor: inline here, the constructing unit's copy of the vtable
    // makes it preemptible and ~Manager stores it through the GOT.
    Manager();
    virtual ~Manager();  // 0x71003dae3c

    void initialize() {
        if (!m_Initialized) {
            m_Initialized = true;
        }
    }
    // Drops every shape and the map's collision, once initialized (0x71003db030).
    void finalize();
    // Drops every shape (0x71003db170).
    void clear();

    // The attribute of the shape that contains `pos` and whose name holds the highest number, or
    // null (0x71003dd5fc).
    const char* findAttribute(const math::Vec3& pos);

    // The bounding shape called `name` (gmap::IsExistBoundingShape, GetBoundingShapePos,
    // GetBoundingShapeSize, IsContainBoundingBox, SetBoundingShapePos, AddBoundingBox,
    // SetEnabledBoundingShape; 0x71003db250, 0x71003db6d4, 0x71003dbd1c, 0x71003dc3c8,
    // 0x71003ddd0c, 0x71003de3e4, 0x71003deec8). The map's boxes come first, then the Gmap's parts.
    bool isExistBoundingShape(const std::string& name);
    math::Vec3 getBoundingShapePos(const std::string& name);
    math::Vec3 getBoundingShapeSize(const std::string& name);
    bool isContainBoundingBox(const std::string& name, const math::Vec3& pos, f32 expand);
    bool setBoundingShapePos(const std::string& name, const math::Vec3& pos);
    bool addBoundingBox(const std::string& name, const math::Vec3& center, const math::Vec3& bounds,
                        const math::Mtx43& rotmtx, const std::string& group = "",
                        const std::string& attribute = "");
    // AddBoundingBox's sphere (0x71003deaac).
    bool addBoundingSphere(const std::string& name, const math::Vec3& center, f32 radius,
                           const std::string& group, const std::string& attribute);
    void setEnabledBoundingShape(std::string_view name, bool enabled);
    // The name of the map box whose name holds `keyword` and that contains `pos` (grown by
    // `expand`), or "" (0x71003dcc1c; the player's walk and run speeds).
    std::string_view findHitShape(const std::string& keyword, const math::Vec3& pos, f32 expand);

    bool m_Initialized;  // 0x8
    std::vector<Entry> m_Entries;  // 0x10
};
static_assert(sizeof(Manager) == 0x28, "Manager layout");
static_assert(offsetof(Manager, m_Entries) == 0x10, "Manager layout");
static_assert(sizeof(Manager::Entry) == 0x50, "Manager::Entry layout");
static_assert(offsetof(Manager::Entry, m_Shape) == 0x48, "Manager::Entry layout");

// The field manager's findHitShape (src/wld/fld/col/manager.cpp). Callers in other files go
// through it: inlined, its call never sets `this` and keeps no destructor of the keyword.
std::string_view FindHitShape(const std::string& keyword, const math::Vec3& pos, f32 expand);

// The field's bounding shapes, while a field exists (0x71025468b0).
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

}  // namespace col
}  // namespace fld
}  // namespace wld
