#include "collision/hit/shape_obj_manager.h"

namespace collision {
namespace hit {

ShapeObjManager::ShapeObjManager() {
    m_ObjAlloc.Initialize(OBJ_MAX, 0x20);
    m_NoShapeCtrl = new NoShapeCtrl;
    m_Ctrls[0] = new SegmentCtrl;
    m_Ctrls[1] = new SphereCtrl;
    m_Ctrls[2] = new AABBCtrl;
    m_Ctrls[3] = new AACylinderCtrl;
    m_Ctrls[4] = new YAOBBCtrl();
    m_Ctrls[5] = new OBBCtrl;
    m_Ctrls[6] = new AAEllipseCtrl;
    m_Ctrls[7] = new UndefinedCtrl;
    m_Ctrls[8] = new HammerCtrl;
    m_Ctrls[9] = new UndefinedCtrl;
}

ShapeObjManager::~ShapeObjManager() {
    delete m_NoShapeCtrl;
    m_NoShapeCtrl = nullptr;
    for (u32 i = 0; i < SHAPE_KIND_MAX; i++) {
        if (m_Ctrls[i] != nullptr) {
            delete m_Ctrls[i];
            m_Ctrls[i] = nullptr;
        }
    }
    m_ObjAlloc.Finalize();
}

// A character without a collision shape.
void NoShapeCtrl::Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) {}

void NoShapeCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                         f32 offsetZ) {}

void NoShapeCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                         f32 offsetZ) {}

void NoShapeCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {}

void NoShapeCtrl::Move(object::ObjRoot* obj, const wld::chr::Chr& chr) {}

// The controller of the shape kinds without one of their own.
void UndefinedCtrl::Attach(object::ObjRoot* obj, const wld::chr::Chr& chr) {}

void UndefinedCtrl::Attach(object::ObjRoot* obj, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                           f32 offsetZ) {}

void UndefinedCtrl::Resize(ShapeObj* shape, f32 width, f32 height, f32 depth, f32 offsetX, f32 offsetY,
                           f32 offsetZ) {}

void UndefinedCtrl::Move(object::ObjRoot* obj, f32 x, f32 y, f32 z) {}

void UndefinedCtrl::Move(object::ObjRoot* obj, const wld::chr::Chr& chr) {}

}  // namespace hit
}  // namespace collision
