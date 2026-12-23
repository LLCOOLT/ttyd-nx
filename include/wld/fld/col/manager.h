#pragma once

// The field's bounding shapes (RTTI wld::fld::col::Manager): named boxes and spheres the map
// and the scripts place (gmap::IsExistBoundingShape, AddBoundingBox, ...). Only what the written
// functions use is mapped.

#include <string>
#include <vector>

#include <string_view>

#include "collision/hit/shape_obj.h"
#include "collision/shape/shape.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "types.h"
#include "wld/chr/chr.h"

namespace wld {
namespace fld {
namespace col {

// The groups the areas the field adds collide with (their own is collision::hit::SHAPE_GROUP_AREA).
const u32 AREA_COLLIDE_MASK = 0x10001;

class Manager {
public:
    // One named shape (0x50 bytes).
    struct Entry {
        std::string m_Name;        // 0x0: may end in a priority number
        std::string m_Attribute;   // 0x18: what findAttribute returns
        std::string m_Label;       // 0x30
        collision::hit::ShapeObj* m_Shape;  // 0x48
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
