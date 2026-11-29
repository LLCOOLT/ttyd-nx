#pragma once

// The controllers that build and move a character's collision shape (RTTI:
// collision::hit::ShapeObjCtrl and one subclass per shape kind). The shape manager keeps one
// controller per kind; each one stores its shape in the object's "Assign" entry. The sizes and
// offsets come from the character's hit parameters (wld::chr::Param).

#include "types.h"

namespace wld {
namespace chr {
class Chr;
}  // namespace chr
}  // namespace wld

namespace collision {
namespace object {
class ObjRoot;
}  // namespace object

namespace hit {

// An entry of a collision object: one named shape (not mapped yet).
struct ShapeObj;

class ShapeObjCtrl {
public:
    virtual ~ShapeObjCtrl() {}
    // Creates the shape from the character's hit size (width, height, depth) and hit offset.
    virtual void Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) = 0;
    virtual void Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                        f32 offsetZ) = 0;
    // Rebuilds the stored shape for a new size and offset.
    virtual void Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                        f32 offsetZ) = 0;
    // Places the shape at the hit offset of the character.
    virtual void Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) = 0;
    virtual void Move(object::ObjRoot* obj, const wld::chr::Chr& chr) = 0;
};

// The controllers that build a shape from the character's hit parameters forward the first
// Attach and the second Move to the others with the character's hit size and offset.
#define COLLISION_SHAPE_OBJ_CTRL(Name)                                                                     \
    class Name : public ShapeObjCtrl {                                                                     \
    public:                                                                                                \
        virtual void Attach(object::ObjRoot* obj, const wld::chr::Chr& chr);                               \
        virtual void Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX,           \
                            f32 offsetY, f32 offsetZ);                                                     \
        virtual void Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,   \
                            f32 offsetZ);                                                                  \
        virtual void Move(object::ObjRoot* obj, f32 x, f32 y, f32 z);                                      \
        virtual void Move(object::ObjRoot* obj, const wld::chr::Chr& chr);                                 \
    }

COLLISION_SHAPE_OBJ_CTRL(SegmentCtrl);
COLLISION_SHAPE_OBJ_CTRL(SphereCtrl);
COLLISION_SHAPE_OBJ_CTRL(AABBCtrl);
COLLISION_SHAPE_OBJ_CTRL(AACylinderCtrl);
COLLISION_SHAPE_OBJ_CTRL(OBBCtrl);
COLLISION_SHAPE_OBJ_CTRL(AAEllipseCtrl);
COLLISION_SHAPE_OBJ_CTRL(HammerCtrl);
COLLISION_SHAPE_OBJ_CTRL(NoShapeCtrl);
COLLISION_SHAPE_OBJ_CTRL(UndefinedCtrl);

#undef COLLISION_SHAPE_OBJ_CTRL

// The box rotated about the vertical axis keeps whether its matrix was set up.
class YAOBBCtrl : public ShapeObjCtrl {
public:
    // FAKE: declared first, so that it is the key function and the vtable is emitted with it in
    // src/collision/hit/shape_obj_ctrl.cpp: main's ShapeObjManager constructor reaches it through
    // the GOT, as the other controllers' (Attach is defined in shape_obj_manager.cpp).
    virtual void Move(object::ObjRoot* obj, const wld::chr::Chr& chr);
    virtual void Attach(object::ObjRoot* obj, const wld::chr::Chr& chr);
    virtual void Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                        f32 offsetZ);
    virtual void Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                        f32 offsetZ);
    virtual void Move(object::ObjRoot* obj, f32 x, f32 y, f32 z);

    // Gives `obj` an empty box entry "." unless it has one (0x71002250f0).
    static void Create(object::ObjRoot* obj);

    bool m_Initialized;
};

}  // namespace hit
}  // namespace collision
