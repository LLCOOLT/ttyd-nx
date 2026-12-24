// The controllers that build and move a character's collision shape, one class for each kind of shape.

#include "collision/hit/shape_obj_ctrl.h"

#include <memory>
#include <string>
#include <utility>

#include "collision/hit/shape_obj.h"
#include "collision/object/obj_root.h"
#include "collision/shape/shape.h"
#include "math/matrix.h"
#include "collision/special_functions.h"
#include "wld/chr/chr.h"

namespace collision {
namespace hit {

/** The name of the entry each controller keeps its shape in. */
static const char sShapeName[] = ".";

/** Gives `obj` an entry "." holding a default T, or turns its entry into one. */
// FAKE: always_inline: the original has a copy at every use.
template <class T>
__attribute__((always_inline)) void PrepareShapeBody(object::ObjRoot* obj) {
    if (!obj->FindShape(sShapeName)->m_Active) {
        std::string name(sShapeName);
        ShapeObj* entry = new ShapeObj;
        entry->SetShape<T>();
        std::unique_ptr<ShapeObj> shape(entry);
        ShapeObj* added = obj->m_Shapes.AddShape(std::move(shape));
        obj->m_Changed = true;
        added->m_Name.assign(name.data(), name.size());
        added->m_Owner = obj;
        obj->m_Dirty = true;
        added->SetGroup(0);
        added->m_CollideMask = 0;
    } else if (obj->FindShape(sShapeName)->m_ShapeKind != ShapeKindOf<T>::value) {
        obj->FindShape(sShapeName)->ReplaceShape<T>();
    }
}

/** Gives `obj` a shape of the kind T, once. */
template <class T>
void PrepareShapeLocal(object::ObjRoot* obj) {
    PrepareShapeBody<T>(obj);
}

/** PrepareShapeBody for the shapes of 32 bytes (Segment and AABB), whose new entry is filled by hand. */
// FAKE: always_inline: the original has a copy at every use.
template <class T>
__attribute__((always_inline)) void PrepareShapeLocal32(object::ObjRoot* obj) {
    if (!obj->FindShape(sShapeName)->m_Active) {
        struct RawString {
            union {
                std::string str;
            };
            RawString() {}
            ~RawString() { str.~basic_string(); }
        } name;
        struct RawUniquePtr {
            union {
                std::unique_ptr<ShapeObj> ptr;
            };
            RawUniquePtr() {}
            ~RawUniquePtr() { ptr.~unique_ptr(); }
        } shape;
        alignas(16) T tmp{};
        // FAKE: the annotation hides `0` from the optimiser.
        int idx = __builtin_annotation(0, "fake");
        const u64* srcEnd = reinterpret_cast<const u64*>(&tmp) + 2 + idx;
        new (&name.str) std::string(sShapeName);
        ShapeObj* entry = new ShapeObj;
        __builtin_memset(entry->m_Shape, 0, 16);
        __builtin_memcpy(entry->m_Shape + 16, srcEnd, 16);
        entry->m_ShapeKind = ShapeKindOf<T>::value;
        entry->m_ShapeFuncs = &util::type_traits::SpecialFunctionsTemplate<T>::s_Instance;
        new (&shape.ptr) std::unique_ptr<ShapeObj>(entry);
        ShapeObj* added = obj->m_Shapes.AddShape(std::move(shape.ptr));
        obj->m_Changed = true;
        added->m_Name.assign(name.str.data(), name.str.size());
        added->m_Owner = obj;
        obj->m_Dirty = true;
        added->SetGroup(0);
        added->m_CollideMask = 0;
    } else if (obj->FindShape(sShapeName)->m_ShapeKind != ShapeKindOf<T>::value) {
        obj->FindShape(sShapeName)->ReplaceShape<T>();
    }
}

/** Gives `obj` a segment, once. */
template <>
void PrepareShapeLocal<shape::Segment>(object::ObjRoot* obj) {
    PrepareShapeLocal32<shape::Segment>(obj);
}

/** Gives `obj` an axis-aligned box, once. */
template <>
void PrepareShapeLocal<shape::AABB>(object::ObjRoot* obj) {
    PrepareShapeLocal32<shape::AABB>(obj);
}

/** Gives `obj` a segment of the character's hit size. */
void SegmentCtrl::Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE: the assume keeps the offset one vector load instead of three float loads.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Attach(obj, chr.m_HitWidth, chr.m_HitHeight, chr.m_HitDepth, off[0], off[1], off[2]);
}

/** Gives `obj` a segment of the given size and offset. */
void SegmentCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                         f32 offsetZ) {
    PrepareShapeLocal<shape::Segment>(obj);
    Resize(obj->FindShape(sShapeName), width, height, depth, offsetX, offsetY, offsetZ);
}

/** Makes the segment `shape` anew with the given size and offset. */
void SegmentCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                         f32 offsetZ) {
    shape::Segment& segment = shape->SetShape<shape::Segment>();
    math::Vec3 start;
    start.set_x(offsetX);
    start.set_y(offsetY);
    start.set_z(offsetZ);
    math::Vec3 end;
    end.set_x(offsetX);
    end.set_y(height + offsetY);
    end.set_z(offsetZ);
    segment.start = start;
    segment.end = end;
}

/** Puts the segment of `obj` at the position (x, y, z). */
void SegmentCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {
    ShapeObj* shape = obj->FindShape(sShapeName);
    shape->MarkChanged();
    shape::Segment& segment = shape->GetShape<shape::Segment>();
    math::Vec3 delta = segment.end - segment.start;
    math::Vec3 start;
    start.set_x(x);
    start.set_y(y);
    start.set_z(z);
    math::Vec3 end;
    end.set_x(delta.get_x() + x);
    end.set_y(delta.get_y() + y);
    end.set_z(delta.get_z() + z);
    segment.start = start;
    segment.end = end;
}

/** Puts the segment of `obj` where the character stands. */
void SegmentCtrl::Move(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE: the assume keeps the offset one vector load instead of three float loads.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Move(obj, off[0], off[1], off[2]);
}

/** Gives `obj` a sphere of the character's hit size. */
void SphereCtrl::Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE: the assume keeps the offset one vector load instead of three float loads.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Attach(obj, chr.m_HitWidth, chr.m_HitHeight, chr.m_HitDepth, off[0], off[1], off[2]);
}

/** Gives `obj` a sphere of the given size and offset. */
void SphereCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                        f32 offsetZ) {
    PrepareShapeLocal<shape::Sphere>(obj);
    Resize(obj->FindShape(sShapeName), width, height, depth, offsetX, offsetY, offsetZ);
}

/** Makes the sphere `shape` anew with the given size and offset. */
void SphereCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                        f32 offsetZ) {
    shape::Sphere& sphere = shape->SetShape<shape::Sphere>();
    sphere.radius = width * 0.5f;
    sphere.center = math::Vec3(offsetX, offsetY, offsetZ);
}

/** Puts the sphere of `obj` at the position (x, y, z). */
void SphereCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {
    ShapeObj* shape = obj->FindShape(sShapeName);
    shape->MarkChanged();
    shape->GetShape<shape::Sphere>().center = math::Vec3(x, y, z);
}

/** Puts the sphere of `obj` where the character stands. */
void SphereCtrl::Move(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    obj->FindShape(sShapeName)->MarkChanged();
    // FAKE: reads the offset as one vector instead of three floats.
    float32x4_t off = chr.m_HitOffsetPos._v;
    FAKE_KEEP_VECTOR(off);
    Move(obj, off[0], off[1], off[2]);
}

/** Gives `obj` a box without rotation of the character's hit size. */
void AABBCtrl::Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE: the assume keeps the offset one vector load instead of three float loads.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Attach(obj, chr.m_HitWidth, chr.m_HitHeight, chr.m_HitDepth, off[0], off[1], off[2]);
}

/** Gives `obj` a box without rotation of the given size and offset. */
void AABBCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                      f32 offsetZ) {
    PrepareShapeLocal<shape::AABB>(obj);
    Resize(obj->FindShape(sShapeName), width, height, depth, offsetX, offsetY, offsetZ);
}

/** Makes the box without rotation `shape` anew with the given size and offset. */
void AABBCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                      f32 offsetZ) {
    shape::AABB& box = shape->SetShape<shape::AABB>();
    box.extent = math::Vec3(width * 0.5f, height * 0.5f, depth * 0.5f);
    box.center = math::Vec3(offsetX, height * 0.5f + offsetY, offsetZ);
}

/** Puts the box without rotation of `obj` at the position (x, y, z). */
void AABBCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {
    ShapeObj* shape = obj->FindShape(sShapeName);
    shape->MarkChanged();
    shape::AABB& box = shape->GetShape<shape::AABB>();
    box.center = math::Vec3(x, box.extent.get_y() + y, z);
}

/** Puts the box without rotation of `obj` where the character stands. */
void AABBCtrl::Move(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE: the assume keeps the offset one vector load instead of three float loads.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Move(obj, off[0], off[1], off[2]);
}

/** Gives `obj` an upright cylinder of the character's hit size. */
void AACylinderCtrl::Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE: the assume keeps the offset one vector load instead of three float loads.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Attach(obj, chr.m_HitWidth, chr.m_HitHeight, chr.m_HitDepth, off[0], off[1], off[2]);
}

/** Gives `obj` an upright cylinder of the given size and offset. */
void AACylinderCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                            f32 offsetZ) {
    PrepareShapeLocal<shape::AACylinder>(obj);
    Resize(obj->FindShape(sShapeName), width, height, depth, offsetX, offsetY, offsetZ);
}

/** Makes the upright cylinder `shape` anew with the given size and offset. */
void AACylinderCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                            f32 offsetZ) {
    shape::AACylinder& cylinder = shape->SetShape<shape::AACylinder>();
    cylinder.height = height;
    cylinder.center = math::Vec3(offsetX, offsetY, offsetZ);
    cylinder.radius = width * 0.5f;
}

/** Puts the upright cylinder of `obj` at the position (x, y, z). */
void AACylinderCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {
    ShapeObj* shape = obj->FindShape(sShapeName);
    shape->MarkChanged();
    shape->GetShape<shape::AACylinder>().center = math::Vec3(x, y, z);
}

/** Puts the upright cylinder of `obj` where the character stands. */
void AACylinderCtrl::Move(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE: the assume keeps the offset one vector load instead of three float loads.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Move(obj, off[0], off[1], off[2]);
}

/** Gives `obj` a box turned about y of the character's hit size. */
void YAOBBCtrl::Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    m_Initialized = true;
    Create(obj);
    ShapeObj* shape = obj->FindShape(sShapeName);
    shape->MarkChanged();
    shape::YAOBB& box = shape->GetShape<shape::YAOBB>();
    f32 width = chr.m_HitWidth;
    f32 height = chr.m_HitHeight;
    f32 depth = chr.m_HitDepth;
    box.extent = math::Vec3(width * 0.5f, height * 0.5f, depth * 0.5f);
    box.matrix = math::Mtx43::Identity();
    // FAKE: reads the offset as one vector instead of three floats.
    float32x4_t offset = chr.m_HitOffsetPos._v;
    FAKE_KEEP_VECTOR(offset);
    box.matrix.SetTranslate(math::Vec3(offset[0], offset[1] + box.extent.get_y(), offset[2]));
}

/** Gives `obj` a box turned about y of the given size and offset. */
void YAOBBCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                       f32 offsetZ) {
    Create(obj);
    Resize(obj->FindShape(sShapeName), width, height, depth, offsetX, offsetY, offsetZ);
}

/** Gives `obj` an empty box entry "." unless it has one. */
void YAOBBCtrl::Create(object::ObjRoot* obj) {
    PrepareShapeBody<shape::YAOBB>(obj);
}

/** Makes the box turned about y `shape` anew with the given size and offset. */
void YAOBBCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                       f32 offsetZ) {
    shape::YAOBB& box = shape->SetShape<shape::YAOBB>();
    box.extent = math::Vec3(width * 0.5f, height * 0.5f, depth * 0.5f);
    box.matrix = math::Mtx43::Identity();
    box.matrix.SetTranslate(math::Vec3(offsetX, box.extent.get_y() + offsetY, offsetZ));
}

/** Puts the box turned about y of `obj` at the position (x, y, z). */
void YAOBBCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {
    ShapeObj* shape = obj->FindShape(sShapeName);
    shape->MarkChanged();
    shape::YAOBB& box = shape->GetShape<shape::YAOBB>();
    box.matrix.SetTranslate(
        math::Vec3(vsetq_lane_f32(0.0f, box.matrix.TransformNormal(math::Vec3(x, box.extent.get_y() + y, z))._v, 3)));
}

/** Puts the box turned about y of `obj` where the character stands. */
void YAOBBCtrl::Move(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE: the assume keeps the offset one vector load instead of three float loads.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Move(obj, off[0], off[1], off[2]);
}

/** Gives `obj` a turned box of the character's hit size. */
void OBBCtrl::Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE: the assume keeps the offset one vector load instead of three float loads.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Attach(obj, chr.m_HitWidth, chr.m_HitHeight, chr.m_HitDepth, off[0], off[1], off[2]);
}

/** Gives `obj` a turned box of the given size and offset. */
void OBBCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                     f32 offsetZ) {
    PrepareShapeLocal<shape::OBB>(obj);
    Resize(obj->FindShape(sShapeName), width, height, depth, offsetX, offsetY, offsetZ);
}

/** Makes the turned box `shape` anew with the given size and offset. */
void OBBCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                     f32 offsetZ) {
    shape::OBB& box = shape->SetShape<shape::OBB>();
    f32 halfHeight = height * 0.5f;
    box.extent = math::Vec3(width * 0.5f, halfHeight, depth * 0.5f);
    math::Vec3 translate(offsetX, halfHeight + offsetY, offsetZ);
    box.matrix = math::Mtx43::Identity();
    box.matrix.SetTranslate(translate);
}

/** Puts the turned box of `obj` at the position (x, y, z). */
void OBBCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {
    ShapeObj* shape = obj->FindShape(sShapeName);
    shape->MarkChanged();
    shape::OBB& box = shape->GetShape<shape::OBB>();
    box.matrix.SetTranslate(
        math::Vec3(vsetq_lane_f32(0.0f, box.matrix.TransformNormal(math::Vec3(x, box.extent.get_y() + y, z))._v, 3)));
}

/** Puts the turned box of `obj` where the character stands. */
void OBBCtrl::Move(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE: the assume keeps the offset one vector load instead of three float loads.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Move(obj, off[0], off[1], off[2]);
}

/** Gives `obj` an elliptic cylinder of the character's hit size. */
void AAEllipseCtrl::Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE: the assume keeps the offset one vector load instead of three float loads.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Attach(obj, chr.m_HitWidth, chr.m_HitHeight, chr.m_HitDepth, off[0], off[1], off[2]);
}

/** Gives `obj` an elliptic cylinder of the given size and offset. */
void AAEllipseCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                           f32 offsetZ) {
    PrepareShapeLocal<shape::Ellipse>(obj);
    Resize(obj->FindShape(sShapeName), width, height, depth, offsetX, offsetY, offsetZ);
}

/** Makes the elliptic cylinder `shape` anew with the given size and offset. */
void AAEllipseCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                           f32 offsetZ) {
    shape::Ellipse& ellipse = shape->SetShape<shape::Ellipse>();
    ellipse.radiusX = width * 0.5f;
    ellipse.radiusZ = depth * 0.5f;
    ellipse.height = height;
    ellipse.matrix = math::Mtx43::Identity();
    ellipse.matrix.SetTranslate(math::Vec3(offsetX, offsetY, offsetZ));
}

/** Puts the elliptic cylinder of `obj` at the position (x, y, z). */
void AAEllipseCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {
    ShapeObj* shape = obj->FindShape(sShapeName);
    shape->MarkChanged();
    shape::Ellipse& ellipse = shape->GetShape<shape::Ellipse>();
    ellipse.matrix.SetTranslate(
        math::Vec3(vsetq_lane_f32(0.0f, ellipse.matrix.TransformNormal(math::Vec3(x, ellipse.height * 0.5f + y, z))._v, 3)));
}

/** Puts the elliptic cylinder of `obj` where the character stands. */
void AAEllipseCtrl::Move(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE: the assume keeps the offset one vector load instead of three float loads.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Move(obj, off[0], off[1], off[2]);
}

/** Calls the Attach below with the character's hit size, which does nothing: the hammer makes its own shape. */
void HammerCtrl::Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE: the assume keeps the offset one vector load instead of three float loads.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Attach(obj, chr.m_HitWidth, chr.m_HitHeight, chr.m_HitDepth, off[0], off[1], off[2]);
}

/** Does nothing: the hammer makes its own shape. */
void HammerCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                        f32 offsetZ) {}

/** Does nothing: the hammer has no size to change. */
void HammerCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                        f32 offsetZ) {}

/** Does nothing: the hammer moves its own shape. */
void HammerCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {}

/** Calls the Move above with the character's place, which does nothing. */
void HammerCtrl::Move(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    math::Vec3 pos = chr.m_Position + chr.m_HitOffsetPos;
    Move(obj, pos.get_x(), pos.get_y(), pos.get_z());
}

}  // namespace hit
}  // namespace collision

// Kept (possibly original): explicit instantiations emit the members of the SpecialFunctionsTemplate that the
// controllers' Attach and Resize store each shape with.
template class util::type_traits::SpecialFunctionsTemplate<collision::shape::Segment>;
template class util::type_traits::SpecialFunctionsTemplate<collision::shape::Sphere>;
template class util::type_traits::SpecialFunctionsTemplate<collision::shape::AABB>;
template class util::type_traits::SpecialFunctionsTemplate<collision::shape::AACylinder>;
template class util::type_traits::SpecialFunctionsTemplate<collision::shape::YAOBB>;
template class util::type_traits::SpecialFunctionsTemplate<collision::shape::OBB>;
template class util::type_traits::SpecialFunctionsTemplate<collision::shape::Ellipse>;
