// collision::object::ObjRoot: the shape list of a collision object and its bounding spheres
// (0x71008cb710-0x71008cc134).

#include "collision/object/obj_root.h"

#include <cmath>

#include "collision/hit/shape_visit.h"

namespace collision {
namespace object {

// The entry the searches return when there is no shape of the name: m_Active is false.
static hit::ShapeObj MakeEmptyShape() {
    hit::ShapeObj empty;
    empty.m_Active = false;
    return empty;
}

static hit::ShapeObj& EmptyShape() {
    static hit::ShapeObj s_Empty = MakeEmptyShape();
    return s_Empty;
}

// The entry of the list called `name`.
template <class Iterator>
static Iterator FindByName(Iterator begin, Iterator end, std::string_view name) {
    for (Iterator it = begin; it != end; ++it) {
        if (std::string_view((*it)->m_Name) == name) {
            return it;
        }
    }
    return end;
}

// 0x71008cb710
hit::ShapeObj* ObjRoot::FindShape(std::string_view name) {
    auto it = FindByName(m_Shapes.begin(), m_Shapes.end(), name);
    if (it != m_Shapes.end() && *it != nullptr) {
        return it->get();
    }
    return &EmptyShape();
}

// 0x71008cb85c
const hit::ShapeObj* ObjRoot::FindShape(std::string_view name) const {
    auto it = FindByName(m_Shapes.begin(), m_Shapes.end(), name);
    if (it != m_Shapes.end() && *it != nullptr) {
        return it->get();
    }
    return &EmptyShape();
}

// The bounding sphere of every shape (its own, or the object's when the object's are fixed);
// then the groups of the object when a shape joined or changed group, and, when a shape changed,
// the sphere around all the enabled shapes and that sphere in the world.
// 0x71008cb9a8
void ObjRoot::updateBounds() {
    for (auto it = m_Shapes.begin(); it != m_Shapes.end(); ++it) {
        hit::ShapeObj* shape = it->get();
        ObjRoot* owner = shape->m_Owner;
        if (owner == nullptr || !owner->m_FixedBounds) {
            hit::VisitShape(shape->m_ShapeKind, shape->m_Shape,
                            [&shape](auto& s) { hit::CalcShapeBounds(s, &shape); });
        } else {
            shape->m_HitPos = owner->m_BoundsCenter;
            shape->m_HitDistance = owner->m_BoundsRadius;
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
    if (m_FixedBounds || !m_Changed) {
        return;
    }
    m_BoundsRadius = 0.0f;
    for (auto it = m_Shapes.begin(); it != m_Shapes.end(); ++it) {
        hit::ShapeObj* shape = it->get();
        ObjRoot* owner = shape->m_Owner;
        if (owner != nullptr && !(owner->m_Enabled && owner->m_Active)) {
            continue;
        }
        if (!shape->m_Enabled || !shape->m_Active) {
            continue;
        }
        f32 radius = m_BoundsRadius;
        f32 other = shape->m_HitDistance;
        if (radius != 0.0f && other != 0.0f) {
            math::Vec3 d = shape->m_HitPos - m_BoundsCenter;
            f32 distanceSquared = d.LengthSquared();
            f32 gap = radius - other;
            if (!(distanceSquared < gap * gap)) {
                // Neither sphere holds the other: the sphere around both.
                f32 distance = std::sqrt(distanceSquared);
                f32 merged = (distance + radius + other) * 0.5f;
                if (distance != 0.0f) {
                    m_BoundsCenter = m_BoundsCenter + d * ((merged - radius) / distance);
                }
                m_BoundsRadius = merged;
                continue;
            }
        }
        // One sphere holds the other (or one is empty): keep the larger.
        if (other > radius) {
            m_BoundsCenter = shape->m_HitPos;
            m_BoundsRadius = other;
        }
    }
    m_Changed = false;
    // In the world: through the matrix, the radius scaled by the longest of its axes.
    f32 scaleSquared = std::fmax(math::Vec3(m_Matrix._m.val[0]).LengthSquared(),
                                 math::Vec3(m_Matrix._m.val[1]).LengthSquared());
    scaleSquared = std::fmax(scaleSquared, math::Vec3(m_Matrix._m.val[2]).LengthSquared());
    f32 scale = std::sqrt(scaleSquared);
    m_PrevBoundsCenter = m_Matrix.Transform(m_BoundsCenter);
    m_PrevBoundsRadius = m_BoundsRadius * scale;
}

// 0x71008cbc90
hit::ShapeObj* ShapeList::AddShape(std::unique_ptr<hit::ShapeObj>&& shape) {
    m_Items.push_back(std::move(shape));
    return m_Items.back().get();
}

// 0x71008cbe5c
// FAKE: noinline (docs/FAKES.md): main calls it out of line from its cross-TU callers.
__attribute__((noinline)) hit::ShapeObj* ShapeList::GetShape(std::string_view name) {
    auto it = FindByName(m_Items.begin(), m_Items.end(), name);
    if (it == m_Items.end()) {
        return nullptr;
    }
    return it->get();
}

// 0x71008cbf20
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
