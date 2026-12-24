// collision::object::ObjRoot: the shape list of a collision object and its bounding spheres.

#include "collision/object/obj_root.h"

#include <cmath>

#include "collision/hit/shape_visit.h"

namespace collision {
namespace object {

/** Makes the entry the searches return when there is no shape of the name: m_Active is false. */
static hit::ShapeObj MakeEmptyShape() {
    hit::ShapeObj empty;
    empty.m_Active = false;
    return empty;
}

/** The shape given for a name the object does not have. */
static hit::ShapeObj& EmptyShape() {
    static hit::ShapeObj s_Empty = MakeEmptyShape();
    return s_Empty;
}

/** The entry of the list called `name`. */
template <class Iterator>
static Iterator FindByName(Iterator begin, Iterator end, std::string_view name) {
    for (Iterator it = begin; it != end; ++it) {
        if (std::string_view((*it)->m_Name) == name) {
            return it;
        }
    }
    return end;
}

/** The shape called `name`, or an empty entry whose m_Active is false. */
hit::ShapeObj* ObjRoot::FindShape(std::string_view name) {
    auto it = FindByName(m_Shapes.begin(), m_Shapes.end(), name);
    if (it != m_Shapes.end() && *it != nullptr) {
        return it->get();
    }
    return &EmptyShape();
}

/** The shape called `name`, or an empty entry whose m_Active is false. */
const hit::ShapeObj* ObjRoot::FindShape(std::string_view name) const {
    auto it = FindByName(m_Shapes.begin(), m_Shapes.end(), name);
    if (it != m_Shapes.end() && *it != nullptr) {
        return it->get();
    }
    return &EmptyShape();
}

/** Whether the object is switched on. */
static inline bool IsObjOn(const ObjRoot& obj) {
    return obj.m_Enabled && obj.m_Active;
}

/**
 * The bounding sphere of every shape (its own, or the object's when the object's are fixed); then the groups
 * of the object when a shape joined or changed group, and, when a shape changed, the sphere around all the
 * enabled shapes and that sphere in the world.
 */
void ObjRoot::updateBounds() {
    for (auto& entry : m_Shapes) {
        hit::ShapeObj* shape = entry.get();
        ObjRoot* owner = shape->m_Owner;
        if (owner == nullptr || !owner->m_FixedBounds) {
            u8* body = shape->m_Shape;
            hit::ShapeObj* context = shape;
            COLLISION_VISIT_SHAPE(hit::CalcShapeBounds, shape->m_ShapeKind, body, &context);
        } else {
            shape->m_BoundsCenter = owner->m_BoundsCenter;
            shape->m_BoundsRadius = owner->m_BoundsRadius;
        }
    }
    if (m_Dirty) {
        u32 group = 0;
        u32 mask = 0;
        for (auto it = m_Shapes.begin(); it != m_Shapes.end(); ++it) {
            group |= (*it)->m_Group;
            mask |= (*it)->m_CollideMask;
        }
        m_Group = group;
        m_CollideMask = mask;
        m_Dirty = false;
    }
    if (!m_FixedBounds && m_Changed) {
        m_BoundsRadius = 0.0f;
        for (auto it = m_Shapes.begin(); it != m_Shapes.end(); ++it) {
            hit::ShapeObj* shape = it->get();
            ObjRoot* owner = shape->m_Owner;
            if (owner != nullptr && !IsObjOn(*owner)) {
                continue;
            }
            if (!shape->m_Enabled || !shape->m_Active) {
                continue;
            }
            math::Vec3 d = shape->m_BoundsCenter - m_BoundsCenter;
            f32 radius = m_BoundsRadius;
            f32 other = shape->m_BoundsRadius;
            if (radius != 0.0f && other != 0.0f) {
                f32 gap = radius - other;
                f32 gapSquared = gap * gap;
                f32 distanceSquared = d.LengthSquared();
                if (!(distanceSquared < gapSquared)) {
                    // Neither sphere holds the other: the sphere around both.
                    f32 distance = d.Length();
                    f32 merged = (radius + other + distance) * 0.5f;
                    bool nonZero = distanceSquared != 0.0f;
                    math::Vec3 dir = d;
                    dir.Normalize();
                    if (!nonZero) {
                        dir = math::Vec3(0.0f, 0.0f, 0.0f);
                    }
                    m_BoundsCenter = m_BoundsCenter + dir * (merged - radius);
                    m_BoundsRadius = merged;
                    continue;
                }
            }
            // One sphere holds the other (or one is empty): keep the larger.
            if (radius < other) {
                m_BoundsCenter = shape->m_BoundsCenter;
                m_BoundsRadius = shape->m_BoundsRadius;
            }
        }
        m_Changed = false;
    }
    // In the world: through the matrix, the radius scaled by the longest of its axes.
    f32 scaleSquared = std::max({math::Vec3(m_Matrix._m.val[0]).LengthSquared(),
                                 math::Vec3(m_Matrix._m.val[1]).LengthSquared(),
                                 math::Vec3(m_Matrix._m.val[2]).LengthSquared()});
    f32 scale = std::sqrt(scaleSquared);
    m_WorldBoundsCenter = m_Matrix.Transform(m_BoundsCenter);
    m_WorldBoundsRadius = m_BoundsRadius * scale;
}

/** Appends `shape` and returns it. */
hit::ShapeObj* ShapeList::AddShape(std::unique_ptr<hit::ShapeObj>&& shape) {
    m_Items.push_back(std::move(shape));
    return m_Items.back().get();
}

/** The shape called `name`, or null. */
// FAKE: noinline: the original calls it from other files, where the compiler would copy it into them.
__attribute__((noinline)) hit::ShapeObj* ShapeList::GetShape(std::string_view name) {
    auto it = FindByName(m_Items.begin(), m_Items.end(), name);
    if (it == m_Items.end()) {
        return nullptr;
    }
    return it->get();
}

/** Deletes the shape called `name`; false when there is none. */
bool ShapeList::RemoveShape(std::string_view name) {
    auto it = FindByName(m_Items.begin(), m_Items.end(), name);
    if (it == m_Items.end()) {
        return false;
    }
    m_Items.erase(it);
    return true;
}

}  // namespace object
}  // namespace collision
