#pragma once

// A collision object (RTTI: collision::object::ObjRoot): the shapes and hit records of one
// character, kept in the shape manager's pool (0x110 bytes per object). The same object is
// wld::chr::HitShape seen from the field's side (Chr::m_HitShape).

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "collision/hit/hit_info.h"
#include "collision/hit/shape_obj.h"
#include "math/matrix.h"
#include "math/vector.h"
#include "types.h"

namespace collision {
namespace object {

// The shapes of an object (ObjRoot::m_Shapes, 0x18 bytes). main calls AddShape, GetShape and
// RemoveShape with the list itself, which starts with the vector.
class ShapeList {
public:
    using Container = std::vector<std::unique_ptr<hit::ShapeObj>>;

    // Appends `shape` and returns it (0x71008cbc90).
    hit::ShapeObj* AddShape(std::unique_ptr<hit::ShapeObj>&& shape);
    // The shape called `name`, or null (0x71008cbe5c).
    hit::ShapeObj* GetShape(std::string_view name);
    // Deletes the shape called `name`; false when there is none (0x71008cbf20).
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
        : m_Name(), m_User(nullptr), m_Shapes(), m_HitInfos(), m_Matrix(math::Mtx43::Identity()), m_BoundsCenter(),
          m_BoundsRadius(__builtin_inff()), m_PrevBoundsCenter(), m_PrevBoundsRadius(__builtin_inff()), m_Group(0),
          m_CollideMask(0), m_Enabled(true), m_FixedBounds(false), m_Dirty(false), m_Changed(false), m_Active(true) {}
    ~ObjRoot();  // 0x710022767c

    // The shape called `name`, or an empty entry whose m_Active is false (0x71008cb710;
    // wld::chr::FindPart from the character's side).
    hit::ShapeObj* FindShape(std::string_view name);
    // The same search for a const object (0x71008cb85c).
    const hit::ShapeObj* FindShape(std::string_view name) const;
    // The bounding spheres of the shapes and of the object, in its space and in the world
    // (0x71008cb9a8; wld::chr::Chr::updateHitShapeMtx).
    void updateBounds();

    std::string m_Name;  // 0x00
    void* m_User;  // 0x18: cleared when the object is removed (ShapeObjManager::removeObj)
    ShapeList m_Shapes;  // 0x20
    hit::HitInfoList m_HitInfos;                            // 0x38
    u8 pad_78[0x80 - 0x78];
    math::Mtx43 m_Matrix;           // 0x80
    math::Vec3 m_BoundsCenter;      // 0xc0
    f32 m_BoundsRadius;             // 0xd0
    math::Vec3 m_PrevBoundsCenter;  // 0xe0
    f32 m_PrevBoundsRadius;         // 0xf0
    u8 pad_f4[0x100 - 0xf4];
    u32 m_Group;                    // 0x100
    u32 m_CollideMask;              // 0x104: the mask the shapes added later get
    bool m_Enabled;                 // 0x108
    bool m_FixedBounds;  // 0x109: the shapes take the object's bounds instead of their own (updateBounds)
    bool m_Dirty;    // 0x10a: a shape was added, or its group changed
    bool m_Changed;  // 0x10b: a shape changed
    bool m_Active;   // 0x10c
};
static_assert(sizeof(ObjRoot) == 0x110, "ObjRoot layout");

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

}  // namespace hit
}  // namespace collision
