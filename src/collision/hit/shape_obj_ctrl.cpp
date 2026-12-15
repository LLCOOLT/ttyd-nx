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

// The name of the entry each controller keeps its shape in.
static const char sShapeName[] = ".";

// Gives `obj` an entry "." holding a default T, or turns its entry into one.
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

template <class T>
void PrepareShapeLocal(object::ObjRoot* obj) {
    PrepareShapeBody<T>(obj);
}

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

template <>
void PrepareShapeLocal<shape::Segment>(object::ObjRoot* obj) {
    PrepareShapeLocal32<shape::Segment>(obj);
}

template <>
void PrepareShapeLocal<shape::AABB>(object::ObjRoot* obj) {
    PrepareShapeLocal32<shape::AABB>(obj);
}

void SegmentCtrl::Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE (docs/FAKES.md): the assume keeps the vector load and its lane extracts.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Attach(obj, chr.m_HitWidth, chr.m_HitHeight, chr.m_HitDepth, off[0], off[1], off[2]);
}

// 0x7100223e20
void SegmentCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                         f32 offsetZ) {
    PrepareShapeLocal<shape::Segment>(obj);
    Resize(obj->FindShape(sShapeName), width, height, depth, offsetX, offsetY, offsetZ);
}

// 0x71002240dc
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

// 0x7100224198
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

void SegmentCtrl::Move(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE (docs/FAKES.md): the assume keeps the vector load and its lane extracts.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Move(obj, off[0], off[1], off[2]);
}

void SphereCtrl::Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE (docs/FAKES.md): the assume keeps the vector load and its lane extracts.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Attach(obj, chr.m_HitWidth, chr.m_HitHeight, chr.m_HitDepth, off[0], off[1], off[2]);
}

// 0x710022426c
void SphereCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                        f32 offsetZ) {
    PrepareShapeLocal<shape::Sphere>(obj);
    Resize(obj->FindShape(sShapeName), width, height, depth, offsetX, offsetY, offsetZ);
}

// 0x7100224520
void SphereCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                        f32 offsetZ) {
    shape::Sphere& sphere = shape->SetShape<shape::Sphere>();
    sphere.radius = width * 0.5f;
    sphere.center = math::Vec3(offsetX, offsetY, offsetZ);
}

// 0x71002245d8
void SphereCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {
    ShapeObj* shape = obj->FindShape(sShapeName);
    shape->MarkChanged();
    shape->GetShape<shape::Sphere>().center = math::Vec3(x, y, z);
}

// 0x7100224648
void SphereCtrl::Move(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    obj->FindShape(sShapeName)->MarkChanged();
    // FAKE (docs/FAKES.md): the assume keeps the vector load and its lane extracts (the offset is
    // not NaN; an assume on obj is already known here and folds away).
    float32x4_t off = chr.m_HitOffsetPos._v;
    FAKE_KEEP_VECTOR(off);
    Move(obj, off[0], off[1], off[2]);
}

void AABBCtrl::Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE (docs/FAKES.md): the assume keeps the vector load and its lane extracts.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Attach(obj, chr.m_HitWidth, chr.m_HitHeight, chr.m_HitDepth, off[0], off[1], off[2]);
}

// 0x71002246d8
void AABBCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                      f32 offsetZ) {
    PrepareShapeLocal<shape::AABB>(obj);
    Resize(obj->FindShape(sShapeName), width, height, depth, offsetX, offsetY, offsetZ);
}

// 0x7100224998
void AABBCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                      f32 offsetZ) {
    shape::AABB& box = shape->SetShape<shape::AABB>();
    box.extent = math::Vec3(width * 0.5f, height * 0.5f, depth * 0.5f);
    box.center = math::Vec3(offsetX, height * 0.5f + offsetY, offsetZ);
}

// 0x7100224a74
void AABBCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {
    ShapeObj* shape = obj->FindShape(sShapeName);
    shape->MarkChanged();
    shape::AABB& box = shape->GetShape<shape::AABB>();
    box.center = math::Vec3(x, box.extent.get_y() + y, z);
}

void AABBCtrl::Move(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE (docs/FAKES.md): the assume keeps the vector load and its lane extracts.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Move(obj, off[0], off[1], off[2]);
}

void AACylinderCtrl::Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE (docs/FAKES.md): the assume keeps the vector load and its lane extracts.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Attach(obj, chr.m_HitWidth, chr.m_HitHeight, chr.m_HitDepth, off[0], off[1], off[2]);
}

// 0x7100224b2c
void AACylinderCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                            f32 offsetZ) {
    PrepareShapeLocal<shape::AACylinder>(obj);
    Resize(obj->FindShape(sShapeName), width, height, depth, offsetX, offsetY, offsetZ);
}

// 0x7100224de0
void AACylinderCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                            f32 offsetZ) {
    shape::AACylinder& cylinder = shape->SetShape<shape::AACylinder>();
    cylinder.height = height;
    cylinder.center = math::Vec3(offsetX, offsetY, offsetZ);
    cylinder.radius = width * 0.5f;
}

// 0x7100224ea0
void AACylinderCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {
    ShapeObj* shape = obj->FindShape(sShapeName);
    shape->MarkChanged();
    shape->GetShape<shape::AACylinder>().center = math::Vec3(x, y, z);
}

void AACylinderCtrl::Move(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE (docs/FAKES.md): the assume keeps the vector load and its lane extracts.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Move(obj, off[0], off[1], off[2]);
}

// 0x7100224f28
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
    // FAKE (docs/FAKES.md): keeps main's ldr q + lane moves for the offset.
    float32x4_t offset = chr.m_HitOffsetPos._v;
    FAKE_KEEP_VECTOR(offset);
    box.matrix.SetTranslate(math::Vec3(offset[0], offset[1] + box.extent.get_y(), offset[2]));
}

// 0x710022505c
void YAOBBCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                       f32 offsetZ) {
    Create(obj);
    Resize(obj->FindShape(sShapeName), width, height, depth, offsetX, offsetY, offsetZ);
}

// 0x71002250f0
void YAOBBCtrl::Create(object::ObjRoot* obj) {
    PrepareShapeBody<shape::YAOBB>(obj);
}

// 0x7100225328
void YAOBBCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                       f32 offsetZ) {
    shape::YAOBB& box = shape->SetShape<shape::YAOBB>();
    box.extent = math::Vec3(width * 0.5f, height * 0.5f, depth * 0.5f);
    box.matrix = math::Mtx43::Identity();
    box.matrix.SetTranslate(math::Vec3(offsetX, box.extent.get_y() + offsetY, offsetZ));
}

// 0x710022549c
void YAOBBCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {
    ShapeObj* shape = obj->FindShape(sShapeName);
    shape->MarkChanged();
    shape::YAOBB& box = shape->GetShape<shape::YAOBB>();
    box.matrix.SetTranslate(
        math::Vec3(vsetq_lane_f32(0.0f, box.matrix.TransformNormal(math::Vec3(x, box.extent.get_y() + y, z))._v, 3)));
}

void YAOBBCtrl::Move(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE (docs/FAKES.md): the assume keeps the vector load and its lane extracts.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Move(obj, off[0], off[1], off[2]);
}

void OBBCtrl::Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE (docs/FAKES.md): the assume keeps the vector load and its lane extracts.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Attach(obj, chr.m_HitWidth, chr.m_HitHeight, chr.m_HitDepth, off[0], off[1], off[2]);
}

// 0x710022555c
void OBBCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                     f32 offsetZ) {
    PrepareShapeLocal<shape::OBB>(obj);
    Resize(obj->FindShape(sShapeName), width, height, depth, offsetX, offsetY, offsetZ);
}

// 0x7100225808
void OBBCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                     f32 offsetZ) {
    shape::OBB& box = shape->SetShape<shape::OBB>();
    f32 halfHeight = height * 0.5f;
    box.extent = math::Vec3(width * 0.5f, halfHeight, depth * 0.5f);
    math::Vec3 translate(offsetX, halfHeight + offsetY, offsetZ);
    box.matrix = math::Mtx43::Identity();
    box.matrix.SetTranslate(translate);
}

// 0x7100225984
void OBBCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {
    ShapeObj* shape = obj->FindShape(sShapeName);
    shape->MarkChanged();
    shape::OBB& box = shape->GetShape<shape::OBB>();
    box.matrix.SetTranslate(
        math::Vec3(vsetq_lane_f32(0.0f, box.matrix.TransformNormal(math::Vec3(x, box.extent.get_y() + y, z))._v, 3)));
}

void OBBCtrl::Move(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE (docs/FAKES.md): the assume keeps the vector load and its lane extracts.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Move(obj, off[0], off[1], off[2]);
}

void AAEllipseCtrl::Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE (docs/FAKES.md): the assume keeps the vector load and its lane extracts.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Attach(obj, chr.m_HitWidth, chr.m_HitHeight, chr.m_HitDepth, off[0], off[1], off[2]);
}

// 0x7100225a44
void AAEllipseCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                           f32 offsetZ) {
    PrepareShapeLocal<shape::Ellipse>(obj);
    Resize(obj->FindShape(sShapeName), width, height, depth, offsetX, offsetY, offsetZ);
}

// 0x7100225cf4
void AAEllipseCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                           f32 offsetZ) {
    shape::Ellipse& ellipse = shape->SetShape<shape::Ellipse>();
    ellipse.radiusX = width * 0.5f;
    ellipse.radiusZ = depth * 0.5f;
    ellipse.height = height;
    ellipse.matrix = math::Mtx43::Identity();
    ellipse.matrix.SetTranslate(math::Vec3(offsetX, offsetY, offsetZ));
}

// 0x7100225e5c
void AAEllipseCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {
    ShapeObj* shape = obj->FindShape(sShapeName);
    shape->MarkChanged();
    shape::Ellipse& ellipse = shape->GetShape<shape::Ellipse>();
    ellipse.matrix.SetTranslate(
        math::Vec3(vsetq_lane_f32(0.0f, ellipse.matrix.TransformNormal(math::Vec3(x, ellipse.height * 0.5f + y, z))._v, 3)));
}

void AAEllipseCtrl::Move(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE (docs/FAKES.md): the assume keeps the vector load and its lane extracts.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Move(obj, off[0], off[1], off[2]);
}

// The hammer's shape is made elsewhere; only its position follows the character.
void HammerCtrl::Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE (docs/FAKES.md): the assume keeps the vector load and its lane extracts.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Attach(obj, chr.m_HitWidth, chr.m_HitHeight, chr.m_HitDepth, off[0], off[1], off[2]);
}

void HammerCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                        f32 offsetZ) {}

void HammerCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                        f32 offsetZ) {}

void HammerCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {}

void HammerCtrl::Move(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    math::Vec3 pos = chr.m_Position + chr.m_HitOffsetPos;
    Move(obj, pos.get_x(), pos.get_y(), pos.get_z());
}

}  // namespace hit
}  // namespace collision

// FAKE: the controllers' Attach and Resize (not decompiled yet) store each shape with its
// SpecialFunctionsTemplate; until they are, explicit instantiations emit the members.
template class util::type_traits::SpecialFunctionsTemplate<collision::shape::Segment>;
template class util::type_traits::SpecialFunctionsTemplate<collision::shape::Sphere>;
template class util::type_traits::SpecialFunctionsTemplate<collision::shape::AABB>;
template class util::type_traits::SpecialFunctionsTemplate<collision::shape::AACylinder>;
template class util::type_traits::SpecialFunctionsTemplate<collision::shape::YAOBB>;
template class util::type_traits::SpecialFunctionsTemplate<collision::shape::OBB>;
template class util::type_traits::SpecialFunctionsTemplate<collision::shape::Ellipse>;
