#pragma once

// A collision object (wld::chr::Chr::m_HitShape): the shapes and hit records of one character, kept in the shape
// manager's pool.

#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "collision/hit/hit_info.h"
#include "collision/hit/shape_obj.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "types.h"

namespace wld {
namespace chr {
class Chr;
}  // namespace chr
}  // namespace wld

namespace collision {
namespace object {

/** The shapes of an object (ObjRoot::m_Shapes). */
class ShapeList {
public:
    using Container = std::vector<std::unique_ptr<hit::ShapeObj>>;

    /** Appends `shape` and returns it. */
    hit::ShapeObj* AddShape(std::unique_ptr<hit::ShapeObj>&& shape);
    /** The shape called `name`, or null. */
    hit::ShapeObj* GetShape(std::string_view name);
    /** Deletes the shape called `name`; false when there is none. */
    bool RemoveShape(std::string_view name);

    Container::iterator begin() { return m_Items.begin(); }
    Container::iterator end() { return m_Items.end(); }
    Container::const_iterator begin() const { return m_Items.begin(); }
    Container::const_iterator end() const { return m_Items.end(); }
    bool empty() const { return m_Items.empty(); }
    std::unique_ptr<hit::ShapeObj>& operator[](size_t i) { return m_Items[i]; }

    Container m_Items;  // 0x00
};
static_assert(sizeof(ShapeList) == 0x18, "ShapeList layout");

class ObjRoot {
public:
    ObjRoot()
        : m_Name(), m_Chr(nullptr), m_Shapes(), m_HitInfos(), m_Matrix(math::Mtx43::Identity()), m_BoundsCenter(),
          m_BoundsRadius(__builtin_inff()), m_WorldBoundsCenter(), m_WorldBoundsRadius(__builtin_inff()), m_Group(0),
          m_CollideMask(0), m_Enabled(true), m_FixedBounds(false), m_Dirty(false), m_Changed(false), m_Active(true) {}
    ~ObjRoot();

    /** The shape called `name`, or an empty entry whose m_Active is false. */
    hit::ShapeObj* FindShape(std::string_view name);
    /** The same search for a const object. */
    const hit::ShapeObj* FindShape(std::string_view name) const;
    /**
     * The bounding spheres of the shapes and of the object, in its space and in the world
     * (wld::chr::Chr::updateHitShapeMtx).
     */
    void updateBounds();

    /** A box: its half size and its placement (a collision::shape::YAOBB). */
    struct Box {
        math::Vec3 halfSize;
        math::Vec3 rows[3];  // the box's axes and offset, row by row
        math::Vec3 offset;
    };
    /** A collision mesh as addMesh takes it (a collision::SMesh): the mesh data it refers to, then its placement. */
    struct MeshDesc {
        MeshDesc() : offset(0.0f, 0.0f, 0.0f), radius(std::numeric_limits<f32>::infinity()), enabled(true),
                     extra(0.0f, 0.0f, 0.0f) {}
        /** An enabled part of `partData` without a bound (MapBase::load's collision mesh). */
        template <class T>
        explicit MeshDesc(const std::shared_ptr<T>& partData)
            : data(partData), radius(std::numeric_limits<f32>::infinity()), enabled(true) {}
        /** A disabled sphere part of `partData` (Mobj::init's collision mesh). */
        template <class T>
        MeshDesc(const std::shared_ptr<T>& partData, const math::Vec3& center, f32 partRadius)
            : data(partData), offset(center), radius(partRadius), enabled(false), extra(center) {}
        std::weak_ptr<void> data;  // 0x00
        math::Vec3 offset;         // 0x10
        f32 radius;                // 0x20
        bool enabled;              // 0x24
        math::Vec3 extra;          // 0x30
    };

    /** Adds the box `box` called `name` to `group`, colliding with the groups of `mask` (party.cpp). */
    hit::ShapeObj* addBox(std::string_view name, const Box& box, u32 group, u32 mask);
    /** The same for a sphere (src/wld/fld/col/manager.cpp). */
    hit::ShapeObj* addSphere(std::string_view name, const shape::Sphere& sphere, u32 group, u32 mask);
    /** The same for an upright cylinder (hammer.cpp). */
    hit::ShapeObj* addCylinder(std::string_view name, const shape::AACylinder& cylinder, u32 group, u32 mask);
    /** The same for a collision mesh (mobj.cpp). */
    hit::ShapeObj* addMesh(std::string_view name, const MeshDesc& desc, u32 group, u32 mask);

    /** Sets the groups every shape collides with, and those new shapes get (mobj::EnableShapeHitMaskParty). */
    void setCollideMask(u32 mask) {
        for (ShapeList::Container::iterator it = m_Shapes.begin(), end = m_Shapes.end(); it != end; ++it) {
            (*it)->SetCollideMask(mask);
        }
        m_CollideMask = mask;
    }

    /** Whether the object takes part in the collisions: both flags are set (chr::IsEnabledHit). */
    bool isEnabled() const { return m_Enabled && m_Active; }

    std::string m_Name;  // 0x00
    wld::chr::Chr* m_Chr;  // 0x18: cleared when the object is removed (ShapeObjManager::removeObj)
    ShapeList m_Shapes;  // 0x20
    hit::HitInfoList m_HitInfos;                            // 0x38
    u8 pad_78[0x80 - 0x78];
    math::Mtx43 m_Matrix;           // 0x80
    // The bounding sphere of the enabled shapes, in the object's space and in the world.
    math::Vec3 m_BoundsCenter;      // 0xc0
    f32 m_BoundsRadius;             // 0xd0
    math::Vec3 m_WorldBoundsCenter;  // 0xe0
    f32 m_WorldBoundsRadius;         // 0xf0
    u8 pad_f4[0x100 - 0xf4];
    // The groups of the shapes (bit 0: the character is pushed out of the shapes it meets,
    // hit::CollisionStep::entryResults).
    u32 m_Group;                    // 0x100
    u32 m_CollideMask;              // 0x104: the mask the shapes added later get
    bool m_Enabled;                 // 0x108 (chr::EnableHit, DisableHit)
    bool m_FixedBounds;  // 0x109: the shapes take the object's bounds instead of their own (updateBounds)
    bool m_Dirty;    // 0x10a: a shape was added, or its group changed
    bool m_Changed;  // 0x10b: a shape changed
    bool m_Active;   // 0x10c
};
static_assert(sizeof(ObjRoot) == 0x110, "ObjRoot layout");
static_assert(offsetof(ObjRoot, m_Active) == 0x10c, "ObjRoot layout");
static_assert(sizeof(ObjRoot::Box) == 0x50, "ObjRoot::Box layout");
static_assert(sizeof(ObjRoot::MeshDesc) == 0x40, "ObjRoot::MeshDesc layout");

}  // namespace object

namespace hit {

inline void ShapeObj::MarkChanged() {
    if (m_Owner != nullptr) {
        m_Owner->m_Changed = true;
    }
}

inline void ShapeObj::SetGroup(u32 group) {
    m_Group = group;
    if (m_Owner != nullptr) {
        m_Owner->m_Dirty = true;
    }
}

inline void ShapeObj::SetGroupMarked(u32 group) {
    if (m_Owner != nullptr) {
        m_Owner->m_Dirty = true;
    }
    m_Group = group;
}

inline void ShapeObj::SetCollideMask(u32 mask) {
    if (m_Owner != nullptr) {
        m_Owner->m_Dirty = true;
    }
    m_CollideMask = mask;
}

inline void ShapeObj::SetPlayerHit(bool on) {
    SetCollideMask(on ? (m_CollideMask | SHAPE_GROUP_PLAYER) : (m_CollideMask & ~SHAPE_GROUP_PLAYER));
    if (m_Group != SHAPE_GROUP_MOBJ) {
        m_BlocksMask = on ? (m_BlocksMask | SHAPE_GROUP_PLAYER) : (m_BlocksMask & ~SHAPE_GROUP_PLAYER);
    }
}

}  // namespace hit
}  // namespace collision
