#include "collision/hit/shape_obj_ctrl.h"

#include "collision/shape/shape.h"
#include "collision/special_functions.h"
#include "wld/chr/chr.h"

namespace collision {
namespace hit {

void SegmentCtrl::Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE (docs/FAKES.md): the assume keeps the vector load and its lane extracts.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Attach(obj, chr.m_HitWidth, chr.m_HitHeight, chr.m_HitDepth, off[0], off[1], off[2]);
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

void AABBCtrl::Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE (docs/FAKES.md): the assume keeps the vector load and its lane extracts.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Attach(obj, chr.m_HitWidth, chr.m_HitHeight, chr.m_HitDepth, off[0], off[1], off[2]);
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

void AACylinderCtrl::Move(object::ObjRoot* obj, const wld::chr::Chr& chr) {
    // FAKE (docs/FAKES.md): the assume keeps the vector load and its lane extracts.
    float32x4_t off = chr.m_HitOffsetPos._v;
    __builtin_assume(obj != nullptr);
    Move(obj, off[0], off[1], off[2]);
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
