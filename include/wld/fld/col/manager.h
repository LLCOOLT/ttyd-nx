#pragma once

// The field's bounding shapes (RTTI wld::fld::col::Manager): named boxes and spheres the map
// and the scripts place (gmap::IsExistBoundingShape, AddBoundingBox, ...).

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
const u32 AREA_COLLIDE_MASK = collision::hit::SHAPE_GROUP_PLAYER | collision::hit::SHAPE_GROUP_ATTACK;

/** The bounding shapes the scripts add to the map, and the lookups of the map's own by name. */
class Manager {
public:
    /** One named shape (0x50 bytes). */
    struct Entry {
        std::string m_Name;        // 0x0: may end in a priority number
        // The two texts the script gives an area. The names are invented.
        std::string m_Attribute;   // 0x18: the script's `group`: what findAttribute returns
        std::string m_Label;       // 0x30: the script's `attribute`: "Party", or where Mario is put back instead
        collision::hit::ShapeObj* m_Shape;  // 0x48
    };

    Manager();
    virtual ~Manager();

    void initialize() {
        if (!m_Initialized) {
            m_Initialized = true;
        }
    }
    /** Drops every shape and the map's collision, once initialized. */
    void finalize();
    /** Drops every shape. */
    void clear();

    /** The attribute of the shape that contains `pos` and whose name holds the highest number, or null. */
    const char* findAttribute(const math::Vec3& pos);

    /**
     * The bounding shape called `name`: whether there is one, its centre, its half size, whether it holds `pos` when
     * grown by `expand`, and its new place; adding a box or a sphere, and turning one on or off (the script functions
     * of the same names in `gmap`). The map file's shapes come first, then those of the map object.
     */
    bool isExistBoundingShape(const std::string& name);
    math::Vec3 getBoundingShapePos(const std::string& name);
    math::Vec3 getBoundingShapeSize(const std::string& name);
    bool isContainBoundingBox(const std::string& name, const math::Vec3& pos, f32 expand);
    bool setBoundingShapePos(const std::string& name, const math::Vec3& pos);
    bool addBoundingBox(const std::string& name, const math::Vec3& center, const math::Vec3& bounds,
                        const math::Mtx43& rotmtx, const std::string& group = "",
                        const std::string& attribute = "");
    /** AddBoundingBox's sphere. */
    bool addBoundingSphere(const std::string& name, const math::Vec3& center, f32 radius,
                           const std::string& group, const std::string& attribute);
    void setEnabledBoundingShape(std::string_view name, bool enabled);
    /**
     * The name of the first shape of the map whose name holds `keyword` and that contains `pos`, or "" (the player's
     * walk and run speeds). The shapes count as larger by `expand`, but not the spheres of the map object.
     */
    std::string_view findHitShape(const std::string& keyword, const math::Vec3& pos, f32 expand);

    bool m_Initialized;  // 0x8
    std::vector<Entry> m_Entries;  // 0x10
};
static_assert(sizeof(Manager) == 0x28, "Manager layout");
static_assert(offsetof(Manager, m_Entries) == 0x10, "Manager layout");
static_assert(sizeof(Manager::Entry) == 0x50, "Manager::Entry layout");
static_assert(offsetof(Manager::Entry, m_Shape) == 0x48, "Manager::Entry layout");

/** The field manager's findHitShape, for callers in other files. */
std::string_view FindHitShape(const std::string& keyword, const math::Vec3& pos, f32 expand);

// The field's bounding shapes, while a field exists.
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

}  // namespace col
}  // namespace fld
}  // namespace wld
